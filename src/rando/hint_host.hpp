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
#include <cstdint>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "common.hpp"
#include "game_places.hpp"
#include "base/files.hpp"
#include "base/pad.hpp"
#include "base/screen.hpp"
#include "bought.hpp"
#include "debug_host.hpp"
#include "entrance_hooks.hpp"
#include "hint_menu.hpp"
#include "menu_phase.hpp"
#include "pouch.hpp"
#include "sd_card.hpp"
#include "title_menu.hpp"

namespace Rando::HintHost {

#if CONSOLE_BUILD

namespace impl {

namespace T = TitleMenu::impl;
using base::pad::Button;
using Chests::impl::MakeString;
using Chests::impl::PlainSafeString;

inline MenuPhase g_Phase{"Hints"};
enum : uint32_t { kStarNone, kStarAsked, kStarPlaced, kStarThere, kStarFull, kStarFailed };
inline uint32_t g_Sound = 0, g_Star = kStarNone;
inline float g_StarAt[3] = {};                 // written before g_Star is set to kStarAsked
inline Ui::HintWorld g_World;                  // the game thread's while it is closed, else the draw callback's
inline Ui::HintMenu g_Menu;

// From tracker_host.hpp, which knows when Ganon is defeated.
inline bool (*g_IsOver)() = nullptr;
inline void (*g_CountPlaces)(Record&) = nullptr;
inline bool g_JustOver = false;                // to be shown on the title screen
inline bool Over() { return g_IsOver && g_IsOver(); }
inline bool On() { const Run& r = CurrentRun(); return r.active && (Hints::HasPage(r.values) || Over()) && T::g_Texture; }

// ---- paying ---------------------------------------------------------------

using Hints::CurrencyItem;

inline BoughtFile<SdCard> g_Bought;            // the drawing thread adds, the saving thread asks
using BoughtLock = OneAtATime<BoughtFile<SdCard>>;
inline void WriteDown(const Run& r) {
    const BoughtLock lock;
    base::MakeFolder(kFolder);
    if (r.id && !g_Bought.Add(r.id, r.hints)) base::Log("Hints: NOT written down, loading an older save gives the price back");
}

// Takes what hints have cost since the game last ran.
inline void PayUp() {
    Run& r = CurrentRun();
    const uint32_t owed = r.active ? r.hints.Owed() : 0;
    static uint32_t s_Wait = 0;                // short of them: don't count them every frame
    if (!owed) { s_Wait = 0; return; }
    if (s_Wait) { --s_Wait; return; }
    const char* item = CurrencyItem(r.values[Id::HintCurrency]);
    const uint32_t have = static_cast<uint32_t>(Pouch::Count(item)), take = have < owed ? have : owed;
    const PlainSafeString name = MakeString(item);
    const uintptr_t fn = base::At(game::increasePouchNumImpl);      // uking::ui::increasePouchNumImpl(name, number)
    if (!take || !fn) { s_Wait = 60; return; }
    reinterpret_cast<void (*)(const PlainSafeString*, int)>(fn)(&name, -static_cast<int>(take));
    r.hints.paid += take;
    base::Log("Hints: paid %u %s, %u left", take, item, have - take);
}

// ---- the star -------------------------------------------------------------

// uking::ui::MapAppDataMgr has the stamps.
inline uint32_t PlaceStar() {
    constexpr int kStarStamp = 0x1f;           // stamps are 0x1b up: sword, bow, shield, pot, star, ...
    const uintptr_t map = *reinterpret_cast<const uintptr_t*>(base::At(game::var_MapData));
    const uintptr_t fn = base::At(game::MapAppDataMgr_placeIconByTypeAtPos);      // placeIconByTypeAtPos(type, position)
    if (!Plausible(map) || !fn || !*reinterpret_cast<const uint8_t*>(map + game::in::mapMenu::ready)) return kStarFailed;
    static float s_Marks[128][3];
    const unsigned n = PosHud::impl::ReadMarkers(s_Marks, 128);
    for (unsigned i = 0; i < n; ++i) {
        const float x = s_Marks[i][0] - g_StarAt[0], z = s_Marks[i][2] - g_StarAt[2];
        if (x * x + z * z < 9.0f) return kStarThere;
    }
    bool room = Plausible(*reinterpret_cast<const uintptr_t*>(map + game::in::mapMenu::freeStamp));
    const int32_t count = *reinterpret_cast<const int32_t*>(map + game::in::mapMenu::stampCount);
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(map + game::in::mapMenu::stamps);
    if (count <= 0 || count > 1000 || !Plausible(list)) return kStarFailed;
    for (int32_t i = 0; i < count && !room; ++i) {
        const uintptr_t mark = *reinterpret_cast<const uintptr_t*>(list + GameCalls::kPointer * static_cast<uintptr_t>(i));
        room = Plausible(mark) && !(*reinterpret_cast<const uint32_t*>(mark + game::in::mapMenu::stampFlags) & 0x10);
    }
    if (!room) return kStarFull;
    reinterpret_cast<void (*)(uintptr_t, int, const float*, bool)>(fn)(map, kStarStamp, g_StarAt,
                                                                       false);    // (the last one only in 1.6.0, for stamps Link sets himself)
    return kStarPlaced;
}

inline base::Hook<void(uintptr_t ui)> FrameHook;
inline void OnFrame(uintptr_t ui) {
    FrameHook.original(ui);
    if (Load(g_Star) != kStarAsked) return;
    const uint32_t r = PlaceStar();
    base::Log("Hints: star at %d %d: %u", static_cast<int>(g_StarAt[0]), static_cast<int>(g_StarAt[2]), r);
    Store(g_Star, r);
}

// ---- opening --------------------------------------------------------------

inline void Open() {
    if (!g_Phase.Closed() || !T::ClaimScreen()) return;
    Run& r = CurrentRun();
    g_World.run = &r;
    g_World.names = &T::g_Names;
    g_World.over = Over();
    g_World.title = false;
    if (Record& c = r.record; g_World.over && g_CountPlaces && !(c.chests | c.koroks | c.shrines | c.rest)) g_CountPlaces(c);   // ended before 1.4.0
    const char* const currency = CurrencyItem(r.values[Id::HintCurrency]);
    g_World.balance = currency ? Pouch::Count(currency) - static_cast<int>(r.hints.Owed()) : 0;
    g_World.steps = DebugHost::impl::g_StepsDone ? DebugHost::impl::g_StepsDone() : 0;
    if (g_World.balance < 0) g_World.balance = 0;
    g_World.cleared = Entrances::ClearedBeasts();
    for (uint8_t& b : g_World.done) b = 0;
    for (unsigned n = 0; n < Entrances::kGateCount; ++n) {
        const bool done = Entrances::IsBeast(n) ? (g_World.cleared >> (n - kMonkCount) & 1) != 0
                                                : Entrances::impl::Flag(Entrances::Numbered("Clear_Dungeon", n).s);
        if (done) HintBook::Set(g_World.done, n);
    }
    for (unsigned i = 0; i < Hints::kItemHints; ++i)
        if (Pouch::Has(kItemNames[Hints::kItems[i].item])) HintBook::Set(g_World.done, Hints::kFirstItem + i);
    base::Log("Hints: opened, %d to spend", g_World.balance);
    g_Phase.Ask();
}

// On the title screen, once Ganon is defeated and everybody has been thanked. On the drawing thread.
inline void ShowSummary() {
    if (!__atomic_load_n(&g_JustOver, __ATOMIC_ACQUIRE) || !MenuPhase::AtTitle() || T::Phase() != T::kClosed) return;
    if (!g_Phase.Closed() || !T::g_Texture || !CurrentRun().active || !T::ClaimScreen()) return;
    __atomic_store_n(&g_JustOver, false, __ATOMIC_RELEASE);
    g_World = {};
    g_World.run = &CurrentRun();
    g_World.names = &T::g_Names;
    g_World.over = g_World.title = true;
    base::Log("Hints: the summary");
    g_Phase.Ask(true);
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
    const bool l = base::pad::Held(Button::L), down = l && base::pad::Held(Button::Down);
    if (l) base::pad::Hide(base::pad::Mask(Button::Down), 4);     // D-Pad Down whistles
    const bool pressed = down && !s_WasDown;
    s_WasDown = down;
    if (pressed) Open();
}

// ---- draw callback --------------------------------------------------------

inline void OnDraw(base::screen::Size) {
    ShowSummary();
    if (!g_Phase.Shows([] { g_Menu.Open(g_World); })) return;
    if (g_World.run != &CurrentRun()) return g_Phase.Leave();
    const uint32_t star = Load(g_Star);
    if (star > kStarAsked) {
        if (star == kStarPlaced) g_Menu.Note("A star now marks it on your map");
        else if (star == kStarThere) g_Menu.Note("It is already marked on your map");
        else g_Menu.Note(star == kStarFull ? "No room for a star: remove a stamp, then try again" : "The star could not be placed", true);
        Store(g_Star, kStarNone);
    }
    const uint32_t spent = g_World.run->hints.spent;
    const bool stays = g_Menu.Tick(T::ReadPad());
    if (g_World.run->hints.spent != spent) {
        base::Log("Hints: bought one for %u", g_World.run->hints.spent - spent);
        WriteDown(*g_World.run);               // before the answer is shown
    }
    const Ui::Sfx s = g_Menu.TakeSound();
    if (s != Ui::Sfx::None) Store(g_World.title ? T::g_Sound : g_Sound, static_cast<uint32_t>(s));
    float to[3];
    if (Load(g_Star) != kStarAsked && g_Menu.TakeStar(to)) {
        for (int i = 0; i < 3; ++i) g_StarAt[i] = to[i];
        Store(g_Star, kStarAsked);
    }
    if (!stays) return g_Phase.Close();
    T::g_Canvas.Begin(&T::g_Fonts);
    g_Menu.Draw(T::g_Canvas);
    T::Flush();
}

}  // namespace impl

// A save was loaded: the hints that were bought after it was made. Returns what they cost, which Link owes again.
inline uint32_t AddBought(Run& r) {
    const impl::BoughtLock lock;
    const HintBook* const all = r.active ? impl::g_Bought.Find(r.id) : nullptr;
    const uint32_t spent = r.hints.spent;
    if (const unsigned n = all ? AddHints(r.hints, *all, r.values) : 0) base::Log("Hints: %u bought after this save, %u to pay again", n, r.hints.spent - spent);
    return r.hints.spent - spent;
}

inline void Init() {
    PosHud::impl::g_OnTick.Add(impl::OnTick);
    base::screen::OnFrame(impl::OnDraw);
    impl::FrameHook.Set(game::Manager_calcFrame, impl::OnFrame);
}

#else
inline uint32_t AddBought(Run&) { return 0; }
inline void Init() {}
#endif

}  // namespace Rando::HintHost
