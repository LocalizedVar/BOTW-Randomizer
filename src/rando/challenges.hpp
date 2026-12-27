#pragma once
// The Challenges section: starting with one heart, and permadeath. (One slot of each kind: slots.hpp.)
//
// ONE HEART. A new game starts with three. In the first moments with Link the game's own function lowers the maximum to one. That also writes the
// save flag, so nothing has to be remembered, and the game lowers Link's life to it by itself, every frame.
//
// PERMADEATH. When the Game Over screen opens, the run goes on the list of ended runs (fallen.hpp), and whatever is chosen there, it is the title
// screen. A save of an ended run still loads, but Link's life is set to 0 as soon as he can move.
#include <cstdint>
#include "base/files.hpp"
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "common.hpp"
#include "game_places.hpp"
#include "fallen.hpp"
#include "presets.hpp"
#include "run_state.hpp"
#include "slots.hpp"

namespace Rando::Challenges {

#if SWITCH_BUILD

namespace impl {

inline FallenList g_Fallen;
inline char g_File[kFallenFileMax];
inline bool g_FileRead = false;
inline bool g_Over = false;                // the run being played has ended
inline bool g_Lower = false;               // the one heart still has to be set
inline uint32_t g_Ticks = 0;               // with Link, since the run was started or loaded
inline volatile bool g_ScreenOpen = false; // the Game Over screen of an ended run

inline void ReadFallen() {
    if (g_FileRead) return;
    g_FileRead = true;
    size_t n = 0;
    if (base::ReadWhole(kFallenPath, g_File, sizeof(g_File) - 1, n)) g_Fallen.Parse(g_File, static_cast<unsigned>(n));
    base::Log("Permadeath: %u ended run(s) on the list", g_Fallen.count);
}

// uking::act::PlayerInfo's instance, 0 until it exists.
inline uintptr_t PlayerInfo() {
    const uintptr_t p = base::Variable<uintptr_t>(game::var_PlayerInfo);
    return Plausible(p) ? p : 0;
}
using GameCalls::Life;
using GameCalls::SetLife;

inline base::Hook<void(void* screen)> GameOverOpenHook;
inline void OnGameOverOpen(void* screen) {
    const Run& r = CurrentRun();
    if (r.active && r.values[Id::Permadeath]) {
        ReadFallen();
        g_Over = true;
        g_ScreenOpen = true;
        if (!g_Fallen.Has(r.id)) {
            g_Fallen.Add(r.id, r.seedText);
            const unsigned n = g_Fallen.Write(g_File, sizeof(g_File));
            base::MakeFolder(kFolder);
            const bool ok = n && base::WriteWhole(kFallenPath, g_File, n);
            base::Log("Permadeath: run %x (seed '%s') has ended, list %s", r.id, r.seedText, ok ? "saved" : "NOT saved");
        }
    }
    GameOverOpenHook.original(screen);
}
// The event that plays when nothing revives Link asks what was chosen on the Game Over screen: 7 is to go on, 6 the title screen.
inline int AfterGameOver(int chosen) {
    const Run& r = CurrentRun();
    if (!r.active || !r.values[Id::Permadeath]) return chosen;
    g_ScreenOpen = false;
    base::Log("Permadeath: Game Over choice %d, back to the title screen", chosen);
    return 6;
}
inline base::Hook<int()> GameOverResultHook;
inline int OnGameOverResult() { return AfterGameOver(GameOverResultHook.original()); }

}  // namespace impl

inline bool Ended(uint32_t runId) { impl::ReadFallen(); return impl::g_Fallen.Has(runId); }

// The current run was just started, or loaded from a save.
inline void OnNewRun() {
    impl::g_Over = false; impl::g_Ticks = 0;
    Slots::Reset(true);
    impl::g_Lower = CurrentRun().values[Id::Hearts] == Val::HeartsOne;
}
// True: this run is over.
inline bool OnLoaded() {
    const Run& r = CurrentRun();
    impl::g_Lower = false; impl::g_Ticks = 0;
    Slots::Reset(false);
    return impl::g_Over = r.active && r.values[Id::Permadeath] && Ended(r.id);
}
inline bool GameOverShown() { return impl::g_ScreenOpen; }
inline void OnTitle() { impl::g_ScreenOpen = false; }

// Once per frame while Link exists.
inline void Tick() {
    using namespace impl;
    if (!g_Lower && !g_Over) return;
    const uintptr_t info = PlayerInfo();
    if (!info) return;
    ++g_Ticks;
    if (g_Lower) {
        const int max = static_cast<int>(*reinterpret_cast<const float*>(info + game::in::playerInfo::maxLife));
        if (max == 12) {
            GameCalls::SetMaxLife(info, 4);
            SetLife(info, 4);
            g_Ticks = 0;
            base::Log("Hearts: starting with one");
        } else if (g_Ticks > 1800) {       // it stayed for a minute: nothing started the game over again
            g_Lower = false;
        }
    }
    if (g_Over && g_Ticks > 60 && Life(info) > 0) {
        SetLife(info, 0);
        static unsigned s_Logged = 0;
        if (s_Logged++ < 20) base::Log("Permadeath: this run is over, life set to 0");
    }
}

inline void Init() {
    impl::GameOverOpenHook.Set(game::ScreenGameOver_onOpenStart, impl::OnGameOverOpen);
    impl::GameOverResultHook.Set(game::getGameOverScreenResult, impl::OnGameOverResult);
}

#else
inline bool Ended(uint32_t) { return false; }
inline void OnNewRun() {}
inline bool OnLoaded() { return false; }
inline bool GameOverShown() { return false; }
inline void OnTitle() {}
inline void Tick() {}
inline void Init() {}
#endif

}  // namespace Rando::Challenges
