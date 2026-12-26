#pragma once
// Link's abilities as items (setting locked_abilities): what he hasn't found, he can't do.
//
// Which ones he has is asked of the inventory, on the game's own frame (OnTick), so a
// loaded save, a new run or an item just found are all noticed the same way. The hooks
// only read g_Locked. Offsets 1.5.0 / 1.9.0:
//
//   Jump, sprint, crouch, parry, bow, throw
//       isPlayerActionButtonTrig / Hold(controller, action) (0x8bd430 / 0xd16f74 and
//       0x8bd3bc / 0xd16f0c). The player's code asks for actions, not buttons, by
//       number, so an action can be taken away without the other uses of its button.
//       Sprinting is 0x0c, held; 0x09 (Player::isDashInputActive) is the same button
//       putting his weapon away. Crouching is 0x11; 0x0f, the other stick, is the scope.
//   Whistle      PlayerNormal::x_6e (0x837d3c / 0xcb1208) sees to it once a frame. Down on the
//                D-Pad does other things as well (it pulls with Magnesis), so the game itself
//                is asked whether this is a whistle: its timer at +0x50 only runs if it is.
//                Set far too high, it runs and never ends.
//   Climb        Player::canStartClimb (0x86cb30 / 0xcd9244). Ladders are something else.
//   Flurry Rush  Player::checkStartFlurryRush (0x865650 / 0xcd4774) starts one if +0x1278
//                is set, as every attack of an enemy does, and he is dodging (his motion is
//                "Step" or "StepLower"); it clears it either way.
//   Fast Travel  gdt::isWarpProhibited (0x8fdb3c / 0xd394c0), which the map asks before
//                it offers to travel. The debug menu's warp doesn't go through it.
//   Talk         talk.hpp
//   Ride         Player::updateDoCommandFromAttentionType (0x86b204 / 0xcd82d8) decides what
//                A would do, +0x1cb0: 0x24 is to ride what he stands next to, 0x54 (1.0.0 0x52) nothing.
//                Landing on a horse from the air needs no button: HorseRideInfo::rideActorByLink
//                (0xe7c054 / 0x11b74b0) is what every way to mount ends in. Riders on the other
//                side use it, too, so only the player's ride info, +0x26b0, is refused.
//                Sidon takes Link along in a conversation: talk.hpp.
//   Swim         Player::updateGroundContactState (0x87f9fc / 0xce5240) sets bit 3 of +0xcfc
//                where the water is a bog. Deeper than he can stand, a bog pulls Link under:
//                he loses a heart and is put back on firm ground. Without Swimming all
//                water is like that.
//   Bullet Time  Player::canStartBowSlowTime (0x86dbd0 / 0xcda080)
//   Charge       action 3 is asked, held, only to see whether an attack goes on charging
//                (and in the spin and the horseback attack). Not held, it is a plain attack.
//   Weapon       action 3, pressed, is Y everywhere: draw a weapon, attack (PlayerBase::
//                isYButtonTrig). Held, see Charge.
//   Shield       Player::isShieldEquippedImpl (0x888294 / 0xcec33c), "is there a shield on
//                his arm or back", says no: the game then locks on without guarding, and
//                has no parry and no shield surfing. Not to the two that ask before they
//                put on a shield he picks up. drawShield (0x88a048 / 0xced2c0) does nothing.
//   Armor        ScreenPauseMenu::equipOrUnequipSelectedPouchItem (0xa3b994 / 0xe3f378) puts on
//                what is picked in the inventory. Scenes dress Link, too (the clothes from
//                Kara Kara Bazaar), and a run from 0.17.0 may have him dressed: he takes
//                that off again (0x766990, only a function of its own in 1.9.0: what
//                action::SwitchPlayerEquipment does for "UnequipArmorHead" and so on).
//   Eat          ScreenPauseMenu::useInventoryItemAndApplyEffect (0xa3b2e8 / 0xe3ed1c) uses
//                up what is eaten; after it Link eats in the menu (0x907c88 / 0xd4279c).
//   Both         are greyed out in the item's window to begin with: ScreenSystemWindow00's
//                setupButtonsForUnequippedItem (0xa62044 / 0xe57d90), ...ForUsableItem
//                (0xa61f04 / 0xe57c68). A press comes to onButtonDownEnd (0xa64864 / 0xe59948).
//   Cook         CookPotRoot::handleMessage (0x358920 / 0x81af24): message 0x180001b is A
//                next to a lit pot with something in his hands.
//
// Climbing and jumping are one item, Climbing: the way out of the Shrine of Resurrection
// needs both. Runs made before that (logic 7) have an item for jumping, too; it still works.
// Riding, Swimming, Bullet Time and Charge came with logic 9, Shield and on with logic 10:
// in older runs there is no such item, so nothing is locked (IsAbilityIn).
#include <cstdint>
#include "../base/game_module.hpp"
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#include "hint_host.hpp"
#include "notice.hpp"
#include "pouch.hpp"
#include "skip.hpp"
#include "stats_hooks.hpp"
#include "sword.hpp"
#include "talk.hpp"

