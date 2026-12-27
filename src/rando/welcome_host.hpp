#pragma once
// Says hello: the game side of welcome.hpp.
//
// The conversation it borrows is Demo007_1, "Sit by the fire until...": its flow is loaded from the title screen on (TitleBG.pack), nobody has to be
// there for it, and it asks a question. Only while ours runs:
//   event 6 (its start) -> 28 -> 27 (the camera)    as it is
//   event 27  goes on at 18 instead of 2
//   event 18  the first text, goes on at 0 instead of 20
//   event 0   the second text, with the choices in it -> 1
//   event 1   every answer leads to 39, its end
// What he starts with is one box: event 27 goes on at 0. After a greeting the conversation runs a second time for it.
//
// It is started as the game starts one (evt::Metadata with the names of flow and entry, given to the event manager), which says no while another
// event is on its way. Link has woken up when Demo102_0 ("Open your eyes") is over: skip.hpp sees every event.
#include <cstdint>
#include "common.hpp"
#include "welcome.hpp"
#if SWITCH_BUILD
#include "base/files.hpp"
#include "base/game_module.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "entrance_hooks.hpp"
#include "pos_hud.hpp"
#include "presets.hpp"
#include "skip.hpp"
#include "talk.hpp"
#include "title_menu.hpp"
#include "tracker_host.hpp"
#endif

