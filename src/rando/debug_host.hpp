#pragma once
// The debug menu in the game (setting marker_warp): D-Pad Up + A opens it.
//
// THREADS. The draw callback sees the buttons (it goes on while D-Pad Up holds the
// ability menu open and the game stands still) and runs the menu. The game thread
// (OnTick, once per frame while Link exists and nothing is paused) collects what the
// menu needs from the game and moves Link. They hand over through g_Wanted, g_Phase
// and g_WarpAsked, and orders of items through g_OrderAsked and g_OrderDone.
// The game itself keeps running while the menu is open; only its buttons are taken away, and they come back by themselves if either side stops.
//
// NEAR AND FAR. Moving Link is the player's own setMtx (pos_hud.hpp). The game
// keeps only the land around him loaded, and catches up while he is held in place.
// Too far and it never does: on 6.5 km it went on drawing, but Link and every
// button were dead for good. So from kFar on, in the overworld, it is the game's
// fast travel instead, loading screen and all: as from the map, to a position named
// kSpotName that no map has. SceneMgr::getMapPosition, through which every such name
// goes, answers it with our numbers.
#include <cstdint>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_places.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "debug_menu.hpp"
#include "entrance_hooks.hpp"
#include "events.hpp"
#include "menu_phase.hpp"
#include "pouch.hpp"
#include "title_menu.hpp"

