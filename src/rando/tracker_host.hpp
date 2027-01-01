#pragma once
// The tracker's game side: asks the game what Link has, keeps the time, and draws (tracker.hpp).
//
// The time runs in the draw callback, as pictures are drawn in every menu and loading screen,
// too. The run is over with the last hit: HyruleCastle<BeastGanonDead> plays Demo147_0, then sets
// the flag IsPlayed_Demo147_0, and saves with GameClear in the end.
#include <cstdint>
#include "common.hpp"
#include "game_places.hpp"
#include "summary.hpp"
#include "tracker.hpp"
#if CONSOLE_BUILD
#include "base/files.hpp"
#include "base/log.hpp"
#include "base/screen.hpp"
#include "abilities.hpp"
#include "entrance_hooks.hpp"
#include "events.hpp"
#include "hint_host.hpp"
#include "pos_hud.hpp"
#include "pouch.hpp"
#include "skip.hpp"
#include "title_menu.hpp"
#endif

namespace Rando::Tracker {

#if CONSOLE_BUILD

namespace impl {

using Lock = OneAtATime<State>;
// All three under Lock.
inline RunClock g_Clock;
inline State g_State;
inline bool g_StateNew = false;            // of the current run

inline bool GanonDefeated() {
    return Skip::impl::LastScene() == Skip::impl::kGanonFalls || Entrances::impl::Flag("IsPlayed_Demo147_0") || Entrances::impl::Flag("GameClear");
}
// What has been searched, for the summary.
inline void CountPlaces(Record& r) {
    r.chests = r.koroks = r.shrines = 0;
    r.rest = static_cast<decltype(r.rest)>(Events::impl::TradesMade());        // those have no flag
    for (unsigned p = 0; p < Places::kOldMan; ++p) {
        if (!GameCalls::GetBool(Places::Flag(p).s)) continue;
        const unsigned spot = p - kChestCount;
        ++(p < kChestCount ? r.chests : MonkShrine(spot) >= 0 ? r.shrines : IsKorok(spot) ? r.koroks : r.rest);
    }
}
inline bool IsOver() { Lock lock; return g_Clock.Done(); }
inline uint64_t StepsDone();
inline uint32_t g_SummaryAsked = 0;        // the drawing thread writes it down
inline uint32_t g_Looks = 0;               // with Link, since the run was started or loaded
// Writes down what he has found by now. Not before everything is loaded: for a moment the last game's things are still there.
inline void Remember(Run& r, bool saving) {
    constexpr uint32_t kFirst = 120, kEvery = 30;
    const uint32_t looks = __atomic_load_n(&g_Looks, __ATOMIC_RELAXED);
    if (saving ? looks <= kFirst : looks < kFirst || (looks - kFirst) % kEvery) return;
    const uint64_t done = StepsDone();
    Lock lock;
    Summary::Look(r.record, done, g_Clock.Ms(), looks == kFirst && !saving);
}
#if SELF_TEST == 2
inline bool g_Over = false;                    // "sd:/over.txt" is there: as if Ganon was defeated
#endif
inline void WatchEnd(Run& r) {
    if (!r.active) return;
    bool over = GanonDefeated();
#if SELF_TEST == 2
    over = over || g_Over;
#endif
    bool now;
    uint32_t ms;
    { Lock lock; now = g_Clock.Ended(over); ms = g_Clock.Ms(); }
    if (!now) return;
    base::Log("Timer: Ganon is defeated, %s", ClockText(ms).s);
    CountPlaces(r.record);
    r.playedMs = ms;
    r.done = true;
    TitleMenu::impl::AskSpoiler();
    __atomic_store_n(&g_SummaryAsked, 1u, __ATOMIC_RELEASE);
    __atomic_store_n(&HintHost::impl::g_JustOver, true, __ATOMIC_RELEASE);
}

// ---- the game's thread ----------------------------------------------------

inline State Look() {
    static constexpr const char* kRunes[4] = {"IsGet_Obj_RemoteBomb", "IsGet_Obj_Magnetglove", "IsGet_Obj_StopTimer", "IsGet_Obj_IceMaker"};
    using Entrances::impl::Flag;
    State s{};
    s.missing = __atomic_load_n(&Abilities::impl::g_Locked, __ATOMIC_RELAXED);
    s.beasts = static_cast<uint8_t>(Entrances::ClearedBeasts());
    for (unsigned b = 0; b < kBeastCount; ++b) s.champions = static_cast<uint8_t>(s.champions | (Win::impl::HasAbilityOf(b) ? 1u << b : 0u));
    for (unsigned i = 0; i < 4; ++i) {
        s.runes = static_cast<uint8_t>(s.runes | (Flag(kRunes[i]) ? 1u << i : 0u));
        s.shrines = static_cast<uint8_t>(s.shrines | (Flag(Entrances::Numbered("Clear_Dungeon", EntranceTable::kPlateau[i]).s) ? 1u << i : 0u));
    }
    s.glider = Pouch::Has(kItemNames[kParagliderItem]);
    s.win = Win::impl::Look();
    return s;
}
// The steps of the route that are done, a bit for each Route::Goal. For the summary, the Hints page and the debug menu.
inline uint64_t StepsDone() {
    const State s = Look();
    const Win::Progress& w = s.win;
    uint64_t done = 0;
    const auto add = [&](unsigned goal, bool yes) { if (yes) done |= Route::One(goal); };
    for (unsigned i = 0; i < 4; ++i) add(Route::kRunes + i, s.runes >> i & 1);
    for (unsigned b = 0; b < kBeastCount; ++b) { add(Route::kClear + b, s.beasts >> b & 1); add(Route::kPower + b, s.champions >> b & 1); }
    add(Route::kLeave, Entrances::impl::Flag(Places::kOldManFlag));
    add(Route::kMemories, w.have[2] >= Win::HowMany(CurrentRun().values, 2));
    add(Route::kSword, w.have[3] != 0);
    add(Route::kGanon, GanonDefeated());
    for (unsigned a = 0; a < kAbilityCount; ++a) add(a, Pouch::Has(kItemNames[kFirstAbility + a]));
    add(Route::kGlider, s.glider);
    return done;
}
// Once per frame while Link exists and the game isn't paused.
inline void OnTick(uintptr_t) {
    static uint32_t s_Run = ~0u;
    static unsigned s_Wait = 0;
    Run& r = CurrentRun();
    if (!r.active) return;
    __atomic_fetch_add(&g_Looks, 1u, __ATOMIC_RELAXED);
    Remember(r, false);
    WatchEnd(r);
    if (!AnyRows(r.values)) return;
    const uint32_t index = g_RunIndex.load(std::memory_order_acquire);
    if (index == s_Run && ++s_Wait < 20) return;
    s_Run = index; s_Wait = 0;
    const State s = Look();
    Lock lock;
    g_State = s;
    g_StateNew = true;
}

// ---- the drawing thread ---------------------------------------------------

inline Icons::Loader g_Icons;
struct GameFiles {
    bool Whole(const char* path, uint8_t* to, uint32_t most, uint32_t& size) {
        size_t n = 0;
        if (!TitleMenu::impl::ReadGameFile(path, to, most, n) || n >= most) return false;
        size = static_cast<uint32_t>(n);
        return true;
    }
    bool Part(const char* path, uint32_t at, uint8_t* to, uint32_t size) {
        nn::fs::FileHandle h{};
        if (nn::fs::OpenFile(&h, Str<128>().Add("content:/").Add(path).s, nn::fs::kOpenRead) != 0) return false;
        const bool ok = nn::fs::ReadFile(h, at, to, size) == 0;
        nn::fs::CloseFile(h);
        return ok;
    }
};
inline void LoadIcons() {
    if (g_Icons.Finished()) return;
#if WIIU_BUILD
    constexpr Icons::Places places = Icons::kPlacesWiiU;
#else
    const Icons::Places places = {{game::in::symbols::orb, game::in::symbols::beasts}};
#endif
    g_Icons.Step(GameFiles{}, base::screen::ChangeTexture, places);
    if (g_Icons.Finished()) base::Log("Tracker: %u of %u pictures", g_Icons.Count(), static_cast<unsigned>(Icons::kPicCount) - 1);
}

// A shop's panel with the price is where ours is. While Link looks at something on a counter the game
// asks for its price in every frame (shop_hooks.hpp); then he may be talking about it.
// A seller's list is made once, during the talk.
inline uint32_t g_PriceShown = 0;                // the last of those frames, 0: none
inline bool AtCounter(uint32_t seq) {
    static bool s_At = false;
    static uint32_t s_Events = 0, s_Seq = 0, s_Quiet = 0;
    const uint32_t shown = __atomic_load_n(&g_PriceShown, __ATOMIC_RELAXED), events = __atomic_load_n(&Skip::impl::g_EventFrames, __ATOMIC_RELAXED);
    if (events != s_Events) s_Quiet = 0; else if (seq != s_Seq) ++s_Quiet;
    s_Events = events;
    s_Seq = seq;
    if (shown && seq - shown < 8) return s_At = true;
    return s_At = s_At && s_Quiet < 8;
}

inline void WriteSummary() {
    static char s_Text[Summary::kTextMax];
    const Run& r = CurrentRun();
    const uint32_t n = Summary::Write(r, s_Text, sizeof(s_Text));
    base::MakeFolder(kFolder); base::MakeFolder(Summary::kFolder);
    unsigned number = 1;                                   // the first that is free
    while (number < Summary::kMaxCopies && !base::IsMissing(Summary::Path(r, number).s)) ++number;
    const Str<192> path = Summary::Path(r, number);
    const bool ok = n && base::WriteWhole(path.s, s_Text, n);
    base::Log("Summary: %s %s", path.s, ok ? "written" : "NOT written");
}
inline void OnDraw(base::screen::Size) {
    namespace T = TitleMenu::impl;
    if (__atomic_exchange_n(&g_SummaryAsked, 0u, __ATOMIC_ACQ_REL) && CurrentRun().active) WriteSummary();
    static uint64_t s_Last = 0;
    static uint32_t s_Seq = 0, s_Still = 1000, s_Run = ~0u;
    static Entrances::Map s_Doors;
    const uint64_t now = base::Ticks(), passed = s_Last ? now - s_Last : 0;
    s_Last = now;
    const Run& r = CurrentRun();
    const uint64_t title = __atomic_load_n(&T::g_TitleSeen, __ATOMIC_RELAXED);
    if (!r.active || T::Phase() != T::kClosed || (title && now < title + base::kTicksPerSecond / 2)) return;
    State s;
    uint32_t ms;
    bool done, known;
    {
        Lock lock;
        g_Clock.Add(passed);
        ms = g_Clock.Ms(); done = g_Clock.Done(); s = g_State; known = g_StateNew;
    }
    if (!Any(r.values) || !T::g_Texture) return;
    if (AnyRows(r.values)) LoadIcons();
    const uint32_t index = g_RunIndex.load(std::memory_order_acquire);
    if (index != s_Run) { s_Run = index; s_Doors = Entrances::Build(r.values, r.seed); }
    // While Link stands still for good it is a loading screen, the inventory or the map.
    const uint32_t seq = PosHud::impl::g_TickSeq;
    if (seq != s_Seq) { s_Seq = seq; s_Still = 0; } else if (s_Still < 1000) ++s_Still;
    if (__atomic_load_n(&T::g_ScreenTaken, __ATOMIC_ACQUIRE)) return;
    T::g_Canvas.Begin(&T::g_Fonts);
    if (s_Still < 15 && !AtCounter(seq)) Panel().Draw(T::g_Canvas, r, s, s_Doors, ms, done, known, [](unsigned pic) { return g_Icons.Has(pic); });
    else Panel::DrawSmall(T::g_Canvas, r, ms, done);
    T::Flush();
}

}  // namespace impl

// The current run was just started, or loaded from a save.
inline void OnRun() {
#if SELF_TEST == 2                             // the save it is tried with is older than these settings
    if (Values& v = CurrentRun().values; !Any(v)) v[Id::Timer] = v[Id::BeastTracker] = v[Id::PlateauTracker] = v[Id::GanonTracker] = 1;
#endif
    const Run& r = CurrentRun();
    impl::Lock lock;
    impl::g_StateNew = false;
    __atomic_store_n(&impl::g_Looks, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&HintHost::impl::g_JustOver, false, __ATOMIC_RELEASE);
    if (!r.active) return;
    impl::g_Clock.Begin(r.id, r.seed, r.playedMs, r.done);
    base::Log("Timer: run %08x goes on at %s, %s in the save%s", r.id, ClockText(impl::g_Clock.Ms()).s, ClockText(r.playedMs).s,
              impl::g_Clock.Done() ? ", final" : "");
}
inline void BeforeSave() {
    Run& r = CurrentRun();
    if (!r.active) return;
    impl::Remember(r, true);
    impl::WatchEnd(r);
    impl::Lock lock;
    r.playedMs = impl::g_Clock.Ms();
    r.done = impl::g_Clock.Done();
}

inline void Init() {
    PosHud::impl::g_OnTick.Add(impl::OnTick);
    base::screen::OnFrame(impl::OnDraw);
    DebugHost::impl::g_StepsDone = impl::StepsDone;
    HintHost::impl::g_IsOver = impl::IsOver;
    HintHost::impl::g_CountPlaces = impl::CountPlaces;
}

#else
inline void OnRun() {}
inline void BeforeSave() {}
inline void Init() {}
#endif

}  // namespace Rando::Tracker
