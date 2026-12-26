#pragma once
// A few words when someone starts a new game with a build for the first time, once Link has
// woken up in the Shrine of Resurrection. The last box has two choices, both OK, so
// Auto-Advance (skip.hpp) leaves it alone and Link has to answer.
//
// It is one of the game's own conversations: Demo007_1, "Sit by the fire until...". Its flow
// is loaded from the title screen on (TitleBG.pack), nobody has to be there for it, and it asks
// a question. In memory, only while ours runs:
//   event 6 (its start) -> 28 -> 27 (the camera)    as it is
//   event 27  goes on at 18 instead of 2
//   event 18  the first text, goes on at 0 instead of 20
//   event 0   the second text, with the choices in it -> 1
//   event 1   every answer leads to 39, its end
// The texts are found by label, as all of ours are (own_item_hooks.hpp).
//
// Starting it: evt::Metadata with the names of flow and entry, given to the event manager
// (as startGetItemEvent does, 0xbe1db0). It says no while another event is on its way.
// While one runs, EventPlayer::handleEventSkip is called every frame (skip.hpp counts them).
//
// He has woken up when Demo102_0 ("Open your eyes") is over.
// Which build was seen last is in kFile on the SD card.
//
// The texts and the file are here, welcome_host.hpp does the rest.
#include <cstdint>
#include "text_util.hpp"

#ifndef BUILD_ID
#define BUILD_ID 0u
#endif

namespace Rando::Welcome {

inline constexpr const char* kFile = "sd:/BOTW Randomizer/welcome.txt";
inline constexpr const char* kLabel = "RandoHi";
inline constexpr char kMessages[2][32] = {"DemoMsg/Demo007_1:RandoHi0", "DemoMsg/Demo007_1:RandoHi1"};
// A choice's label is a number of four digits; the game's own go up to 5508. The control code:
// 0x0e, group 1, type 4 (two choices), 6 bytes: both labels, and which one B picks.
inline constexpr const char16_t* kThanks = u"This Randomizer was made by\nLocalizedVar. Thank you for playing";
inline constexpr const char16_t* kDiscord = u"discord.gg/n72CvRQDnC\u000e\u0001\u0004\u0006\u25e5\u25e6\u0100";
static_assert(0x25e5 == 9701 && 0x25e6 == 9702);

inline const char16_t* FindText(const char* label) {
    if (!label) return nullptr;
    if (Eq(label, "9701") || Eq(label, "9702")) return u"OK";
    if (!StartsWith(label, kLabel)) return nullptr;
    const char* n = label + Len(kLabel);
    return Eq(n, "0") ? kThanks : Eq(n, "1") ? kDiscord : nullptr;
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
