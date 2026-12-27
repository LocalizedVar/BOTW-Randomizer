#pragma once
// Cutscene auto-skip and faster text.
// Configured by the run's settings (settings.hpp, Quality of Life).
//
// CUTSCENES - through the game's own skip, so the event still ends the way a
// manual skip ends it (flags, items, warps).
//   uking::event::EventPlayer::handleEventSkip (1.5.0 0x8ade40, 1.9.0 0xd0a244,
//   same logic on both) runs every frame for the playing event. Its state at
//   EventPlayer+0x10: 0 not skippable, 1 / 4 skippable, 2 skip prompt open,
//   3 skip committed. Committing is "state = 3; event(+0x08)->flags(+0x340) |=
//   1 << 37", exactly what the game does when + is pressed on the open prompt.
//   AutoSkip does that as soon as the event is skippable.
//   ksys::evt::DemoInfo::isForbidSkip (0xda5d08 / 0x110574c) is true for the 3
//   cutscenes whose .bdemo says "Forbid" (Demo103_0, Demo700_0, Demo701_0);
//   "On (Experimental)" makes it false.
//   Events the game never makes skippable (state stays 0) are logged with the
//   strings found in the event object, to work out what they have in common.
//
// TEXT SPEED - eui::LetterAnimControl::Update(float dt) (1.5.0 0xbd94d4, 1.9.0
//   0xf55158, same fields) writes the letters out: +0x54 time += speed * dt,
//   +0x5e running, +0x60 flush mode (0 none, 1 flush but keep pauses, 2 flush),
//   cleared when the page is done. Instant Talking sets flush
//   mode 2, which the game itself uses to show a page at once. (Running the
//   dialog's onUpdate several times a frame did nothing: it doesn't do this.)
//
// AUTO-ADVANCE - by pressing A for the player, through the Npad hooks
//   (controller.hpp g_InjectButtons), so the dialog reacts as to a real press.
//   ksys::ui::ScreenMessageDialog::onUpdate (1.5.0 0x10b3920; 1.9.0 0x13f4584,
//   vtable slot 94 -> 96) runs each frame. State at +0x350 (1.9.0 +0x368),
//   choice data at +0x300 (1.9.0 +0x318), count at that +0x61. States seen in
//   game with manual presses (22 Dec 2026, 182 transitions):
//     1 text typing           -> 2, or -> 4 when the box has choices
//     2 page shown, waiting   -> 5 / 10 next page or message, -> 6 closing
//     4 choices opening       -> 3 choices open -> 6
//     5, 10 between pages     -> 1;  6 -> 7 -> 10 closing
//   A is pressed in state 2: never when the box has
//   choices or in states 3/4, at most 3 presses per state, so if a press
//   changes nothing it stops until the state moves on. The nonsense people talk
//   while Link can't (talk.hpp) is left on screen for 3 seconds first: it is only
//   one page, and it says why the conversation is over.
#include <atomic>
#include <cstdint>
#include "common.hpp"
#include "settings.hpp"
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_places.hpp"
#include "base/pad.hpp"
#include "base/system.hpp"