namespace Rando::DebugHost {

#if SWITCH_BUILD

namespace impl {

using base::pad::Button;
using Chests::impl::PlainSafeString;

inline constexpr float kFar = 1000.0f;
inline constexpr const char* kSpotName = "RandomizerWarp";

inline MenuPhase g_Phase{"Debug menu"};
inline uint32_t g_WarpAsked = 0, g_Sound = 0;
inline uint32_t g_Wanted = 0;                  // the buttons were pressed
inline float g_WarpTo[3] = {};                 // written before g_WarpAsked is set
inline uint32_t g_WarpRun = 0;                 // and the run it was asked in
inline Ui::DebugWorld g_World;                 // the game thread's while it is closed, else the draw callback's
inline Ui::DebugMenu g_Menu;

inline Ui::Order g_Order;                      // written before g_OrderAsked is set
inline uint32_t g_OrderRun = 0, g_OrderAsked = 0, g_OrderDone = 0;
inline unsigned g_GivenCount = 0;              // the answer, written before g_OrderDone is set
inline const char* g_GivenWhy = "";
inline bool g_GivenHave[kItemCount] = {};

// ---- game thread ----------------------------------------------------------

// Which steps of the route are done, a bit for each Route::Goal. From tracker_host.hpp, which needs this file.
inline uint64_t (*g_StepsDone)() = nullptr;

inline void LookWhatIsTaken(uint8_t (&taken)[sizeof(Ui::DebugWorld::taken)]) {
    const uint64_t start = base::Ticks();
    unsigned n = 0;
    const int trade = Events::impl::CurrentTrade();        // -1: all of them, or it can't be told
    for (uint8_t& b : taken) b = 0;
    for (unsigned p = 0; p < Places::kCount; ++p) {
        const unsigned spot = p - kChestCount;
        const bool yes = p >= kChestCount && p < Places::kOldMan && spot >= kFirstStatue && spot < kFirstChampion
                             ? static_cast<int>(spot) < trade : GameCalls::GetBool(Places::Flag(p).s);
        if (yes) { taken[p / 8] = static_cast<uint8_t>(taken[p / 8] | 1 << p % 8); ++n; }
    }
    base::Log("Debug menu: %u places searched, looked at in %u us", n, static_cast<unsigned>((base::Ticks() - start) * 1000000 / base::kTicksPerSecond));
}
#if SELF_TEST == 2
// Does the game know every flag places.hpp names? The first time the menu opens this sets them all: the second time each place has to be searched.
inline void TryFlags() {
    static bool s_Done = false;
    unsigned named = 0;
    for (unsigned p = 0; p < Places::kCount; ++p) {
        const Str<80> name = Places::Flag(p);
        if (!name.n) continue;
        ++named;
        if (!s_Done) GameCalls::SetBool(name.s, true);
        else if (!GameCalls::GetBool(name.s)) base::Log("test: no flag %s", name.s);
    }
    s_Done = true;
    // A mod can't write those of quests. These two are of the same kind, and set in every save that has begun.
    base::Log("test: %u places have a flag; those of quests can be read: %d %d", named, GameCalls::GetBool("FindDungeon_Ready"), GameCalls::GetBool("Test_Imagawa_Finish"));
}
#endif
inline void LookWhatHeHas(bool (&have)[kItemCount]) {
    for (unsigned i = 0; i < kItemCount; ++i) have[i] = Ui::OnlyOne(i) && Pouch::Has(kItemNames[i]);
}
inline void HandOver() {
    g_GivenCount = 0; g_GivenWhy = "";
    Pouch::Gave last = Pouch::Gave::Yes;
    for (unsigned i = 0; i < g_Order.names && last == Pouch::Gave::Yes; ++i) {
        unsigned n = 0;
        while (n < g_Order.times && (last = Pouch::Give(g_Order.name[i])) == Pouch::Gave::Yes) ++n;
        g_GivenCount += n;
        base::Log("Debug menu: gave %u of %u %s", n, g_Order.times, g_Order.name[i]);
    }
    if (last == Pouch::Gave::NoRoom) g_GivenWhy = "There is no room for more";
    if (last == Pouch::Gave::Enough) g_GivenWhy = "You can't have any more";
    if (last == Pouch::Gave::Failed) g_GivenWhy = "That didn't work";
    LookWhatHeHas(g_GivenHave);
    Store(g_OrderDone, 1);
}

inline float g_Hold[3] = {};
inline unsigned g_HoldFrames = 0;
inline float g_Spot[3] = {};                   // where kSpotName is
inline Str<24> g_Square;

inline base::Hook<bool(uintptr_t mgr, const PlainSafeString* name, float* out, void* resource, void* type)> MapPositionHook;
inline bool OnMapPosition(uintptr_t mgr, const PlainSafeString* name, float* out, void* resource, void* type) {
    if (!name || !name->top || !out || !Eq(name->top, kSpotName)) return MapPositionHook.original(mgr, name, out, resource, type);
    for (int i = 0; i < 3; ++i) { out[i] = g_Spot[i]; out[3 + i] = 0; }      // position, rotation
    return true;
}
// Version 1.6.0 looks its manager up itself.
inline base::Hook<bool(const PlainSafeString* name, float* out, void* resource, void* type)> FindPositionHook;
inline bool OnFindPosition(const PlainSafeString* name, float* out, void* resource, void* type) {
    if (!name || !name->top || !out || !Eq(name->top, kSpotName)) return FindPositionHook.original(name, out, resource, type);
    return OnMapPosition(0, name, out, resource, type);
}

inline bool Overworld() {
    const char* s = GameCalls::MapType();
    return s && Eq(s, "MainField");
}

inline bool Move(uintptr_t player, const float (&to)[3], bool first) {
    float mtx[12];
    for (int i = 0; i < 12; ++i) mtx[i] = *reinterpret_cast<const float*>(player + game::in::actor::matrix + 4 * i);
    mtx[3] = to[0]; mtx[7] = to[1]; mtx[11] = to[2];
    return PosHud::impl::SetPlayerMtx(reinterpret_cast<void*>(player), mtx, first);
}

// The game's own fast travel to any place in the overworld; false: not possible here.
inline bool Travel(const float (&to)[3]) {
    const uintptr_t travel = base::At(game::startWarpDemo);
    if ((!MapPositionHook.original && !FindPositionHook.original) || !travel || !Overworld()) return false;
    for (int i = 0; i < 3; ++i) g_Spot[i] = to[i];
    g_Square = Ui::MapSquare(to[0], to[2]);
    base::Log("Warp: fast travel to %d %d %d on %s", static_cast<int>(to[0]), static_cast<int>(to[1]), static_cast<int>(to[2]), g_Square.s);
    reinterpret_cast<void (*)(const char*, const char*, void*)>(travel)(g_Square.s, kSpotName, nullptr);
    return true;
}
// Puts Link there and keeps him in place for a while: the ground has to load first.
inline bool MoveAndHold(uintptr_t player, const float (&to)[3], unsigned frames) {
    for (int i = 0; i < 3; ++i) g_Hold[i] = to[i];
    if (!Move(player, g_Hold, true)) return false;
    g_HoldFrames = frames;
    return true;
}

inline void Warp(uintptr_t player) {
    float d2 = 0;
    for (int i = 0; i < 3; ++i) {
        const float d = g_WarpTo[i] - PosHud::impl::g_Pos[i];
        d2 += d * d;
    }
    if (d2 > kFar * kFar && Travel(g_WarpTo)) return;
    if (!MoveAndHold(player, g_WarpTo, d2 > 150.0f * 150.0f ? 90 : 20)) {
        PosHud::impl::SetStatus("Warp: Player::setMtx not found on this build");
        base::Log("Warp: vtable slot 85 is not the ported Player::setMtx - not warping");
        return;
    }
    base::Log("Warp: to %d %d %d, held %u frames", static_cast<int>(g_Hold[0]), static_cast<int>(g_Hold[1]), static_cast<int>(g_Hold[2]), g_HoldFrames);
}

inline void OnTick(uintptr_t player) {
    const uint32_t snd = __atomic_exchange_n(&g_Sound, 0u, __ATOMIC_ACQ_REL);
    if (snd) TitleMenu::impl::PlaySound(0, static_cast<Ui::Sfx>(snd));
    if (__atomic_exchange_n(&g_WarpAsked, 0u, __ATOMIC_ACQ_REL)) { if (g_WarpRun == CurrentRun().id) Warp(player); }
    else if (g_HoldFrames) { --g_HoldFrames; Move(player, g_Hold, false); }

    if (__atomic_exchange_n(&g_OrderAsked, 0u, __ATOMIC_ACQ_REL) && g_OrderRun == CurrentRun().id) HandOver();

    if (!__atomic_exchange_n(&g_Wanted, 0u, __ATOMIC_ACQ_REL)) return;
    if (!g_Phase.Closed() || !CurrentRun().active || !Active(Id::MarkerWarp)) return;
    if (!TitleMenu::impl::g_Texture) { PosHud::impl::SetStatus("Debug menu: can't be drawn"); return; }
    if (!TitleMenu::impl::ClaimScreen()) return;
    const char* map = Events::impl::MapName();
    g_World.map.Clear().Add(map ? map : "");
    for (int i = 0; i < 3; ++i) g_World.pos[i] = PosHud::impl::g_Pos[i];
    g_World.cleared = Entrances::Shuffled(CurrentRun().values) ? Entrances::ClearedBeasts() : 0;
    g_World.pinCount = PosHud::impl::ReadMarkers(g_World.pins, 64);
    LookWhatHeHas(g_World.have);
#if SELF_TEST == 2
    TryFlags();
#endif
    LookWhatIsTaken(g_World.taken);
    g_World.steps = g_StepsDone ? g_StepsDone() : 0;
    base::Log("Debug menu: open on map '%s', %u pin(s)", g_World.map.s, g_World.pinCount);
    g_Phase.Ask();
}

// ---- draw callback --------------------------------------------------------

// D-Pad Up and A together, in any order. Up alone still opens the ability menu; it
// closes again because the game sees every button released. Only if Up was pressed
// while playing: in the pause menu both have their own use.
inline void WatchButtons(bool closed) {
    static uint32_t s_Seq = 0;
    static unsigned s_Still = 0, s_Wait = 0;
    static bool s_Up = true, s_Both = true, s_Playing = false;
    const uint32_t seq = PosHud::impl::g_TickSeq;
    s_Still = seq != s_Seq ? 0 : s_Still + 1;
    s_Seq = seq;
    const bool up = base::pad::Held(Button::Up), both = up && base::pad::Held(Button::A);
    if (up && !s_Up) s_Playing = s_Still <= 3;
    if (!up || !closed || !CurrentRun().active || !Active(Id::MarkerWarp)) s_Playing = false;
    if (s_Playing) {
        base::pad::Hide(base::pad::Mask(Button::A), 4);
        if (both && !s_Both) { Store(g_Wanted, 1); s_Wait = 60; }
    }
    s_Up = up; s_Both = both;
    if (!Load(g_Wanted)) return;
    if (closed && s_Wait) { --s_Wait; base::pad::HideAll(4); }
    else Store(g_Wanted, 0);                   // the game didn't go on
}

inline void OnDraw(base::screen::Size) {
    namespace T = TitleMenu::impl;
    WatchButtons(g_Phase.Closed());
    const auto open = [] {
        g_World.run = &CurrentRun();
        g_World.names = &T::g_Names;
        g_Menu.Open(g_World);
    };
    if (!g_Phase.Shows(open)) return;
    const float pos[3] = {PosHud::impl::g_Pos[0], PosHud::impl::g_Pos[1], PosHud::impl::g_Pos[2]};
    if (__atomic_exchange_n(&g_OrderDone, 0u, __ATOMIC_ACQ_REL)) g_Menu.Given(g_GivenCount, g_GivenWhy, g_GivenHave);
    const bool stays = g_Menu.Tick(T::ReadPad(), pos);
    const Ui::Sfx s = g_Menu.TakeSound();
    if (s != Ui::Sfx::None) Store(g_Sound, static_cast<uint32_t>(s));
    if (!Load(g_OrderAsked) && g_Menu.TakeOrder(g_Order)) { g_OrderRun = CurrentRun().id; Store(g_OrderAsked, 1); }
    float to[3];
    if (g_Menu.TakeWarp(to)) {
        for (int i = 0; i < 3; ++i) g_WarpTo[i] = to[i];
        g_WarpRun = CurrentRun().id;
        Store(g_WarpAsked, 1);
    }
    if (!stays) return g_Phase.Close();
    T::g_Canvas.Begin(&T::g_Fonts);
    g_Menu.Draw(T::g_Canvas);
    T::Flush();
}

}  // namespace impl

inline void Init() {
    if (game::g_Column == game::k160) impl::FindPositionHook.Set(game::SceneMgr_getMapPosition, impl::OnFindPosition);
    else impl::MapPositionHook.Set(game::SceneMgr_getMapPosition, impl::OnMapPosition);
    PosHud::impl::g_OnTick.Add(impl::OnTick);
    base::screen::OnFrame(impl::OnDraw);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::DebugHost
