#pragma once
// The Hints page in the game (setting hint_currency): L + D-Pad Down opens it.
//
// THREADS. The draw callback runs the page; OnTick (the game's own frame, where
// the inventory can be read) opens it. What it asks for is handed back through
// g_Star and the run's HintBook:
//   - a star is placed from FrameHook, right after the UI's own frame function,
//     so on the thread that owns the map's icons;
//   - the price is taken from OnTick, which stands still while the game is
//     paused: the pause menu keeps pointers into the inventory it shows.
//
// 0.11.0 to 0.13.0 also had the page in the pause menu, right of System. It worked, but
// was taken out again on request: a page of its own is simpler.
#include <cstdint>
#include <wiixlaunch.hpp>
#include "debug_host.hpp"
#include "entrance_hooks.hpp"
#include "hint_menu.hpp"
#include "title_menu.hpp"

namespace WiiXLaunch::BotW::Rando::HintHost {

#if WIIXL_SWITCH

namespace impl {

namespace T = TitleMenu::impl;
using Chests::impl::MakeString;
using Chests::impl::PlainSafeString;
using Chests::impl::Plausible;

enum : uint32_t { kClosed, kAsked, kOpen };
enum : uint32_t { kStarNone, kStarAsked, kStarPlaced, kStarThere, kStarFull, kStarFailed };
inline uint32_t g_Phase = kClosed, g_Sound = 0, g_Star = kStarNone;
inline float g_StarAt[3] = {};                 // written before g_Star is set to kStarAsked
inline Ui::HintWorld g_World;                  // the game thread's while kClosed, else the draw callback's
inline Ui::HintMenu g_Menu;

inline uint32_t Load(const uint32_t& v) { return __atomic_load_n(&v, __ATOMIC_ACQUIRE); }
inline void Store(uint32_t& v, uint32_t to) { __atomic_store_n(&v, to, __ATOMIC_RELEASE); }

inline bool On() { const Run& r = CurrentRun(); return r.active && Hints::On(r.values) && T::g_Texture; }

// ---- the inventory --------------------------------------------------------

inline uintptr_t Pouch() {                     // uking::ui::PauseMenuDataMgr
    const uintptr_t m = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x1e18570));
    return Plausible(m) ? m : 0;
}
using Hints::CurrencyItem;

// The game can only say whether there are at least n.
inline int Count(const char* item) {
    PlainSafeString name;
    const uintptr_t pouch = Pouch(), fn = WiiXLaunch::ResolveTarget(0x009727c0);
    if (!item || !pouch || !fn || !MakeString(name, item)) return 0;
    auto atLeast = [&](int n) { return reinterpret_cast<bool (*)(uintptr_t, const PlainSafeString*, int, bool)>(fn)(pouch, &name, -n, false); };
    int lo = 0, hi = 1000;
    while (hi - lo > 1) { const int mid = (lo + hi) / 2; if (atLeast(mid)) lo = mid; else hi = mid; }
    return lo;
}
inline bool HasItem(const char* item) {
    PlainSafeString name;
    const uintptr_t pouch = Pouch(), fn = WiiXLaunch::ResolveTarget(0x009717f8);
    return pouch && fn && MakeString(name, item) && reinterpret_cast<bool (*)(uintptr_t, const PlainSafeString*)>(fn)(pouch, &name);
}

// Takes what hints have cost since the game last ran.
inline void PayUp() {
    Run& r = CurrentRun();
    const uint32_t owed = r.active ? r.hints.Owed() : 0;
    static uint32_t s_Wait = 0;                // short of them: don't count them every frame
    if (!owed) { s_Wait = 0; return; }
    if (s_Wait) { --s_Wait; return; }
    const char* item = CurrencyItem(r.values[Id::HintCurrency]);
    const uint32_t have = static_cast<uint32_t>(Count(item)), take = have < owed ? have : owed;
    PlainSafeString name;
    const uintptr_t fn = WiiXLaunch::ResolveTarget(0x00a9e458);      // uking::ui::increasePouchNumImpl(name, number)
    if (!take || !fn || !MakeString(name, item)) { s_Wait = 60; return; }
    reinterpret_cast<void (*)(const PlainSafeString*, int)>(fn)(&name, -static_cast<int>(take));
    r.hints.paid += take;
    WIIXL_LOG("Hints: paid %u %s, %u left", take, item, have - take);
}