namespace Rando::Abilities {

#if SWITCH_BUILD

namespace impl {

inline constexpr uint32_t kAll = (1u << kAbilityCount) - 1;
#if SELF_TEST == 2
inline uint32_t g_Forced = ~0u;                // what self_test.cpp wants locked instead
#endif
inline uint32_t g_Locked = 0;                  // one bit each, as in enum Ability
inline uint32_t g_Asked[kAbilityCount] = {};   // the player tick of the last try
inline uint32_t g_Tries[kAbilityCount] = {};
inline uint32_t g_Refused = 0;                 // tried on another thread than the player's: OnTick tells
inline uint32_t g_EventTick = 0;               // the player tick an event was last running

inline bool Locked(Ability a) { return __atomic_load_n(&g_Locked, __ATOMIC_RELAXED) >> static_cast<unsigned>(a) & 1; }

// Link tries what he can't. Says so once per try, not for as long as the button is held.
inline void Tell(Ability a, uint32_t after = 1) {
    const unsigned i = static_cast<unsigned>(a);
    const uint32_t now = PosHud::impl::g_TickSeq;
    if (now - g_Asked[i] > 30) g_Tries[i] = 0;
    else if (now == g_Asked[i] && g_Tries[i]) return;
    g_Asked[i] = now;
    if (++g_Tries[i] == after) Notice::Show(Own(AbilityItem(a)).cant, "", 150);
}

inline float Stick() {                         // how far it is pushed
    const uintptr_t p = PosHud::impl::g_Player;
    return p ? *reinterpret_cast<const float*>(p + game::in->player.stick) : 0.0f;
}

// The game itself makes him crouch where he has no room to stand.
inline bool Crouched() {
    const uintptr_t p = PosHud::impl::g_Player;
    return p && (*reinterpret_cast<const uint32_t*>(p + game::in->player.guard) >> 25 & 1);
}

inline uint32_t g_Attack = 0;                  // the player tick an attack last asked for its button

inline bool Refuse(int action, bool trig) {
    switch (action) {
        case 0x02: if (Locked(Ability::Jump)) { Tell(Ability::Jump); return true; } break;
        case 0x0c:                             // asked in every frame B is held
            if (!Locked(Ability::Sprint)) break;
            // The stick is pushed, as the game wants it, and B isn't just tapped.
            if (Stick() > 0.05f) Tell(Ability::Sprint, 8);
            return true;
        case 0x03:
            if (Locked(Ability::Weapon)) { if (trig) Tell(Ability::Weapon); return true; }
            if (trig || !Locked(Ability::Charge)) break;       // pressed, it draws the weapon and attacks
            g_Attack = PosHud::impl::g_TickSeq;
            return true;
        case 0x11: if (Locked(Ability::Crouch) && !Crouched()) { Tell(Ability::Crouch); return true; } break;
        case 0x12:
            if (!Locked(Ability::Bow)) break;
            if (Pouch::Worn(Pouch::kBow)) Tell(Ability::Bow);       // without a bow, the button would do nothing anyway
            return true;
        case 0x1c: if (Locked(Ability::Throw)) { Tell(Ability::Throw); return true; } break;
        case 0x05:                             // held, it is for shield surfing
            if (!trig || !Locked(Ability::Parry)) break;
            // Asked on every press of A; it is a parry only while he guards.
            if (const uintptr_t p = PosHud::impl::g_Player; p && (*reinterpret_cast<const uint8_t*>(p + game::in->player.guard) & 8)) Tell(Ability::Parry);
            return true;
        default: break;
    }
    return false;
}

inline base::Hook<bool(uintptr_t controller, int action)> HoldHook;
inline bool OnHold(uintptr_t controller, int action) { return HoldHook.original(controller, action) && !Sword::g_LetGo && !(g_Locked && Refuse(action, false)); }
inline base::Hook<bool(uintptr_t controller, int action)> TrigHook;
inline bool OnTrig(uintptr_t controller, int action) { return TrigHook.original(controller, action) && !(g_Locked && Refuse(action, true)); }
// Is a button of his down, or was it just pressed? Without asking Refuse().
enum class Key : uint32_t { A = 1 << 0, ZL = 1 << 2, Y = 1 << 4 };
inline bool Down(uintptr_t player, Key key, bool pressed) {
    const uintptr_t controller = *reinterpret_cast<const uintptr_t*>(player + game::in->player.controller);
    const int action = key == Key::A ? 0 : key == Key::ZL ? 0x0d : 0x03;
    if (HoldHook.original) return (pressed ? TrigHook : HoldHook).original(controller, action);
    return Skip::impl::Plausible(controller) && (*reinterpret_cast<const uint32_t*>(controller + (pressed ? 0x10 : 0x11c)) & static_cast<uint32_t>(key));      // 1.6.0
}
// Does he touch a wall that can be climbed? The game looks at this bit once Player::
// canStartClimb has said yes (Player::updateWallContactState, 1.9.0 0xce3394).
inline bool AtWall(uintptr_t player) {
    const uintptr_t body = *reinterpret_cast<const uintptr_t*>(player + game::in->player.body);
    const uintptr_t wall = Skip::impl::Plausible(body) ? *reinterpret_cast<const uintptr_t*>(body + game::in->body.wall) : 0;
    return Skip::impl::Plausible(wall) && (*reinterpret_cast<const uint8_t*>(wall + game::in->body.wallFlags) & 0x10);
}
inline base::Hook<bool(uintptr_t player)> ClimbHook;
inline bool OnClimb(uintptr_t player) {
    if (!ClimbHook.original(player)) return false;
    if (!Locked(Ability::Climb)) return true;
    // Asked in every step he takes, wall or not: only if he is made to, and keeps at it.
    if (Stick() > 0.3f && AtWall(player) && PosHud::impl::g_TickSeq - g_EventTick > 15) Tell(Ability::Climb, 12);
    return false;
}
// The name of what his body does now, as the game asks for it (1.9.0 0x14a0040, 0x14bb0bc).
inline const char* Motion(uintptr_t player) {
    using Skip::impl::Plausible;
    auto at = [](uintptr_t p) { return Plausible(p) ? *reinterpret_cast<const uintptr_t*>(p) : 0; };
    auto count = [](uintptr_t p) { return *reinterpret_cast<const int32_t*>(p); };
    const uintptr_t list = at(player + game::in->actor.motions);
    if (!Plausible(list) || count(list + 0xb8) < 1) return "";
    const uintptr_t slot = at(list + 0xc0);
    if (!Plausible(slot) || count(slot + 0x20) < 1) return "";
    const uintptr_t motion = at(slot + 0x28);
    if (!Plausible(motion) || !at(motion + 0x18)) return "";
    const uintptr_t info = at(motion), name = Plausible(info) ? at(info + 0x10) : 0;
    return Plausible(name) ? reinterpret_cast<const char*>(name) : "";
}
// Every attack of an enemy asks for it. The game then looks whether he is dodging.
inline void NoFlurry(uintptr_t player) {
    uint8_t& asked = *reinterpret_cast<uint8_t*>(player + game::in->player.flurryAsked);
    if (!asked || !Locked(Ability::Flurry)) return;
    asked = 0;
    if (const char* now = Motion(player); Eq(now, "Step") || Eq(now, "StepLower")) Tell(Ability::Flurry);
}
inline base::Hook<void(uintptr_t player)> FlurryHook;
inline void OnFlurry(uintptr_t player) { NoFlurry(player); FlurryHook.original(player); }
inline base::Hook<bool()> TravelHook;
inline bool OnTravel() { return TravelHook.original() || Locked(Ability::Travel); }
inline base::Hook<void(uintptr_t player)> CommandHook;
inline void OnCommand(uintptr_t player) {
    CommandHook.original(player);
    int32_t& command = *reinterpret_cast<int32_t*>(player + game::in->player.command);
    if (command != 0x24 || !Locked(Ability::Ride)) return;
    command = static_cast<int32_t>(game::in->player.noCommand);
    if (Down(player, Key::A, true)) Tell(Ability::Ride);
}
inline base::Hook<bool(uintptr_t info, void* mount)> MountHook;
inline bool OnMount(uintptr_t info, void* mount) {
    if (Locked(Ability::Ride)) {
        const uintptr_t p = PosHud::impl::g_Player;
        if (p && info == p + game::in->player.rideInfo) { Tell(Ability::Ride); return false; }
    }
    return MountHook.original(info, mount);
}
inline base::Hook<bool(uintptr_t ai)> WhistleHook;
inline bool OnWhistle(uintptr_t ai) {
    if (!Locked(Ability::Whistle)) return WhistleHook.original(ai);
    constexpr float kNever = 1000.0f;
    float& left = *reinterpret_cast<float*>(ai + game::in->whistle.left);
    const float was = left;
    left = kNever;
    const bool did = WhistleHook.original(ai);
    // Put back to the start: no button, or it means something else. Untouched: he can't now.
    if (left > 500.0f) {
        if (left < kNever) Tell(Ability::Whistle, 8);
        left = was;
    }
    return did;
}
inline base::Hook<void(uintptr_t player)> GroundHook;
inline void OnGround(uintptr_t player) {
    GroundHook.original(player);
    if (!Locked(Ability::Swim) || !*reinterpret_cast<const uint8_t*>(player + game::in->player.inWater)) return;     // in water
    const float deep = *reinterpret_cast<const float*>(player + game::in->player.waterSurface) - *reinterpret_cast<const float*>(player + game::in->actor.matrix + 0x1c);
    if (!(deep > 0.6f)) return;
    *reinterpret_cast<uint32_t*>(player + game::in->player.ground) |= 8;
    if (deep > 1.1f) Tell(Ability::Swim, 3);
}
inline base::Hook<bool(uintptr_t player)> SlowTimeHook;
inline bool OnSlowTime(uintptr_t player) {
    if (!SlowTimeHook.original(player)) return false;
    if (!Locked(Ability::Bullet)) return true;
    Tell(Ability::Bullet);
    return false;
}

// The little window of an item in the inventory (ScreenSystemWindow00). Its first button,
// Equip or Eat, is greyed out the way the game does it where a scene forbids eating: the
// button's vtable (setGrey). The game then takes no press of it.
inline uintptr_t g_Grey = 0;                   // the button greyed out now, all on the menu's thread
inline Ability g_GreyFor = Ability::Eat;
inline void Refused(Ability a) { __atomic_fetch_or(&g_Refused, 1u << static_cast<unsigned>(a), __ATOMIC_RELAXED); }    // told once the menu is closed
inline void GreyOut(uintptr_t window, unsigned at, Ability a) {
    const uintptr_t button = *reinterpret_cast<const uintptr_t*>(window + at);
    if (!Skip::impl::Plausible(button)) return;
    const uintptr_t table = *reinterpret_cast<const uintptr_t*>(button);
    reinterpret_cast<void (*)(uintptr_t, bool)>(*reinterpret_cast<const uintptr_t*>(table + game::in->button.setGrey))(button, true);
    g_Grey = button;
    g_GreyFor = a;
}
inline base::Hook<void(uintptr_t window, const Chests::impl::PlainSafeString* name)> GearWindowHook;  // of gear he doesn't wear
inline void OnGearWindow(uintptr_t window, const Chests::impl::PlainSafeString* name) {
    g_Grey = 0;
    GearWindowHook.original(window, name);
    if (Locked(Ability::Armor) && name && name->top && StartsWith(name->top, "Armor_")) GreyOut(window, game::in->window.firstOfTwo, Ability::Armor);
}
inline base::Hook<void(uintptr_t window, const Chests::impl::PlainSafeString* name, uintptr_t item)> FoodWindowHook;  // of what can be used up
inline void OnFoodWindow(uintptr_t window, const Chests::impl::PlainSafeString* name, uintptr_t item) {
    g_Grey = 0;
    FoodWindowHook.original(window, name, item);
    if (!Locked(Ability::Eat) || !name || !name->top) return;
    // Which of the game's four layouts it took: materials and most food have three buttons.
    const int type = reinterpret_cast<int (*)(const void*, uintptr_t)>(base::At(game::at->pouchTypeOfItem))(name, 0);
    if (type != 7 && type != 8) return;
    // 1.6.0's asks for tags by an actor's row, but the window says it itself.
    const bool two = !game::Has(game::at->InfoData_hasTag) ? *reinterpret_cast<const uint32_t*>(window + game::in->window.layout) == 0x5c
        : type == 8 && base::Call<bool(uintptr_t, const char*, uint32_t)>(game::at->InfoData_hasTag)(GameCalls::Instance(game::at->slot_InfoData), name->top, 0x812ee444);
    GreyOut(window, two ? game::in->window.firstOfTwo : game::in->window.firstOfThree, Ability::Eat);
}
inline base::Hook<void(uintptr_t window, uintptr_t button)> WindowPressHook;
inline void OnWindowPress(uintptr_t window, uintptr_t button) {
    if (g_Grey && button == g_Grey && Locked(g_GreyFor)) Refused(g_GreyFor);
    WindowPressHook.original(window, button);
}

inline bool IsArmor(uintptr_t item) { const int type = *reinterpret_cast<const int32_t*>(item + game::in->pouchItem.type); return type >= 4 && type <= 6; }      // head, body, legs
inline bool IsFood(uintptr_t item) { const int type = *reinterpret_cast<const int32_t*>(item + game::in->pouchItem.type); return type == 7 || type == 8; }        // materials, meals and elixirs
inline base::Hook<void(uintptr_t screen, bool on)> EquipHook;
inline void OnEquip(uintptr_t screen, bool on) {
    const uintptr_t item = *reinterpret_cast<const uintptr_t*>(screen + game::in->pauseMenu.selected);
    if (!on || !Locked(Ability::Armor) || !Skip::impl::Plausible(item) || !IsArmor(item)) { EquipHook.original(screen, on); return; }
    Refused(Ability::Armor);
    base::Log("Abilities: armor not put on");
}
// The game's takeArmorOff, or what it does (1.9.0 0x766a20) where it is a part of its caller.
inline bool TakeOff(int type) {
    if (game::Has(game::at->takeArmorOff)) return base::Call<bool(int)>(game::at->takeArmorOff)(type);
    const uintptr_t pouch = base::Variable<uintptr_t>(game::at->var_PauseMenuDataMgr), owner = base::Variable<uintptr_t>(game::at->var_ArmorOwner);
    if (!Skip::impl::Plausible(pouch) || !Skip::impl::Plausible(owner)) return false;
    if (!game::Has(game::at->PauseMenuDataMgr_unequipAll)) {                    // 1.6.0 0x4144c0
        static constexpr const char* kSkin[] = {"Armor_Default_Head", "Armor_Default_Upper", "Armor_Default_Lower"};
        const uintptr_t item = Pouch::Worn(type);
        if (!item || type < Pouch::kHead || type > Pouch::kLower) return false;
        *reinterpret_cast<uint8_t*>(item + game::in->pouchItem.worn) = 0;
        const Chests::impl::PlainSafeString skin = Chests::impl::MakeString(kSkin[type - Pouch::kHead]);
        base::Call<void(uintptr_t, int, const Chests::impl::PlainSafeString*, int)>(game::at->putOnDefaultArmor)(owner, type - 1, &skin, -1);
        return true;
    }
    base::Call<void(uintptr_t, int)>(game::at->PauseMenuDataMgr_unequipAll)(pouch, type);
    const Chests::impl::PlainSafeString who = Chests::impl::MakeString("action::SwitchPlayerEquipment");
    base::Call<void(uintptr_t, int, const Chests::impl::PlainSafeString*)>(game::at->putOnDefaultArmor)(owner, type - 1, &who);
    return true;
}
// Takes off what he wears all the same. One piece at a time, not in the middle of a scene.
inline bool Undress() {
    static uint32_t s_Next = 0;
    const uint32_t now = PosHud::impl::g_TickSeq;
    if (now % 10 || now - g_EventTick < 30) return false;
    const int type = Pouch::kHead + static_cast<int>(s_Next++ % 3);
    if (!Pouch::Worn(type)) return false;
    const bool off = TakeOff(type);
    base::Log("Abilities: armor of kind %d taken off: %d", type, off);
    return off;
}

inline base::Hook<bool(uintptr_t player)> HasShieldHook;
inline bool OnHasShield(uintptr_t player) {
    const uintptr_t from = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    if (!HasShieldHook.original(player)) return false;
    if (!Locked(Ability::Shield)) return true;
    // Picking one up: with none on, it would be put on in the place of his own.
    return from == base::At(game::at->return_isShieldEquipped_pickUp) || from == base::At(game::at->return_isShieldEquipped_second);
}
inline base::Hook<void(uintptr_t player)> DrawShieldHook;
inline void OnDrawShield(uintptr_t player) { if (!Locked(Ability::Shield)) DrawShieldHook.original(player); }
// ZL also looks ahead and locks on to enemies, so he is only told if he keeps holding it,
// and not every time.
inline void WatchShield(uintptr_t player) {
    static unsigned s_Held = 0, s_Quiet = 0;
    if (s_Quiet) --s_Quiet;
    if (!Locked(Ability::Shield) || !Down(player, Key::ZL, false)) { s_Held = 0; return; }
    if (++s_Held != 20 || s_Quiet || !HasShieldHook.original(player)) return;
    s_Quiet = 900;
    Tell(Ability::Shield);
}

inline bool g_NotEaten = false;                // both on the menu's thread, one after the other
inline base::Hook<void(uintptr_t screen)> EatHook;
inline void OnEat(uintptr_t screen) {
    const uintptr_t item = *reinterpret_cast<const uintptr_t*>(screen + game::in->pauseMenu.selected);
    g_NotEaten = Locked(Ability::Eat) && !(Skip::impl::Plausible(item) && !IsFood(item));
    if (!g_NotEaten) { EatHook.original(screen); return; }
    Refused(Ability::Eat);
    base::Log("Abilities: not eaten");
}
inline base::Hook<void(uintptr_t mgr, const void* item)> EatMotionHook;
inline void OnEatMotion(uintptr_t mgr, const void* item) {
    if (g_NotEaten) { g_NotEaten = false; return; }
    EatMotionHook.original(mgr, item);
}
inline base::Hook<bool(uintptr_t pot, uintptr_t message)> CookHook;
inline bool OnCook(uintptr_t pot, uintptr_t message) {
    if (!Locked(Ability::Cook)) return CookHook.original(pot, message);
    const uintptr_t table = *reinterpret_cast<const uintptr_t*>(message);
    const uint32_t* type = reinterpret_cast<const uint32_t* (*)(uintptr_t)>(*reinterpret_cast<const uintptr_t*>(table + game::in->message.type))(message);
    if (*type != 0x180001b) return CookHook.original(pot, message);
    Refused(Ability::Cook);
    return true;                           // as the game does while a menu is open
}

// The button is held on after an attack that would have been charged.
inline void WatchCharge(uintptr_t player) {
    static unsigned s_Held = 0;
    if (!Locked(Ability::Charge) || Locked(Ability::Weapon)) { s_Held = 0; return; }
    const uint32_t now = PosHud::impl::g_TickSeq;
    if (!Down(player, Key::Y, false)) { s_Held = 0; return; }
    if (!s_Held && now - g_Attack > 5) return;
    if (++s_Held == 25) Notice::Show(Own(AbilityItem(Ability::Charge)).cant, "", 150);
}

// Once per frame while Link exists and the game isn't paused.
inline void OnTick(uintptr_t player) {
#if SELF_TEST == 2
    static bool s_Crouched = false;
    static const char* s_Motion = "";
    if (const bool c = Crouched(); c != s_Crouched) { s_Crouched = c; base::Log("test: crouched %d", c); }
    if (const char* m = Motion(player); m != s_Motion) { s_Motion = m; base::Log("test: motion %s", m); }
#endif
    static uint32_t s_Run = ~0u, s_Next = 0, s_Events = 0, s_Since = 0;
    const Run& r = CurrentRun();
    const uint32_t index = g_RunIndex.load(std::memory_order_acquire), was = g_Locked;
    uint32_t locked = was;
    const int32_t picked = r.values[Id::LinkAbilities];
    if (const uint32_t n = __atomic_load_n(&Skip::impl::g_EventFrames, __ATOMIC_RELAXED); n != s_Events) { s_Events = n; g_EventTick = PosHud::impl::g_TickSeq; }
    if (!r.active || !picked) {
        locked = 0;
    } else {
        auto has = [](Ability a) { return Pouch::Has(kItemNames[AbilityItem(a)]); };
        auto check = [&](unsigned i) {
            const uint32_t bit = 1u << i;
            const Ability a = static_cast<Ability>(i);
            const bool jump = a == Ability::Jump;          // comes with Climb, too, and only with it since logic 8
            const bool item = IsAbilityIn(picked, jump && r.logic >= 8 ? Ability::Climb : a, r.logic);
            locked = item && !has(a) && !(jump && has(Ability::Climb)) ? locked | bit : locked & ~bit;
        };
        if (index != s_Run) for (unsigned i = 0; i < kAbilityCount; ++i) check(i);
        else check(s_Next = (s_Next + 1) % kAbilityCount);
    }
#if SELF_TEST == 2
    if (const uint32_t f = __atomic_load_n(&g_Forced, __ATOMIC_RELAXED); f != ~0u) locked = f;
#endif
    if (index != s_Run) s_Since = 0; else ++s_Since;
    s_Run = index;
    if (locked != was) {
        __atomic_store_n(&g_Locked, locked, __ATOMIC_RELAXED);
        base::Log("Abilities: locked %x", locked);
    }
    // He isn't told about what he loads in with.
    if (Locked(Ability::Armor) && Undress() && s_Since > 300) Tell(Ability::Armor);
    if (const uint32_t tried = __atomic_exchange_n(&g_Refused, 0u, __ATOMIC_RELAXED))
        for (unsigned i = 0; i < kAbilityCount; ++i) if (tried >> i & 1) Tell(static_cast<Ability>(i));
    WatchShield(player);
    Talk::SetLocked(Locked(Ability::Talk), Locked(Ability::Ride));
    WatchCharge(player);
    Notice::Tick();
}

}  // namespace impl

inline void Init() {
    Talk::Init();
    impl::HoldHook.Set(game::at->isPlayerActionButtonHold, impl::OnHold);
    impl::TrigHook.Set(game::at->isPlayerActionButtonTrig, impl::OnTrig);
    impl::ClimbHook.Set(game::at->Player_canStartClimb, impl::OnClimb);
    impl::FlurryHook.Set(game::at->Player_checkStartFlurryRush, impl::OnFlurry);
    impl::TravelHook.Set(game::at->isWarpProhibited, impl::OnTravel);
    impl::CommandHook.Set(game::at->Player_updateDoCommandFromAttentionType, impl::OnCommand);
    impl::GroundHook.Set(game::at->Player_updateGroundContactState, impl::OnGround);
    impl::MountHook.Set(game::at->HorseRideInfo_rideActorByLink, impl::OnMount);
    impl::WhistleHook.Set(game::at->PlayerNormal_whistle, impl::OnWhistle);
    impl::SlowTimeHook.Set(game::at->Player_canStartBowSlowTime, impl::OnSlowTime);
    impl::HasShieldHook.Set(game::at->Player_isShieldEquippedImpl, impl::OnHasShield);
    impl::DrawShieldHook.Set(game::at->Player_drawShield, impl::OnDrawShield);
    impl::GearWindowHook.Set(game::at->ScreenSystemWindow00_updateInventoryUnequippedItemCommandButtons, impl::OnGearWindow);
    impl::FoodWindowHook.Set(game::at->ScreenSystemWindow00_updateInventoryItemCommandButtonsByItemType, impl::OnFoodWindow);
    impl::WindowPressHook.Set(game::at->ScreenSystemWindow00_onButtonDownEnd, impl::OnWindowPress);
    impl::EatHook.Set(game::at->ScreenPauseMenu_useInventoryItemAndApplyEffect, impl::OnEat);
    impl::EquipHook.Set(game::at->ScreenPauseMenu_equipOrUnequipSelectedPouchItem, impl::OnEquip);
    impl::EatMotionHook.Set(game::at->OnUiActorMgr_playUseItemAnim, impl::OnEatMotion);
    impl::CookHook.Set(game::at->CookPotRoot_handleMessage, impl::OnCook);
    Notice::g_Ready.store(true, std::memory_order_relaxed);
    PosHud::impl::g_OnTick[2] = impl::OnTick;
}

#else
inline void Init() {}
#endif

}  // namespace Rando::Abilities