namespace Rando::Skip {

#if SWITCH_BUILD

namespace impl {


// ---- cutscene diagnostics -------------------------------------------------

inline bool PrintableRun(const char* s, unsigned max, unsigned& len) {
    len = 0;
    if (!max || !((s[0] >= 'A' && s[0] <= 'Z') || (s[0] >= 'a' && s[0] <= 'z'))) return false;
    while (len < max && s[len] >= 0x20 && s[len] < 0x7f) ++len;
    return len >= 5 && len < max && s[len] == '\0';
}

// Up to 4 strings in or pointed to by the event object, for the log. (The log
// formatter has no %llx or %.*s, so this builds the text itself.)
inline void Append(char* out, unsigned& o, unsigned cap, const char* s, unsigned n) {
    for (unsigned i = 0; i < n && s[i] && o + 1 < cap; ++i) out[o++] = s[i];
}
inline void AppendHex(char* out, unsigned& o, unsigned cap, unsigned v) {
    char d[8]; int k = 0;
    do { d[k++] = "0123456789abcdef"[v & 15]; v >>= 4; } while (v);
    while (k && o + 1 < cap) out[o++] = d[--k];
}

inline void LogEventStrings(uintptr_t ev, const char* tag, uint32_t state, uint64_t flags) {
    char out[240]; unsigned o = 0; unsigned found = 0;
    const uint64_t span = base::Readable(ev, 0x600);
    for (uintptr_t off = 0; off + 8 <= span && found < 5; off += 8) {
        const char* inl = reinterpret_cast<const char*>(ev + off);
        unsigned len = 0;
        const char* str = nullptr;
        if (PrintableRun(inl, static_cast<unsigned>(span - off < 64 ? span - off : 64), len)) {
            str = inl;
        } else {
            const uintptr_t p = *reinterpret_cast<const uintptr_t*>(ev + off);
            if (InMemory(p) && base::Readable(p, 64) == 64 &&
                PrintableRun(reinterpret_cast<const char*>(p), 64, len))
                str = reinterpret_cast<const char*>(p);
        }
        if (!str) continue;
        Append(out, o, sizeof(out), " +", 2);
        AppendHex(out, o, sizeof(out), static_cast<unsigned>(off));
        Append(out, o, sizeof(out), ":", 1);
        Append(out, o, sizeof(out), str, len > 40 ? 40 : len);
        ++found;
        if (str == inl) off += (len & ~7u);  // skip the rest of an inline string
    }
    out[o] = '\0';
    base::Log("Cutscene: %s state %u flags %x:%08x%s", tag, state, static_cast<unsigned>(flags >> 32),
              static_cast<unsigned>(flags), out);
}

// ---- cutscenes ------------------------------------------------------------

inline uint32_t g_EventFrames = 0;             // goes up while an event is running
// The event that is running or was the last to. Two matter: Link waking up (welcome_host.hpp),
// and what follows the last hit on Ganon: tracker_host.hpp stops the clock when it begins, as the
// game's own flag IsPlayed_Demo147_0 comes only after it.
enum Scene : uint8_t { kOther, kWakesUp, kGanonFalls };
inline uint8_t g_Scene = kOther;
inline Scene LastScene() { return static_cast<Scene>(__atomic_load_n(&g_Scene, __ATOMIC_RELAXED)); }
// An event's name is in it, the text itself or a pointer to it.
inline bool IsNamed(uintptr_t ev, const char* name) {
    if (base::Readable(ev, game::in::event::name + 0x20) < game::in::event::name + 0x20) return false;
    unsigned len = 0;
    if (const char* s = reinterpret_cast<const char*>(ev + game::in::event::name); PrintableRun(s, 0x20, len)) return Eq(s, name);
    const uintptr_t p = *reinterpret_cast<const uintptr_t*>(ev + game::in::event::name);
    return InMemory(p) && base::Readable(p, 64) == 64 && PrintableRun(reinterpret_cast<const char*>(p), 64, len) &&
           Eq(reinterpret_cast<const char*>(p), name);
}
inline base::Hook<void(void* player)> HandleEventSkipHook;
inline void OnHandleEventSkip(void* player) {
    HandleEventSkipHook.original(player);
    __atomic_fetch_add(&g_EventFrames, 1u, __ATOMIC_RELAXED);
    const uintptr_t p = reinterpret_cast<uintptr_t>(player);
    if (!Plausible(p)) return;
    uint32_t& state = *reinterpret_cast<uint32_t*>(p + game::in::eventPlayer::skipState);
    const uintptr_t ev = *reinterpret_cast<const uintptr_t*>(p + game::in::eventPlayer::event);
    if (!Plausible(ev)) return;
    uint64_t& flags = *reinterpret_cast<uint64_t*>(ev + game::in::event::flags);

    static uintptr_t s_Player = 0, s_Event = 0;
    static uint32_t s_LastState = 0xFFFFFFFFu;
    static unsigned s_Skips = 0, s_Logged = 0;
    if (p != s_Player || ev != s_Event) {
        s_Player = p; s_Event = ev; s_LastState = state;
        __atomic_store_n(&g_Scene,
                         static_cast<uint8_t>(IsNamed(ev, "Demo102_0")   ? kWakesUp
                                              : IsNamed(ev, "Demo147_0") ? kGanonFalls
                                                                         : kOther),
                         __ATOMIC_RELAXED);
        if (s_Logged++ < 150) LogEventStrings(ev, "start", state, flags);
    } else if (state != s_LastState) {
        if (s_Logged++ < 150) base::Log("Cutscene: state %u -> %u", s_LastState, state);
        s_LastState = state;
    }

    if (Active(Id::Cutscenes) == Val::CutOff) return;
    if (state != 1 && state != 2 && state != 4) return;

    const uint32_t was = state;
    state = 3;
    flags |= (1ull << 37);
    s_LastState = 3;
    if (s_Skips++ < 200) base::Log("Skip: cutscene auto-skipped (state %u -> 3), #%u", was, s_Skips);
}

inline base::Hook<bool(const void* demoInfo)> IsForbidSkipHook;
inline bool StaysForbidden(bool forbid) {
    if (!forbid || Active(Id::Cutscenes) != Val::CutExperimental) return forbid;
    base::Log("Skip: cutscene marked Forbid made skippable");
    return false;
}
inline bool OnIsForbidSkip(const void* demoInfo) { return StaysForbidden(IsForbidSkipHook.original(demoInfo)); }

// ---- text -----------------------------------------------------------------

constexpr uint32_t kTyping = 1, kWaiting = 2;
constexpr unsigned kPressEvery = 10;    // frames between presses in one state
constexpr unsigned kMaxPresses = 3;     // per state; then wait for it to change
constexpr unsigned kReadFrames = 90;    // of a page that is to be read (30 a second)
constexpr unsigned kLongRead = 240;     // of one with something to know in it

inline std::atomic<unsigned> g_Read{0};          // frames the page is left alone; Link can go on himself

inline void Press() { base::pad::Press(base::pad::Mask(base::pad::Button::A), 8); }     // 8 polls, should we stop running
inline void Release() { base::pad::StopPressing(); }

inline base::Hook<void(void* anim, float dt)> LetterAnimUpdateHook;
inline void OnLetterAnimUpdate(void* anim, float dt) {
    if (Active(Id::InstantText)) {
        const uintptr_t a = reinterpret_cast<uintptr_t>(anim);
        if (*reinterpret_cast<const uint8_t*>(a + game::in::letters::typing)) *reinterpret_cast<uint8_t*>(a + game::in::letters::speed) = 2;
    }
    LetterAnimUpdateHook.original(anim, dt);
}

inline base::Hook<void(void* dialog)> MessageDialogUpdateHook;
inline void OnMessageDialogUpdate(void* dialog) {
    MessageDialogUpdateHook.original(dialog);
    static unsigned s_ReleaseIn = 0;
    if (s_ReleaseIn && --s_ReleaseIn == 0) Release();  // a press lasts 2 frames

    const uintptr_t d = reinterpret_cast<uintptr_t>(dialog);
    if (!Plausible(d)) return;

    const uint32_t state = *reinterpret_cast<const uint32_t*>(d + game::in::dialog::state);
    const uintptr_t cp = *reinterpret_cast<const uintptr_t*>(d + game::in::dialog::choices);
    const unsigned choices = Plausible(cp) ? *reinterpret_cast<const uint8_t*>(cp + game::in::dialog::choiceCount) : 0xFFu;

    static uintptr_t s_Dialog = 0;
    static uint32_t s_State = 0xFFFFFFFFu;
    static unsigned s_Frames = 0, s_Presses = 0, s_Logged = 0, s_LastPress = 0;
    if (d != s_Dialog || state != s_State) {
        if (s_Logged++ < 300)
            base::Log("Talk: state %u -> %u (choices %u, after %u frames, %u press(es))",
                      s_State, state, choices, s_Frames, s_Presses);
        if (d == s_Dialog && s_State == kWaiting) g_Read.store(0, std::memory_order_relaxed);
        s_Dialog = d; s_State = state; s_Frames = 0; s_Presses = 0;
    } else if (s_Frames < 100000) {
        ++s_Frames;
    }

    if (!Active(Id::TextAdvance) || choices != 0 || s_ReleaseIn) return;
    if (s_Presses >= kMaxPresses || state != kWaiting) return;
    if (s_Frames < g_Read.load(std::memory_order_relaxed)) return;
    if (s_Presses && s_Frames - s_LastPress < kPressEvery) return;
    ++s_Presses; s_LastPress = s_Frames;
    Press();
    s_ReleaseIn = 2;
}

}  // namespace impl

// The text about to be shown is not to be hurried past.
inline void LetRead(unsigned frames = impl::kReadFrames) { impl::g_Read.store(frames, std::memory_order_relaxed); }

inline void Init() {
    impl::HandleEventSkipHook.Set(game::EventPlayer_handleEventSkip, impl::OnHandleEventSkip);
    impl::IsForbidSkipHook.Set(game::DemoInfo_isForbidSkip, impl::OnIsForbidSkip);
    impl::LetterAnimUpdateHook.Set(game::LetterAnimControl_Update, impl::OnLetterAnimUpdate);
    impl::MessageDialogUpdateHook.Set(game::ScreenMessageDialog_onUpdate, impl::OnMessageDialogUpdate);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::Skip