// ---- the star -------------------------------------------------------------

// uking::ui::MapAppDataMgr: stamps at +0x610 (count) / +0x618 (list), in use if
// bit 4 of +0x3c is set; +0x650 the next free one.
inline uint32_t PlaceStar() {
    constexpr int kStarStamp = 0x1f;           // stamps are 0x1b up: sword, bow, shield, pot, star, ...
    const uintptr_t map = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x1e17ef8));
    const uintptr_t fn = WiiXLaunch::ResolveTarget(0x00965090);      // placeIconByTypeAtPos(type, position)
    if (!Plausible(map) || !fn || !*reinterpret_cast<const uint8_t*>(map + 0x28)) return kStarFailed;
    static float s_Marks[128][3];
    const unsigned n = PosHud::impl::ReadMarkers(s_Marks, 128);
    for (unsigned i = 0; i < n; ++i) {
        const float x = s_Marks[i][0] - g_StarAt[0], z = s_Marks[i][2] - g_StarAt[2];
        if (x * x + z * z < 9.0f) return kStarThere;
    }
    bool room = Plausible(*reinterpret_cast<const uintptr_t*>(map + 0x650));
    const int32_t count = *reinterpret_cast<const int32_t*>(map + 0x610);
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(map + 0x618);
    if (count <= 0 || count > 1000 || !Plausible(list)) return kStarFailed;
    for (int32_t i = 0; i < count && !room; ++i) {
        const uintptr_t mark = *reinterpret_cast<const uintptr_t*>(list + 8 * static_cast<uintptr_t>(i));
        room = Plausible(mark) && !(*reinterpret_cast<const uint32_t*>(mark + 0x3c) & 0x10);
    }
    if (!room) return kStarFull;
    reinterpret_cast<void (*)(uintptr_t, int, const float*)>(fn)(map, kStarStamp, g_StarAt);
    return kStarPlaced;
}

WIIXL_HOOK_DEFINE_TRAMPOLINE(FrameHook) {
    static void Callback(uintptr_t ui) {
        Orig(ui);
        if (Load(g_Star) != kStarAsked) return;
        const uint32_t r = PlaceStar();
        WIIXL_LOG("Hints: star at %d %d: %u", static_cast<int>(g_StarAt[0]), static_cast<int>(g_StarAt[2]), r);
        Store(g_Star, r);
    }
};

// ---- opening --------------------------------------------------------------

inline void Open() {
    if (Load(g_Phase) != kClosed || !T::ClaimScreen()) return;
    Run& r = CurrentRun();
    g_World.run = &r;
    g_World.names = &T::g_Names;
    g_World.balance = Count(CurrencyItem(r.values[Id::HintCurrency])) - static_cast<int>(r.hints.Owed());
    if (g_World.balance < 0) g_World.balance = 0;
    g_World.cleared = Entrances::ClearedBeasts();
    for (uint8_t& b : g_World.done) b = 0;
    for (unsigned n = 0; n < Entrances::kGateCount; ++n) {
        const bool done = Entrances::IsBeast(n) ? (g_World.cleared >> (n - kMonkCount) & 1) != 0
                                                : Entrances::impl::Flag(Entrances::Numbered("Clear_Dungeon", n).s);
        if (done) HintBook::Set(g_World.done, n);
    }
    for (unsigned i = 0; i < Hints::kItemHints; ++i)
        if (HasItem(kItemNames[Hints::kItems[i].item])) HintBook::Set(g_World.done, Hints::kFirstItem + i);
    WIIXL_LOG("Hints: opened, %d to spend", g_World.balance);
    Store(g_Phase, kAsked);
}

