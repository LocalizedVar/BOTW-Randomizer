#pragma once
// The three lines of text in the opening ("Nintendo Presents" and the title).
//
// The layout is OPtext_00, with one text box per line. The game fills a layout's
// text boxes from its message file: MessageMgr::getLayoutMessageSet(name) (1.5.0
// 0xbe4854, 1.9.0 0xf692d4) finds the file, and TextSearcher::SearchText
// (0xbe72b4 / 0xf6c25c) looks up the text of one box in the set at this + 8. The
// second one's answer is replaced here, so no game file is changed and it is the
// same in every language.
//
// TextInfo (both builds): +0 const char16_t* text, +8 int length, +0xc int length
// of the buffer to make. A text box's name is at +0xb8.
#include <cstdint>
#include <wiixlaunch.hpp>
#include "chests.hpp"

namespace WiiXLaunch::BotW::Rando::IntroText {

struct Line { const char* pane; const char16_t* text; };
inline constexpr Line kLines[] = {
    {"T_Text_00", u"LocalizedVar Presents"},
    {"T_Text_01", u"Legend of Zelda"},
    {"T_Text_02", u"Breath of the Wild Randomizer"},
};

#if WIIXL_SWITCH

namespace impl {

inline uintptr_t g_Set = 0;            // the messages of OPtext_00

WIIXL_HOOK_DEFINE_TRAMPOLINE(MessageSetHook) {
    static uintptr_t Callback(uintptr_t mgr, const Chests::impl::PlainSafeString* layout) {
        const uintptr_t set = Orig(mgr, layout);
        if (set && layout && layout->top && Eq(layout->top, "OPtext_00")) g_Set = set;
        return set;
    }
};

struct TextInfo { const char16_t* text; int32_t length, buffer; };

WIIXL_HOOK_DEFINE_TRAMPOLINE(SearchTextHook) {
    static void Callback(uintptr_t searcher, TextInfo* out, const char* label, void* layout, uintptr_t box) {
        Orig(searcher, out, label, layout, box);
        if (!g_Set || !out || !box || *reinterpret_cast<const uintptr_t*>(searcher + 8) != g_Set) return;
        const char* pane = reinterpret_cast<const char*>(box + 0xb8);
        for (const Line& l : kLines) {
            if (!Eq(pane, l.pane)) continue;
            int n = 0;
            while (l.text[n]) ++n;
            *out = {l.text, n, n + 8};
            WIIXL_LOG("Intro: %s replaced", pane);
        }
    }
};

}  // namespace impl

inline void Init() {
    impl::MessageSetHook::Install(0x00be4854, 0);
    impl::SearchTextHook::Install(0x00be72b4, 0);
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::IntroText
