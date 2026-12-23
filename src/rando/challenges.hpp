#pragma once
// The Challenges section: starting with one heart, and permadeath.
//
// ONE HEART. A new game starts with MaxHartValue 12 (quarter hearts). In the
// first moments with Link the game's own uking::act::PlayerInfo::
// setMaxHeartValue (1.5.0 0x8546f0, 1.9.0 0xcc70e4) lowers it to 4. That
// also writes the save flag, so nothing has to be remembered. The game lowers
// Link's life to the new maximum itself, every frame (updateHpStaminaStatus-
// EffectToGameData 0x88f9b4 / 0xcf0b94), also when it hands back three hearts
// after a Game Over.
//
// PERMADEATH. The event that plays when nothing revives Link (Demo006_0) opens
// the Game Over screen, then asks uking::ui::getGameOverScreenResult (0xa968b4
// / 0xe7b280) what was chosen: 7 = continue, 6 = quit to the title screen.
//   - The screen opening (ScreenGameOver::onOpenStart 0xa0a5f4 / 0xe124a8) puts
//     the run on the list of ended runs (fallen.hpp).
//   - The answer is always 6.
//   - A save of an ended run still loads, from the title screen or the pause
//     menu, but Link's life is set to 0 as soon as he can move.
//     PlayerNormal::calc_ (0x82e8f0 / 0xca8ed8) ends him on life <= 0, once
//     fairies and Mipha's Grace are used up.
#include <cstdint>
#include <wiixlaunch.hpp>
#include "fallen.hpp"
#include "presets.hpp"
#include "run_state.hpp"

namespace WiiXLaunch::BotW::Rando::Challenges {

#if WIIXL_SWITCH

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
    if (FS::ReadFile(kFallenPath, g_File, sizeof(g_File) - 1, &n) || FS::ReadFile(kOldFallenPath, g_File, sizeof(g_File) - 1, &n)) g_Fallen.Parse(g_File, static_cast<unsigned>(n));
    WIIXL_LOG("Permadeath: %u ended run(s) on the list", g_Fallen.count);
}

inline bool Ptr(uintptr_t p) { return p >= 0x1000000 && p < 0x8000000000ull && (p & 7) == 0; }
// uking::act::PlayerInfo's instance, 0 until it exists.
inline uintptr_t PlayerInfo() {
    uintptr_t at = 0;
    if (WiiXLaunch::Port::IsReferenceBuild()) at = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x2579790));
    else if (const char* n = WiiXLaunch::GameVersion::Name(); n && __builtin_strcmp(n, "1.9.0") == 0) at = WiiXLaunch::ResolveTargetRaw(0x1e13ed0);
    const uintptr_t p = Ptr(at) ? *reinterpret_cast<const uintptr_t*>(at) : 0;
    return Ptr(p) ? p : 0;
}
inline int Life(uintptr_t info) {
    const uintptr_t fn = WiiXLaunch::ResolveTarget(0x00854790);
    return fn ? reinterpret_cast<int (*)(uintptr_t)>(fn)(info) : 0;
}
inline void SetLife(uintptr_t info, int quarters) {
    if (const uintptr_t fn = WiiXLaunch::ResolveTarget(0x0085475c)) reinterpret_cast<void (*)(uintptr_t, int)>(fn)(info, quarters);
}

WIIXL_HOOK_DEFINE_TRAMPOLINE(GameOverOpenHook) {
    static void Callback(void* screen) {
        const Run& r = CurrentRun();
        if (r.active && r.values[Id::Permadeath]) {
            ReadFallen();
            g_Over = true;
            g_ScreenOpen = true;
            if (!g_Fallen.Has(r.id)) {
                g_Fallen.Add(r.id, r.seedText);
                const unsigned n = g_Fallen.Write(g_File, sizeof(g_File));
                FS::MakeDir(kFolder);
                const bool ok = n && FS::WriteFile(kFallenPath, g_File, n);
                WIIXL_LOG("Permadeath: run %x (seed '%s') has ended, list %s", r.id, r.seedText, ok ? "saved" : "NOT saved");
            }
        }
        Orig(screen);
    }
};
WIIXL_HOOK_DEFINE_TRAMPOLINE(GameOverResultHook) {
    static int Callback() {
        const int chosen = Orig();
        const Run& r = CurrentRun();
        if (!r.active || !r.values[Id::Permadeath]) return chosen;
        g_ScreenOpen = false;
        WIIXL_LOG("Permadeath: Game Over choice %d, back to the title screen", chosen);
        return 6;
    }
};

}  // namespace impl

inline bool Ended(uint32_t runId) { impl::ReadFallen(); return impl::g_Fallen.Has(runId); }

// The current run was just started, or loaded from a save.
inline void OnNewRun() {
    impl::g_Over = false; impl::g_Ticks = 0;
    impl::g_Lower = CurrentRun().values[Id::Hearts] == Val::HeartsOne;
}
// True: this run is over.
inline bool OnLoaded() {
    const Run& r = CurrentRun();
    impl::g_Lower = false; impl::g_Ticks = 0;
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
        const int max = static_cast<int>(*reinterpret_cast<const float*>(info + 0xa0));
        const uintptr_t setMax = WiiXLaunch::ResolveTarget(0x008546f0);
        if (max == 12 && setMax) {
            reinterpret_cast<void (*)(uintptr_t, int)>(setMax)(info, 4);
            SetLife(info, 4);
            g_Ticks = 0;
            WIIXL_LOG("Hearts: starting with one");
        } else if (g_Ticks > 1800) {       // it stayed for a minute: nothing started the game over again
            g_Lower = false;
        }
    }
    if (g_Over && g_Ticks > 60 && Life(info) > 0) {
        SetLife(info, 0);
        static unsigned s_Logged = 0;
        if (s_Logged++ < 20) WIIXL_LOG("Permadeath: this run is over, life set to 0");
    }
}

inline void Init() {
    impl::GameOverOpenHook::Install(0x00a0a5f4, 0);
    impl::GameOverResultHook::Install(0x00a968b4, 0);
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

}  // namespace WiiXLaunch::BotW::Rando::Challenges
