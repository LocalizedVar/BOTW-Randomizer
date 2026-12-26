#pragma once
// Version 1.6.0: what the game does by itself inside its big functions, where the other versions have a small one to hook.
//
//   Link's buttons             read from the controller in 96 places (v160_places.hpp): what he can't do yet isn't pressed
//   the map's parameters       all read once when an actor is made, and changed right after that
//   ActorInfo                  a row is found by the CRC32 of a name: our items have that of the item they are like.
//                              Its numbers are read by their key: attack, defence, price...
//   texts                      message_copies.hpp
//   the shops' counters, flurry rush, a heart container's event, enemies around Link, permadeath, cutscenes: one or two places each
//
// The other direction, what the randomizer asks the game to do, is in game_calls.hpp.
#if SWITCH_BUILD
#include <cstdint>
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../game/versions.hpp"
#include "../game/versions/v160.hpp"
#include "../game/versions/v160_places.hpp"
#include "abilities.hpp"
#include "challenges.hpp"
#include "chests.hpp"
#include "enemy_hooks.hpp"
#include "message_copies.hpp"
#include "own_item_hooks.hpp"
#include "pickups.hpp"
#include "shop_hooks.hpp"
#include "stats_hooks.hpp"
#include "sword.hpp"
#include "talk.hpp"

