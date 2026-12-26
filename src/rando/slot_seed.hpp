#pragma once
// Shows each save's seed next to its date on the save file selection screen.
//
// The seeds are read when the title screen lists the saves: the game opens
// <slot>/caption.sav for each one, and save_file.hpp reads the randomizer file
// beside it. Drawing them is left to the game: uking::ui::formatDate (1.5.0
// 0xa9e034, 1.9.0 0xe80ea0) writes the date text of a save, and while the
// save screen fills in a slot (setSaveSlotInfoPanes 0xa684cc / 0xe5d3d8,
// setSaveSlotButtonInfoPanes 0xa6889c / 0xe5d760) the seed is added to it.
// SaveSystem::getSlotInfoByRecency (0x914dc8 / 0xd4ecc0) says which slot that
// is: it returns this + 0x40 + slot * 0x308.
#include <cstdint>
#include "run_state.hpp"
#include "text_util.hpp"
#if SWITCH_BUILD
#include "../base/game_module.hpp"
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#endif

namespace Rando::SlotSeed {

inline constexpr unsigned kSlots = 8;
inline Str<36> g_Seed[kSlots];         // "" = no randomizer data

inline void Set(unsigned slot, const char* seed, bool over = false) {
    if (slot >= kSlots) return;
    g_Seed[slot].Clear().Add(seed);
    if (over && *seed) g_Seed[slot].Add(" - Game Over");
}

// The seed in the first bytes of a randomizer file, "" if it isn't one.
inline Str<20> SeedOf(const uint8_t* file, uint32_t size) {
    Str<20> s;
    constexpr uint32_t kSeedText = 24;                  // run_state.hpp's header
    static constexpr uint8_t kMagic[4] = {'B', 'R', 'S', 'V'};
    if (size < Rando::impl::kHeaderSize1) return s;
    for (unsigned i = 0; i < 4; ++i) if (file[i] != kMagic[i]) return s;
    for (unsigned i = 0; i < 19 && file[kSeedText + i]; ++i) {
        const char c = static_cast<char>(file[kSeedText + i]);
        s.Ch(c >= 0x20 && c < 0x7f ? c : '?');
    }
    return s;
}

// Its run's id, 0 for files from before there was one.
inline uint32_t RunIdOf(const uint8_t* file, uint32_t size) {
    using namespace Rando::impl;
    if (!SeedOf(file, size).n || size < kHeaderSize3 || (file[6] | file[7] << 8) < static_cast<int>(kHeaderSize3)) return 0;
    Reader rd{file, size, kHeaderSize2, true};
    return rd.U32();
}

// The date of a save with its seed, in as many letters as the screen takes: the rest
// of a longer text isn't shown (seen on 1.0.0, 1.6.0 and 1.9.0). Left out first: the word
// "Seed", then the time of day, then the date.
inline constexpr unsigned kDateLetters = 30;
inline Str<96> Line(const char* date, unsigned n, const char* seed, unsigned most = kDateLetters) {
    Str<96> t;
    for (unsigned way = 0; way < 4; ++way) {
        unsigned keep = way < 2 ? n : 0;
        if (way == 2) while (keep < n && date[keep] != ' ') ++keep;
        t.Clear();
        for (unsigned i = 0; i < keep; ++i) t.Ch(date[i]);
        if (keep) t.Add("  ");
        if (!way) t.Add("Seed ");
        t.Add(seed);
        if (t.n <= most) break;
    }
    return t;
}

#if SWITCH_BUILD

namespace impl {

inline bool g_InSlot = false;          // the game thread is filling in a slot ...
inline int g_Slot = -1;                // ... namely this one

inline base::Hook<uintptr_t(uintptr_t saves, uint32_t rank, bool c)> SlotInfoHook;
inline uintptr_t OnSlotInfo(uintptr_t saves, uint32_t rank, bool c) {
    const uintptr_t r = SlotInfoHook.original(saves, rank, c);
    if (g_InSlot) {
        const uintptr_t off = r - saves - game::in->saves.slots;     // wraps for the game's "no such slot"
        const uint32_t size = game::in->saves.slotSize;
        g_Slot = off % size == 0 && off / size < kSlots ? static_cast<int>(off / size) : -1;
    }
    return r;
}

// Version 1.6.0: the function says which slot it is, and the one for the buttons does them all.
inline base::Hook<int(uintptr_t saves, uint32_t rank)> SlotNumberHook;
inline int OnSlotNumber(uintptr_t saves, uint32_t rank) {
    const int slot = SlotNumberHook.original(saves, rank);
    if (g_InSlot) g_Slot = slot >= 0 && slot < static_cast<int>(kSlots) ? slot : -1;
    return slot;
}

struct TextBuffer { uintptr_t vtable; char* s; int32_t cap; };   // sead::BufferedSafeString

inline base::Hook<void(void* time, TextBuffer* out)> FormatDateHook;
inline void OnFormatDate(void* time, TextBuffer* out) {
    FormatDateHook.original(time, out);
    if (!g_InSlot || g_Slot < 0 || !out || !out->s || !g_Seed[g_Slot].n) return;
    int n = 0;
    while (n < out->cap && out->s[n]) ++n;
    const Str<96> t = Line(out->s, static_cast<unsigned>(n), g_Seed[g_Slot].s);
    for (n = 0; n < static_cast<int>(t.n) && n + 1 < out->cap; ++n) out->s[n] = t.s[n];
    if (n < out->cap) out->s[n] = '\0';
    static unsigned s_Logged = 0;
    if (s_Logged < 12) { ++s_Logged; base::Log("Saves: slot %d shows '%s'", g_Slot, out->s); }
}

template <typename F> void InSlot(F orig, void* screen, uint32_t row) {
    g_Slot = -1; g_InSlot = true;
    orig(screen, row);
    g_InSlot = false;
}
inline base::Hook<void(void* screen, uint32_t row)> SlotPanesHook;
inline void OnSlotPanes(void* screen, uint32_t row) { InSlot([](void* s, uint32_t r) { SlotPanesHook.original(s, r); }, screen, row); }
inline base::Hook<void(void* screen, uint32_t row)> SlotButtonHook;
inline void OnSlotButton(void* screen, uint32_t row) { InSlot([](void* s, uint32_t r) { SlotButtonHook.original(s, r); }, screen, row); }

}  // namespace impl

inline void Init() {
    if (game::running->content == game::Content::k160) impl::SlotNumberHook.Set(game::at->SaveSystem_getSlotInfoByRecency, impl::OnSlotNumber);
    else impl::SlotInfoHook.Set(game::at->SaveSystem_getSlotInfoByRecency, impl::OnSlotInfo);
    impl::FormatDateHook.Set(game::at->formatDate, impl::OnFormatDate);
    impl::SlotPanesHook.Set(game::at->ScreenSystemWindow01_setSaveSlotInfoPanes, impl::OnSlotPanes);
    impl::SlotButtonHook.Set(game::at->ScreenSystemWindow01_setSaveSlotButtonInfoPanes, impl::OnSlotButton);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::SlotSeed
