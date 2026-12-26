#pragma once
// What the randomizer has to tell while playing: "You do not yet remember how to jump."
//
// The game says it, the way a shrine's monk or Zelda speaks to Link from afar: the text
// low on the screen, with the voice, while he can go on moving. That is ksys::ui::UI::
// openDungeonTitleOrMessage(file, label, -, -, 0) (1.5.0 0x10a7774, 1.9.0 0x13e9ff4).
// The text is looked up by file and label; talk.hpp answers for the file (SetHook) and
// own_item_hooks.hpp for the label. The screen is number 0x26 of the game's list; its
// +0x314 is 3 while no text is up (UI::isDungeonMessageClosed 0x10a5db0 / 0x13e8c88).
//
// Any thread may ask for one with Show(). Tick(), on the game's own frame, hands it over
// as soon as nothing else is being said. If the game doesn't take it, it is drawn by us,
// near the top of the screen (Draw, called by watermark.hpp).
#include <atomic>
#include <cstdint>
#include "text_util.hpp"
#include "ui_draw.hpp"
#if SWITCH_BUILD
#include "../base/game_module.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#include "chests.hpp"
#endif

namespace Rando::Notice {

struct Message { Str<64> title; Str<112> text; uint32_t frames; };
inline Message g_Messages[2];
inline std::atomic<uint32_t> g_Shown{0};                   // counts messages; the last one is in g_Messages[g_Shown & 1]

// What the game is given as the file and the start of the label.
inline constexpr char kFile[] = "EventFlowMsg/Rando";
inline constexpr const char* kLabel = "RandoSay";
inline constexpr unsigned kLongest = 160;
inline char16_t g_Say[2][kLongest] = {};                   // what it was told last, in turns: the screen keeps a pointer

inline const char16_t* FindText(const char* label) {
    if (!label || !StartsWith(label, kLabel)) return nullptr;
    const char n = label[Len(kLabel)];
    return n == '0' || n == '1' ? g_Say[n - '0'] : nullptr;
}
// The lines the game gets: at most kWide letters, as long as those of the monks. A title
// breaks at a space, a text only between its parts (kPart), which get a comma instead.
inline constexpr unsigned kWide = 43;
inline constexpr const char* kPart = "     ";
inline void Write(char16_t (&out)[kLongest], const char* title, const char* text) {
    unsigned k = 0, wide = 0;
    auto put = [&](const char* s, unsigned n) { for (; n && k + 1 < kLongest; --n, ++wide) out[k++] = static_cast<unsigned char>(*s++); };
    auto line = [&] { if (k) put("\n", 1); wide = 0; };
    for (const char* s = title; *s;) {
        unsigned n = Len(s);
        if (n > kWide) { for (n = kWide; n && s[n] != ' '; --n) {} if (!n) n = kWide; }
        line();
        put(s, n);
        for (s += n; *s == ' ';) ++s;
    }
    for (const char* s = text; *s;) {
        unsigned n = 0;
        while (s[n] && !StartsWith(s + n, kPart)) ++n;
        const bool more = s[n] != 0;
        if (s == text || wide + 1 + n + more > kWide) line(); else put(" ", 1);
        put(s, n);
        if (more) put(",", 1);
        for (s += n; *s == ' ';) ++s;
    }
    out[k] = 0;
}

inline std::atomic<bool> g_Ready{false};                   // the game takes them (own hooks installed, 1.9.0)
inline std::atomic<uint32_t> g_Drawn{0};                   // the message we have to draw ourselves

inline void Show(const char* title, const char* text, uint32_t frames) {
    const uint32_t n = g_Shown.load(std::memory_order_acquire) + 1;
    Message& m = g_Messages[n & 1];
    m.title.Clear().Add(title);
    m.text.Clear().Add(text);
    m.frames = frames;
    if (!g_Ready.load(std::memory_order_relaxed)) g_Drawn.store(n, std::memory_order_relaxed);
    g_Shown.store(n, std::memory_order_release);
}

#if SWITCH_BUILD
namespace impl {
inline uintptr_t Screen() {
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(base::At(game::at->var_ScreenMgr));
    if (!Chests::impl::Plausible(list) || *reinterpret_cast<const uint32_t*>(list + game::in->screenMgr.count) <= game::in->screenMgr.dungeonMessage) return 0;
    const uintptr_t all = *reinterpret_cast<const uintptr_t*>(list + game::in->screenMgr.screens);
    const uintptr_t screen = Chests::impl::Plausible(all) ? *reinterpret_cast<const uintptr_t*>(all + 8 * game::in->screenMgr.dungeonMessage) : 0;
    return Chests::impl::Plausible(screen) ? screen : 0;
}
inline Str<64> g_Said;
inline bool Speaking() { const uintptr_t s = Screen(); return s && *reinterpret_cast<const uint32_t*>(s + game::in->dungeonMessage.state) != 3; }
}  // namespace impl

// Once per frame while Link exists and the game isn't paused.
inline void Tick() {
    using Chests::impl::MakeString;
    static uint32_t s_Seen = 0;
    static unsigned s_Tries = 0, s_Wait = 0;
    static const char* s_Said = nullptr;                   // the title of ours that is up now
    const bool speaking = impl::Speaking();
    if (!speaking) s_Said = nullptr;
    const uint32_t n = g_Shown.load(std::memory_order_acquire);
    if (n == g_Drawn.load(std::memory_order_relaxed)) s_Seen = n;
    if (n == s_Seen || !g_Ready.load(std::memory_order_relaxed)) { s_Wait = 0; return; }
    if (speaking) {                                        // a monk, or our last one: after it, but not much later
        const bool same = s_Said && Eq(g_Messages[n & 1].title.s, s_Said) && !g_Messages[n & 1].text.n;
        if (same || ++s_Wait > g_Messages[n & 1].frames) { s_Seen = n; s_Wait = 0; }
        return;
    }
    Chests::impl::PlainSafeString file, label, none;
    Str<16> name;
    name.Add(kLabel).Ch(static_cast<char>('0' + (n & 1)));
    Write(g_Say[n & 1], g_Messages[n & 1].title.s, g_Messages[n & 1].text.s);
    const uintptr_t open = base::At(game::at->UI_openDungeonTitleOrMessage);
    if (open && MakeString(file, kFile) && MakeString(label, name.s) && MakeString(none, "")) {
        using S = const Chests::impl::PlainSafeString*;
        if (game::running->content == game::Content::k160) reinterpret_cast<void (*)(S, S, S, S, int)>(open)(&file, &label, &none, &none, 0);     // no place for `this` there
        else reinterpret_cast<void (*)(uintptr_t, S, S, S, S, int)>(open)(0, &file, &label, &none, &none, 0);
    }
    if (impl::Speaking()) {
        s_Seen = n;
        s_Tries = s_Wait = 0;
        s_Said = impl::g_Said.Clear().Add(g_Messages[n & 1].title.s).s;
        static unsigned s_Logged = 0;
        if (s_Logged++ < 40) base::Log("Notice: %s", g_Messages[n & 1].title.s);
    } else if (++s_Tries > 60) {                           // the screen may have to load first
        s_Seen = n;
        s_Tries = 0;
        g_Drawn.store(n, std::memory_order_relaxed);
        base::Log("Notice: the game doesn't show it, drawn instead: %s", g_Messages[n & 1].title.s);
    }
}
#endif

// Once per drawn frame.
inline void Draw(Ui::Canvas& c) {
    static uint32_t s_Seen = 0, s_Age = 0;
    const uint32_t n = g_Drawn.load(std::memory_order_acquire);
    if (n != s_Seen) { s_Seen = n; s_Age = 0; }
    const Message& m = g_Messages[n & 1];
    if (!n || s_Age >= m.frames) return;
    const uint32_t left = m.frames - s_Age++;
    const float a = s_Age < 8 ? s_Age / 8.0f : left < 20 ? left / 20.0f : 1.0f;
    const Ui::Font& f = c.fonts->body;
    const float wt = c.Width(f, m.title.s, 28), wx = c.Width(f, m.text.s, 23), inner = wt > wx ? wt : wx;
    const float w = inner + 96, h = m.text.n ? 92.0f : 56.0f, x = 640 - w * 0.5f, y = 92;
    c.Rect(x, y, w, h, {0, 0, 0, 0.72f * a});
    c.Rect(x, y, w, 2, {0.93f, 0.80f, 0.47f, 0.8f * a});
    c.Rect(x, y + h - 2, w, 2, {0.93f, 0.80f, 0.47f, 0.8f * a});
    c.Text(f, 640, y + 13, 28, m.title.s, {1, 1, 1, a}, Ui::Align::Center);
    if (m.text.n) c.Text(f, 640, y + 51, 23, m.text.s, {0.93f, 0.80f, 0.47f, a}, Ui::Align::Center);
}

}  // namespace Rando::Notice