namespace Rando::Inlined {

namespace impl {

namespace Places = game::v160;
using base::Registers;
using Chests::impl::Plausible;

// ---- buttons --------------------------------------------------------------

inline void OnButton(Registers& r) {
    const Places::Button& b = Places::kButtons[r.which];
    const uint32_t asked = b.mask == Places::kBit ? 1u << b.bit : r.w(b.mask), now = r.w(b.reg);
    if (!(now & asked)) return;
    if ((!b.trig && Sword::g_LetGo) || (Abilities::impl::g_Locked && Abilities::impl::Refuse(b.action, b.trig))) r.w(b.reg, now & ~asked);
}
inline void OnFlurryAsked(Registers& r) { Abilities::impl::NoFlurry(r.x(19)); }

// ---- the map's parameters -------------------------------------------------

struct Param { const Param* next; uint32_t crc; const char* name; void* value; uint16_t type; };       // 0 text, 1 number, 2 float, 4 bool
static_assert(__builtin_offsetof(Param, type) == 0x20);

inline base::Hook<bool(const Param** list, uintptr_t actor, void* definition, void* heap, int from)> MapParamsHook;
inline bool OnMapParams(const Param** list, uintptr_t actor, void* definition, void* heap, int from) {
    using namespace EnemyHooks::impl;
    const bool ok = MapParamsHook.original(list, actor, definition, heap, from);
    const Run& run = CurrentRun();
    if (!ok || from != 2 || !run.active || !Plausible(actor)) return ok;                               // 2: from the map
    unsigned n = 0;
    for (const Param* p = *list; Plausible(reinterpret_cast<uintptr_t>(p)) && n < 256; p = p->next, ++n) {
        if (!p->name || !p->value) continue;
        const uintptr_t value = reinterpret_cast<uintptr_t>(p->value);
        switch (p->type) {
            case 0:
                if (EnemyHooks::OnMapText([actor] { return actor; }, value, p->name, true) < 0 && Eq(p->name, "DropActor")) Chests::impl::FillChest(actor, value);
                break;
            case 1:
                if (int& v = *static_cast<int*>(p->value); !v && Wanted(Id::LooseItems) && Eq(p->name, "InitMotionStatus") && Falls(actor, p->name)) v = 1;
                break;
            case 2:
                if (Wanted(Id::EnemySpawns) && Eq(p->name, "ChaseRange"))
                    if (const float* now = Enemies::MapNumber(run.values, run.seed, MapId(actor), p->name)) *static_cast<float*>(p->value) = *now;
                break;
            case 4:
                if (!Eq(p->name, "IsFixedPlace")) break;
                if (bool& v = *static_cast<bool*>(p->value); v) { if (Wanted(Id::LooseItems) && Falls(actor, p->name)) v = false; }
                else if (Wanted(Id::WildItems) && WieldOf(actor) == Loose::Wield::Pin) v = true;
                break;
            default: break;
        }
    }
    return ok;
}
inline void OnAmbientName(Registers& r) { EnemyHooks::impl::Ambient(*reinterpret_cast<GameCalls::PlainSafeString*>(r.sp() + Places::kAmbientNameAt), 0); }

// ---- ActorInfo ------------------------------------------------------------

inline base::Hook<uint32_t(const char* text)> CrcHook;
inline uint32_t OnCrc(const char* text) {
    const int own = FindOwn(text);
    if (own < 0) return CrcHook.original(text);
    // The window that shows what was found: there an ability has the Paraglider's row.
    const uintptr_t from = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    const bool shown = from >= base::At(Places::kFoundWindow) && from < base::At(Places::kFoundWindowEnd);
    return CrcHook.original(kItemNames[shown && OwnItems::impl::Special(text) ? kParagliderItem : kSeedItem]);
}

struct Node { const uint8_t* file; const uint8_t* at; };       // al::ByamlIter
struct Data { uint32_t value; uint8_t type; };
inline base::Hook<bool(const Node* row, Data* out, const char* key)> DataHook;
inline bool OnData(const Node* row, Data* out, const char* key) {
    const bool ok = DataHook.original(row, out, key);
    if (!ok || !key || out->type != 0xd1) return ok;           // a number
    bool price = false, mon = false;
    switch (key[0]) {
        case 'a': if (!Eq(key, "attackPower") && !Eq(key, "armorDefenceAddLevel")) return ok; break;
        case 'g': if (!Eq(key, "generalLife")) return ok; break;
        case 'i': if (!Eq(key, "itemBuyingPrice")) return ok; price = true; break;
        case 'm': if (Eq(key, "monsterShopBuyMamo")) price = mon = true; else if (!Eq(key, "masterSwordTrueFormAttackPower")) return ok; break;
        case 'w': if (!Eq(key, "weaponCommonGuardPower")) return ok; break;
        default: return ok;
    }
    Data name = {};
    if (!DataHook.original(row, &name, "name") || name.type != 0xa0) return ok;
    uint32_t table, text;                                      // the file's texts: how many, then where each is
    __builtin_memcpy(&table, row->file + 8, 4);
    __builtin_memcpy(&text, row->file + table + 4 + 4 * static_cast<uintptr_t>(name.value), 4);
    const char* actor = reinterpret_cast<const char*>(row->file + table + text);
    if (price) {
        const Run& r = CurrentRun();
        if (const int p = r.active ? Shops::Price(r.values, r.seed, actor, mon) : 0) out->value = static_cast<uint32_t>(p);
    } else {
        out->value = static_cast<uint32_t>(Stats::impl::Shown(actor, key, static_cast<int>(out->value)));
    }
    return ok;
}

// What the armor Link wears is worth: act_getArmorDefenceAddLevelForActor of the other versions.
inline void OnArmor(Registers& r) {
    const unsigned at = r.which ? 0 : 23;
    const uintptr_t actor = *reinterpret_cast<const uintptr_t*>(r.sp() + Places::kArmorAt);
    const int was = static_cast<int>(r.w(at));
    if (was <= 0 || !Stats::impl::Now().on || !Plausible(actor)) return;
    const char* name = *reinterpret_cast<const char* const*>(actor + game::in->actor.name + 8);
    r.w(at, static_cast<uint32_t>(Stats::impl::Shown(name, "armorDefenceAddLevel", was)));
#if SELF_TEST == 2
    static uint32_t s_Seen[3];
    if (s_Seen[r.which] != r.w(at)) { s_Seen[r.which] = r.w(at); base::Log("test: armor %u %s %d -> %u", r.which, name, was, r.w(at)); }
#endif
}

// ---- cutscenes ------------------------------------------------------------

inline void OnEventFlags(Registers& r) {
    const uint64_t flags = r.x(8);
    if (!(flags & (1u << 17 | 1u << 10)) && !Skip::impl::StaysForbidden(true)) r.x(8) = flags | 1u << 10;
}

// ---- permadeath -----------------------------------------------------------

inline void OnGameOver(Registers& r) {         // which: the register with the button
    r.w(r.which, static_cast<uint32_t>(Challenges::impl::AfterGameOver(static_cast<int>(r.w(r.which)))));
}

// ---- shops ----------------------------------------------------------------

inline void OnGoodsName(Registers& r) {
    if (const char* now = ShopHooks::impl::OnCounter(EnemyHooks::impl::ReadHash(r.x(23) + game::in->mapObject.data))) r.x(8) = reinterpret_cast<uintptr_t>(now);
}
inline void OnCounterPrice(Registers& r) { if (const int p = ShopHooks::impl::PriceOnCounter(r.x(20))) r.w(0, static_cast<uint32_t>(p)); }

// ---- texts ----------------------------------------------------------------

inline MessageCopies g_Copies;
inline const char* g_ItemLabels[2 * (kItemCount - kHintItem)];
inline char g_ItemNames[2 * (kItemCount - kHintItem)][64];

inline void NameLabels() {
    for (unsigned i = 0; i < 2 * (kItemCount - kHintItem); ++i) {
        Str<64> s;
        s.Add(kItemNames[kHintItem + i / 2]).Add(i % 2 ? "_Desc" : "_Name");
        __builtin_memcpy(g_ItemNames[i], s.s, s.n + 1);
        g_ItemLabels[i] = g_ItemNames[i];
    }
}
// The file the game gets for the one it has, `set`. talked: people speak from it (talk.hpp).
inline const void* OnFile(const void* set, const char* name, bool talked) {
    static constexpr const char* kTalk[] = {"RandoTalk0", "RandoTalk1", "RandoTalk2", "RandoTalk3", "RandoTalk4", "RandoTalk5", "RandoTalk6", "RandoTalk7", "RandoTalkR"};
    static constexpr const char* kHello[] = {"RandoHi0", "RandoHi1", "9701", "9702"};
    static constexpr const char* kSay[] = {"RandoSay0", "RandoSay1"};
    static_assert(kBabbleCount == 8);
    const char* const* own;
    unsigned n;
    if (Eq(name, Notice::kFile)) { own = kSay; n = 2; }
    else if (!set) return set;
    else if (talked && CurrentRun().active) { own = kTalk; n = 9; }
    else if (Eq(name, "ActorType/Item")) { own = g_ItemLabels; n = 2 * (kItemCount - kHintItem); }
    else if (Eq(name, "DemoMsg/Demo007_1")) { own = kHello; n = 4; }
    else return set;
    static bool s_Held = false;
    while (__atomic_test_and_set(&s_Held, __ATOMIC_ACQUIRE)) {}
    const void* copy = g_Copies.Of(reinterpret_cast<uintptr_t>(set), own, n);
    __atomic_clear(&s_Held, __ATOMIC_RELEASE);
    static unsigned s_Logged = 0;
    if (!copy && s_Logged++ < 20) base::Log("Text: %s is not what was expected - left alone", name);
    return copy ? copy : set;
}
inline base::Hook<int(const void* set, uint32_t index)> TextSizeHook;
inline int OnTextSize(const void* set, uint32_t index) {
    if (!g_Copies.IsOurs(set)) return TextSizeHook.original(set, index);
    const void* const game = reinterpret_cast<const void*>(g_Copies.Original(set));
    const char16_t* const was = g_Copies.Text(set, index);
    const int size = was ? TextSizeHook.original(game, index) : 0;         // in bytes
    const char* label = g_Copies.Label(set, index);
    if (const char16_t* now = label ? OwnItems::impl::Say(game, label, was != nullptr, size / 2) : nullptr) {
        uint32_t n = 0;
        while (now[n]) ++n;
        g_Copies.Put(set, index, now, 2 * n);
        return static_cast<int>(2 * n);
    }
    if (!was || size < 0) return size;
    g_Copies.Put(set, index, was, static_cast<uint32_t>(size));
    return size;
}

}  // namespace impl

inline void Init() {
    using namespace impl;
    if (game::at != &game::v160::kAddresses) return;
    bool ok = true;
    for (unsigned i = 0; i < Places::kButtonCount; ++i) ok &= base::WatchPlace(Places::kButtons[i].at, OnButton, static_cast<uint16_t>(i));
    ok &= base::WatchPlace(Places::kFlurryAsked, OnFlurryAsked);
    ok &= base::WatchPlace(Places::kHeartEvent, Pickups::impl::OnHeartEvent);
    ok &= base::WatchPlace(Places::kAmbientName, OnAmbientName);
    for (const uint32_t at : Places::kGoodsName) ok &= base::WatchPlace(at, OnGoodsName);
    for (uint16_t i = 0; i < 3; ++i) ok &= base::WatchPlace(Places::kArmor[i], OnArmor, i);
    ok &= base::WatchPlace(Places::kCounterPrice, OnCounterPrice);
    ok &= base::WatchPlace(Places::kForbidSkip, OnEventFlags);
    ok &= base::WatchPlace(Places::kGameOverAction, OnGameOver, 0);
    ok &= base::WatchPlace(Places::kGameOverQuery, OnGameOver, 8);
    MapParamsHook.Set(game::at->MapUnitParams_read, OnMapParams);
    CrcHook.Set(game::at->crc32, OnCrc);
    DataHook.Set(game::at->ByamlIter_tryGetDataByKey, OnData);
    NameLabels();
    Talk::g_OnFile = OnFile;
    TextSizeHook.Set(game::at->MessageSet_textSize, OnTextSize);
    base::Log("1.6.0: %u places inside functions, %s", Places::kButtonCount + 12, ok ? "all watched" : "NOT all watched");
}

}  // namespace Rando::Inlined
#endif