namespace Rando::Welcome {

#if SWITCH_BUILD

namespace impl {

using Events::impl::ResStrEq;
using Events::impl::U64;
using Talk::impl::kEventSize;

inline constexpr char kFlow[] = "Demo007_1";
inline constexpr uint16_t kEvents = 40;

// ---- the conversation -----------------------------------------------------

// What is changed, and what was there. Under Events::impl::Lock.
inline uintptr_t g_Flowchart = 0, g_FlowFile = 0;    // 0: not loaded
inline bool g_Changed = false;
struct Said { uint64_t box[2 + Talk::impl::kMaxParams]; Talk::impl::Param text; struct { uint16_t len; char s[32]; } message; };
inline Said g_Said[2];
inline uint64_t g_WasBox[2];
inline uint16_t g_WasNext[3];
inline uint16_t g_WasCase[4];

inline uintptr_t Event(unsigned n) { return U64(g_Flowchart + 0x30) + kEventSize * n; }
inline uint8_t Type(unsigned n) { return *reinterpret_cast<const uint8_t*>(Event(n) + 8); }          // 0: action, 1: switch
inline uint16_t& Next(unsigned n) { return *reinterpret_cast<uint16_t*>(Event(n) + 0x0a); }          // of an action; a switch: how many cases
inline uint64_t& Box(unsigned n) { return *reinterpret_cast<uint64_t*>(Event(n) + 0x10); }
inline uint16_t& Case(unsigned n) { return *reinterpret_cast<uint16_t*>(U64(Event(1) + 0x18) + 8 * n + 4); }

inline constexpr uint8_t kTalks[2] = {18, 0};
enum Topic : uint8_t { kGreeting, kStart };
inline constexpr struct { uint8_t event; uint16_t was, now; } kNexts[3] = {{27, 2, 18}, {18, 20, 0}, {0, 1, 1}};
inline constexpr uint16_t kCases[4] = {14, 15, 16, 34}, kEnd = 39;

inline bool Expected() {                       // is it the flow this was written for?
    if (!g_Flowchart || *reinterpret_cast<const uint16_t*>(g_Flowchart + 0x16) != kEvents || !InMemory(U64(g_Flowchart + 0x30))) return false;
    for (const auto& n : kNexts) if (Type(n.event) != 0 || Next(n.event) != n.was) return false;
    if (Type(1) != 1 || Next(1) != 4 || !InMemory(U64(Event(1) + 0x18))) return false;
    unsigned seen = 0;                         // the cases may be in any order
    for (unsigned i = 0; i < 4; ++i) for (unsigned k = 0; k < 4; ++k) if (Case(i) == kCases[k]) seen |= 1u << k;
    return seen == 15 && Type(kEnd) == 0 && Next(kEnd) == 0xffff;
}
inline bool Change(Topic topic) {
    if (g_Changed || !Expected()) return false;
    for (unsigned t = 0; t < 2; ++t) {
        const uintptr_t box = Box(kTalks[t]);
        const int text = Talk::impl::ParamIndex(box, "MessageId");
        if (text < 0) return false;
        Said& s = g_Said[t];
        const char (&message)[32] = kMessages[topic == kGreeting ? t : CurrentRun().values[Id::AbilityStart] == Val::StartExtreme ? 3 : 2];
        s.message.len = static_cast<uint16_t>(Len(message));
        __builtin_memcpy(s.message.s, message, sizeof(message));
        s.text = {5, 0, 1, 0, 0, reinterpret_cast<uintptr_t>(&s.message)};
        __builtin_memcpy(s.box, reinterpret_cast<const void*>(box), 0x10 + 8u * *reinterpret_cast<const uint16_t*>(box + 2));
        s.box[2 + text] = reinterpret_cast<uintptr_t>(&s.text);
        g_WasBox[t] = box;
    }
    for (unsigned t = 0; t < 2; ++t) Box(kTalks[t]) = reinterpret_cast<uintptr_t>(g_Said[t].box);
    for (unsigned i = 0; i < 3; ++i) { g_WasNext[i] = Next(kNexts[i].event); Next(kNexts[i].event) = kNexts[i].now; }
    if (topic == kStart) Next(kNexts[0].event) = kTalks[1];
    for (unsigned i = 0; i < 4; ++i) { g_WasCase[i] = Case(i); Case(i) = kEnd; }
    return g_Changed = true;
}
inline void PutBack() {
    if (!g_Changed) return;
    for (unsigned t = 0; t < 2; ++t) Box(kTalks[t]) = g_WasBox[t];
    for (unsigned i = 0; i < 3; ++i) Next(kNexts[i].event) = g_WasNext[i];
    for (unsigned i = 0; i < 4; ++i) Case(i) = g_WasCase[i];
    g_Changed = false;
}

inline void OnFlowLoad(uintptr_t file) {
    if (file == g_FlowFile) { g_Flowchart = g_FlowFile = 0; g_Changed = false; }        // freed without Unrelocate
    if (!InMemory(file) || __builtin_memcmp(reinterpret_cast<const void*>(file), "BFEVFL", 6) != 0) return;
    const uint16_t flows = *reinterpret_cast<const uint16_t*>(file + 0x20);
    const uintptr_t list = U64(file + 0x28);
    if (!InMemory(list)) return;
    for (uint16_t f = 0; f < flows && f < 16; ++f) {
        const uintptr_t fc = U64(list + 8 * f);
        if (!InMemory(fc) || __builtin_memcmp(reinterpret_cast<const void*>(fc), "EVFL", 4) != 0 || !ResStrEq(U64(fc + 0x20), kFlow)) continue;
        g_Flowchart = fc;
        g_FlowFile = file;
    }
}
inline void OnFlowUnload(uintptr_t file) {
    if (file != g_FlowFile) return;
    PutBack();
    g_Flowchart = g_FlowFile = 0;
}

// ---- when -----------------------------------------------------------------

enum Stage : uint8_t { kNothing, kAsleep, kAwake, kTalking };
inline volatile uint8_t g_Stage = kNothing;
inline bool g_Greet = false, g_TellStart = false;      // what is still to be said

inline uintptr_t Manager() { const uintptr_t m = base::Variable<uintptr_t>(game::var_EventMgr); return InMemory(m) ? m : 0; }

inline bool Start(uintptr_t mgr) { return GameCalls::StartEvent(mgr, kFlow); }
inline void Remember() {
    const Str<160> text = FileText(BUILD_ID);
    base::MakeFolder(kFolder);
    const bool ok = base::WriteWhole(kFile, text.s, text.n);
    base::Log("Welcome: build %08x %s", BUILD_ID, ok ? "remembered" : "NOT remembered");
}

// Once per frame while Link exists and the game isn't paused.
inline void OnTick(uintptr_t) {
    static unsigned s_Quiet = 0, s_Tries = 0, s_Long = 0, s_Ran = 0;
    static uint32_t s_Frames = 0;
    static uint8_t s_Was = kNothing;
    if (g_Stage != s_Was) { s_Was = g_Stage; s_Quiet = s_Tries = s_Long = s_Ran = 0; }
    if (g_Stage == kNothing) return;
    const uintptr_t mgr = Manager();
    if (!mgr) return;
    const uint32_t frames = __atomic_load_n(&Skip::impl::g_EventFrames, __ATOMIC_RELAXED);
    const bool runs = frames != s_Frames;                          // an event: it counts every frame of it
    s_Frames = frames;
    s_Quiet = runs ? 0 : s_Quiet + 1;
#if SELF_TEST == 2
    static unsigned s_Look = 0;
    if (s_Look++ % 60 == 0) base::Log("Welcome: stage %u, quiet %u, scene %u", g_Stage, s_Quiet, Skip::impl::LastScene());
#endif
    if (g_Stage == kAsleep) {
        bool awake = Skip::impl::LastScene() == Skip::impl::kWakesUp;
#if SELF_TEST == 2
        awake = awake || Entrances::impl::Flag("Open_StartPoint");     // a loaded save
#endif
        if (awake && !runs) g_Stage = kAwake;
    } else if (g_Stage == kAwake) {
        if (s_Quiet < 45) return;                                  // on his feet, and nothing else going on
        s_Quiet = 0;
        bool changed;
        { Events::impl::Lock lock; changed = Change(g_Greet ? kGreeting : kStart); }
        const bool ok = changed && Start(mgr);
        base::Log("Welcome: %s", ok ? "started" : changed ? "the game doesn't start it" : "the conversation is not what was expected");
        if (ok) { g_Stage = kTalking; return; }
        { Events::impl::Lock lock; PutBack(); }
        if (!changed || ++s_Tries >= 40) g_Stage = kNothing;
    } else {
        // Not a moment too early: what runs reads the flow. If it never begins, it is let go after a while.
        ++s_Long;
        s_Ran += runs;
        if (s_Quiet < (s_Ran ? 45u : 1800u)) return;
        bool same;
        { Events::impl::Lock lock; PutBack(); same = Expected(); }
        const bool greeted = g_Greet;
        (greeted ? g_Greet : g_TellStart) = false;
        g_Stage = g_TellStart ? kAwake : kNothing;
        base::Log("Welcome: over after %u frames, %u of them talking; the conversation is %s", s_Long, s_Ran, same ? "as it was" : "gone or changed");
        if (greeted) Remember();
    }
}

inline void OnNewRun() {
    Tracker::OnRun();
    char text[64] = {};
    size_t n = 0;
    const bool seen = base::ReadWhole(kFile, text, sizeof(text) - 1, n) && Seen(text, BUILD_ID);
    { Events::impl::Lock lock; PutBack(); }
    __atomic_store_n(&Skip::impl::g_Scene, static_cast<uint8_t>(Skip::impl::kOther), __ATOMIC_RELAXED);
    const Run& r = CurrentRun();
    g_Greet = !seen;
    g_TellStart = false;
    for (unsigned a = 0; a < kAbilityCount; ++a) g_TellStart |= r.active && IsStartAbility(r.values, static_cast<Ability>(a), r.logic);
    g_Stage = g_Greet || g_TellStart ? kAsleep : kNothing;
    base::Log("Welcome: build %08x %s", BUILD_ID, seen ? "has been seen" : "is new, Link will be greeted");
}

}  // namespace impl

// A save is loaded: whoever plays on has been awake for long.
inline void OnLoad() {
    { Events::impl::Lock lock; impl::PutBack(); }
#if SELF_TEST == 2 && !defined(NO_GREETING)
    impl::g_Greet = impl::g_TellStart = true;
    impl::g_Stage = impl::kAsleep;             // to be tried without the way through a new game
#else
    impl::g_Stage = impl::kNothing;
#endif
}

inline void Init() {
    Events::impl::g_OnLoad.Add(impl::OnFlowLoad);
    Events::impl::g_OnUnload.Add(impl::OnFlowUnload);
    PosHud::impl::g_OnTick.Add(impl::OnTick);
    TitleMenu::impl::g_OnNewRun = impl::OnNewRun;
}

#else
inline void OnLoad() {}
inline void Init() {}
#endif

}  // namespace Rando::Welcome
