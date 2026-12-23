#pragma once
// Cutscene auto-skip and faster text (build with -DWIIXL_SKIP).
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
#include <wiixlaunch.hpp>
#include "settings.hpp"
#include "../game/controller.hpp"

namespace WiiXLaunch::BotW::Rando::Skip {

#if WIIXL_SWITCH

namespace impl {

inline bool Plausible(uintptr_t p) { return p >= 0x1000000 && p < 0x8000000000ull && (p & 7) == 0; }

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
    const uint64_t span = ::WiiXLaunch::Backend::ReadableBytes(ev, 0x600);
    for (uintptr_t off = 0; off + 8 <= span && found < 5; off += 8) {
        const char* inl = reinterpret_cast<const char*>(ev + off);
        unsigned len = 0;
        const char* str = nullptr;
        if (PrintableRun(inl, static_cast<unsigned>(span - off < 64 ? span - off : 64), len)) {
            str = inl;
        } else {
            const uintptr_t p = *reinterpret_cast<const uintptr_t*>(ev + off);
            if (p >= 0x1000000 && p < 0x8000000000ull && ::WiiXLaunch::Backend::ReadableBytes(p, 64) == 64 &&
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
    WIIXL_LOG("Cutscene: %s state %u flags %x:%08x%s", tag, state, static_cast<unsigned>(flags >> 32),
              static_cast<unsigned>(flags), out);
}

// ---- cutscenes ------------------------------------------------------------

inline uint32_t g_EventFrames = 0;             // goes up while an event is running
WIIXL_HOOK_DEFINE_TRAMPOLINE(HandleEventSkipHook) {
    static void Callback(void* player) {
        Orig(player);
        __atomic_fetch_add(&g_EventFrames, 1u, __ATOMIC_RELAXED);
        const uintptr_t p = reinterpret_cast<uintptr_t>(player);
        if (!Plausible(p)) return;
        uint32_t& state = *reinterpret_cast<uint32_t*>(p + 0x10);
        const uintptr_t ev = *reinterpret_cast<const uintptr_t*>(p + 8);
        if (!Plausible(ev)) return;
        uint64_t& flags = *reinterpret_cast<uint64_t*>(ev + 0x340);

        static uintptr_t s_Player = 0, s_Event = 0;
        static uint32_t s_LastState = 0xFFFFFFFFu;
        static unsigned s_Skips = 0, s_Logged = 0;
        if (p != s_Player || ev != s_Event) {
            s_Player = p; s_Event = ev; s_LastState = state;
            if (s_Logged++ < 150) LogEventStrings(ev, "start", state, flags);
        } else if (state != s_LastState) {
            if (s_Logged++ < 150) WIIXL_LOG("Cutscene: state %u -> %u", s_LastState, state);
            s_LastState = state;
        }

        if (Active(Id::Cutscenes) == Val::CutOff) return;
        if (state != 1 && state != 2 && state != 4) return;

        const uint32_t was = state;
        state = 3;
        flags |= (1ull << 37);
        s_LastState = 3;
        if (s_Skips++ < 200) WIIXL_LOG("Skip: cutscene auto-skipped (state %u -> 3), #%u", was, s_Skips);
    }
};

WIIXL_HOOK_DEFINE_TRAMPOLINE(IsForbidSkipHook) {
    static bool Callback(const void* demoInfo) {
        const bool forbid = Orig(demoInfo);
        if (forbid && Active(Id::Cutscenes) == Val::CutExperimental) {
            WIIXL_LOG("Skip: cutscene marked Forbid made skippable");
            return false;
        }
        return forbid;
    }
};

// ---- text -----------------------------------------------------------------

struct DialogLayout { uint32_t state, choices; };

inline const DialogLayout* Layout() {
    static constexpr DialogLayout k150{0x350, 0x300};
    static constexpr DialogLayout k190{0x368, 0x318};
    if (WiiXLaunch::Port::IsReferenceBuild()) return &k150;
    const char* n = WiiXLaunch::GameVersion::Name();
    if (n && __builtin_strcmp(n, "1.9.0") == 0) return &k190;
    return nullptr;
}

constexpr uint64_t kButtonA = 1ull << 0;
constexpr uint32_t kTyping = 1, kWaiting = 2;
constexpr unsigned kPressEvery = 10;    // frames between presses in one state
constexpr unsigned kMaxPresses = 3;     // per state; then wait for it to change
constexpr unsigned kReadFrames = 90;    // of a page that is to be read (30 a second)

inline std::atomic<bool> g_Read{false};

inline void Press() {
    ::WiiXLaunch::BotW::impl::g_InjectButtons = kButtonA;
    ::WiiXLaunch::BotW::impl::g_InjectTtl = 8;  // backstop in polls, if we stop running
}
inline void Release() {
    ::WiiXLaunch::BotW::impl::g_InjectTtl = 0;
    ::WiiXLaunch::BotW::impl::g_InjectButtons = 0;
}

WIIXL_HOOK_DEFINE_TRAMPOLINE(LetterAnimUpdateHook) {
    static void Callback(void* anim, float dt) {
        if (Active(Id::InstantText)) {
            const uintptr_t a = reinterpret_cast<uintptr_t>(anim);
            if (*reinterpret_cast<const uint8_t*>(a + 0x5e)) *reinterpret_cast<uint8_t*>(a + 0x60) = 2;
        }
        Orig(anim, dt);
    }
};

WIIXL_HOOK_DEFINE_TRAMPOLINE(MessageDialogUpdateHook) {
    static void Callback(void* dialog) {
        Orig(dialog);
        static unsigned s_ReleaseIn = 0;
        if (s_ReleaseIn && --s_ReleaseIn == 0) Release();  // a press lasts 2 frames

        const DialogLayout* L = Layout();
        const uintptr_t d = reinterpret_cast<uintptr_t>(dialog);
        if (!L || !Plausible(d)) return;

        const uint32_t state = *reinterpret_cast<const uint32_t*>(d + L->state);
        const uintptr_t cp = *reinterpret_cast<const uintptr_t*>(d + L->choices);
        const unsigned choices = Plausible(cp) ? *reinterpret_cast<const uint8_t*>(cp + 0x61) : 0xFFu;

        static uintptr_t s_Dialog = 0;
        static uint32_t s_State = 0xFFFFFFFFu;
        static unsigned s_Frames = 0, s_Presses = 0, s_Logged = 0, s_LastPress = 0;
        if (d != s_Dialog || state != s_State) {
            if (s_Logged++ < 300)
                WIIXL_LOG("Talk: state %u -> %u (choices %u, after %u frames, %u press(es))",
                          s_State, state, choices, s_Frames, s_Presses);
            if (d == s_Dialog && s_State == kWaiting) g_Read.store(false, std::memory_order_relaxed);
            s_Dialog = d; s_State = state; s_Frames = 0; s_Presses = 0;
        } else if (s_Frames < 100000) {
            ++s_Frames;
        }

        if (!Active(Id::TextAdvance) || choices != 0 || s_ReleaseIn) return;
        if (s_Presses >= kMaxPresses || state != kWaiting) return;
        if (s_Frames < kReadFrames && g_Read.load(std::memory_order_relaxed)) return;
        if (s_Presses && s_Frames - s_LastPress < kPressEvery) return;
        ++s_Presses; s_LastPress = s_Frames;
        Press();
        s_ReleaseIn = 2;
    }
};

}  // namespace impl

// The text about to be shown is not to be hurried past.
inline void LetRead() { impl::g_Read.store(true, std::memory_order_relaxed); }

inline void Init() {
    Controller::Init();
    impl::HandleEventSkipHook::Install(0x008ade40, 0);
    impl::IsForbidSkipHook::Install(0x00da5d08, 0);
    impl::LetterAnimUpdateHook::Install(0x00bd94d4, 0);
    impl::MessageDialogUpdateHook::Install(0x010b3920, 0);
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::Skip
