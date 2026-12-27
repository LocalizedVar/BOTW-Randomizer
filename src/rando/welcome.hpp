#pragma once
// A few words once Link has woken up in the Shrine of Resurrection: a greeting in the first new game with a build, and what he still knows if he
// starts with some of his abilities (setting ability_start). The last box has two choices, both OK, so Auto-Advance (skip.hpp) leaves it alone and
// Link has to answer.
//
// It borrows one of the game's own conversations and gives it back afterwards; welcome_host.hpp says which and how. The texts are found by label, as
// all of ours are (own_item_hooks.hpp). Which build was seen last is in kFile on the SD card.
#include <cstdint>
#include "text_util.hpp"

#ifndef BUILD_ID
#define BUILD_ID 0u
#endif

namespace Rando::Welcome {

inline constexpr const char* kFile = "sd:/BOTW Randomizer/welcome.txt";
inline constexpr const char* kLabel = "RandoHi";
// The greeting's two boxes, then what he starts with.
inline constexpr char kMessages[4][32] = {"DemoMsg/Demo007_1:RandoHi0", "DemoMsg/Demo007_1:RandoHi1", "DemoMsg/Demo007_1:RandoHi2", "DemoMsg/Demo007_1:RandoHi3"};
// A choice's label is a number of four digits; the game's own go up to 5508. The control code:
// 0x0e, group 1, type 4 (two choices), 6 bytes: both labels, and which one B picks.
inline constexpr const char16_t* kThanks = u"This Randomizer was made by\nLocalizedVar. Thank you for playing";
inline constexpr const char16_t* kDiscord = u"discord.gg/n72CvRQDnC\u000e\u0001\u0004\u0006\u25e5\u25e6\u0100";
inline constexpr const char16_t* kSimple = u"You remember how to climb and jump.\nEverything else is out there somewhere.\u000e\u0001\u0004\u0006\u25e5\u25e6\u0100";
inline constexpr const char16_t* kExtreme = u"You remember how to sprint and crouch,\nand nothing else. Find a way out!\u000e\u0001\u0004\u0006\u25e5\u25e6\u0100";
static_assert(0x25e5 == 9701 && 0x25e6 == 9702);

inline const char16_t* FindText(const char* label) {
    if (!label) return nullptr;
    if (Eq(label, "9701") || Eq(label, "9702")) return u"OK";
    if (!StartsWith(label, kLabel)) return nullptr;
    const char* n = label + Len(kLabel);
    return Eq(n, "0") ? kThanks : Eq(n, "1") ? kDiscord : Eq(n, "2") ? kSimple : Eq(n, "3") ? kExtreme : nullptr;
}
// Not to be hurried past by Auto-Advance.
inline bool ToBeRead(const char* label) { return StartsWith(label, kLabel); }

inline Str<160> FileText(uint32_t build) {
    Str<160> s;
    s.Add("build=");
    for (int i = 28; i >= 0; i -= 4) s.Ch("0123456789abcdef"[build >> i & 15]);
    return s.Add("\nThe last build that has said hello. Delete this file to be greeted again in the next new game.\n");
}
inline bool Seen(const char* file, uint32_t build) {
    const Str<160> mine = FileText(build);
    for (unsigned i = 0; i < 14; ++i) if (file[i] != mine.s[i]) return false;      // "build=" and the number
    return true;
}

}  // namespace Rando::Welcome