inline void Sound() {
    const uint32_t s = __atomic_exchange_n(&g_Sound, 0u, __ATOMIC_ACQ_REL);
    if (s) T::PlaySound(0, static_cast<Ui::Sfx>(s));
}

// Once per frame while Link exists and the game isn't paused.
inline void OnTick(uintptr_t) {
    PayUp();
    Sound();
    static bool s_WasDown = true;
    if (!On()) { s_WasDown = true; return; }
    const bool l = Controller::IsPressed(Button::L), down = l && Controller::IsPressed(Button::DDown);
    if (l) Controller::HoldButtonCapture(Controller::MaskFor(Button::DDown), 4);     // D-Pad Down whistles
    const bool pressed = down && !s_WasDown;
    s_WasDown = down;
    if (pressed) Open();
}

// ---- draw callback --------------------------------------------------------

inline void OnDraw(NVN::CommandBuffer* cmd, void* dst, int, int) {
    static uint32_t s_Seq = 0;
    static unsigned s_Stale = 0, s_Release = 0;
    const uint32_t phase = Load(g_Phase);
    if (phase == kClosed) {
        if (!s_Release) return;                // the press that closed it isn't for the game
        const Ui::Pad p = T::ReadPad();
        s_Release = p.a || p.b || p.l || p.r ? s_Release - 1 : 0;
        if (s_Release) Controller::HoldInputCapture(4);
        return;
    }
    const uint32_t seq = PosHud::impl::g_TickSeq;
    if (phase == kAsked) {
        T::EnsureNames();
        g_Menu.Open(g_World);
        s_Seq = seq; s_Stale = 0;
        Store(g_Phase, kOpen);
    }
    if (seq != s_Seq) { s_Seq = seq; s_Stale = 0; } else ++s_Stale;
    if (s_Stale > 60 || g_World.run != &CurrentRun()) {      // loading, the title screen
        WIIXL_LOG("Hints: closed, the game moved on");
        T::ReleaseScreen();
        Store(g_Phase, kClosed);
        return;
    }
    Controller::HoldInputCapture(16);
    const uint32_t star = Load(g_Star);
    if (star > kStarAsked) {
        if (star == kStarPlaced) g_Menu.Note("A star now marks it on your map");
        else if (star == kStarThere) g_Menu.Note("It is already marked on your map");
        else g_Menu.Note(star == kStarFull ? "No room for a star: remove a stamp, then try again" : "The star could not be placed", true);
        Store(g_Star, kStarNone);
    }
    const uint32_t spent = g_World.run->hints.spent;
    const bool open = g_Menu.Tick(T::ReadPad());
    if (g_World.run->hints.spent != spent) WIIXL_LOG("Hints: bought one for %u", g_World.run->hints.spent - spent);
    const Ui::Sfx s = g_Menu.TakeSound();
    if (s != Ui::Sfx::None) Store(g_Sound, static_cast<uint32_t>(s));
    float to[3];
    if (Load(g_Star) != kStarAsked && g_Menu.TakeStar(to)) {
        for (int i = 0; i < 3; ++i) g_StarAt[i] = to[i];
        Store(g_Star, kStarAsked);
    }
    if (!open) { s_Release = 120; T::ReleaseScreen(); Store(g_Phase, kClosed); return; }
    T::g_Canvas.Begin(&T::g_Fonts);
    g_Menu.Draw(T::g_Canvas);
    T::Flush(cmd, dst);
}

}  // namespace impl

inline void Init() {
    if (!TitleMenu::impl::Is190()) return;     // the instances and offsets above are 1.9.0's
    PosHud::impl::g_OnTick[1] = impl::OnTick;
    NVN::RegisterDrawCallback(impl::OnDraw);
    impl::FrameHook::Install(0x00a76424, 0);
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::HintHost
