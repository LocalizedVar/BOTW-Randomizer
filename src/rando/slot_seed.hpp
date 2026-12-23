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
#include <wiixlaunch.hpp>
#include "run_state.hpp"

namespace WiiXLaunch::BotW::Rando::SlotSeed {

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

#if WIIXL_SWITCH

namespace impl {

inline bool g_InSlot = false;          // the game thread is filling in a slot ...
inline int g_Slot = -1;                // ... namely this one

WIIXL_HOOK_DEFINE_TRAMPOLINE(SlotInfoHook) {
    static uintptr_t Callback(uintptr_t saves, uint32_t rank, bool c) {
        const uintptr_t r = Orig(saves, rank, c);
        if (g_InSlot) {
            const uintptr_t off = r - saves - 0x40;     // wraps for the game's "no such slot"
            g_Slot = off % 0x308 == 0 && off / 0x308 < kSlots ? static_cast<int>(off / 0x308) : -1;
        }
        return r;
    }
};

struct TextBuffer { uintptr_t vtable; char* s; int32_t cap; };   // sead::BufferedSafeString

WIIXL_HOOK_DEFINE_TRAMPOLINE(FormatDateHook) {
    static void Callback(void* time, TextBuffer* out) {
        Orig(time, out);
        if (!g_InSlot || g_Slot < 0 || !out || !out->s || !g_Seed[g_Slot].n) return;
        Str<48> t; t.Add("  Seed ").Add(g_Seed[g_Slot].s);
        int n = 0;
        while (n < out->cap && out->s[n]) ++n;
        for (unsigned i = 0; i < t.n && n + 1 < out->cap; ++i) out->s[n++] = t.s[i];
        if (n < out->cap) out->s[n] = '\0';
        static unsigned s_Logged = 0;
        if (s_Logged < 12) { ++s_Logged; WIIXL_LOG("Saves: slot %d shows '%s'", g_Slot, out->s); }
    }
};

template <typename F> void InSlot(F orig, void* screen, uint32_t row) {
    g_Slot = -1; g_InSlot = true;
    orig(screen, row);
    g_InSlot = false;
}
WIIXL_HOOK_DEFINE_TRAMPOLINE(SlotPanesHook) {
    static void Callback(void* screen, uint32_t row) { InSlot([](void* s, uint32_t r) { Orig(s, r); }, screen, row); }
};
WIIXL_HOOK_DEFINE_TRAMPOLINE(SlotButtonHook) {
    static void Callback(void* screen, uint32_t row) { InSlot([](void* s, uint32_t r) { Orig(s, r); }, screen, row); }
};

}  // namespace impl

inline void Init() {
    impl::SlotInfoHook::Install(0x00914dc8, 0);
    impl::FormatDateHook::Install(0x00a9e034, 0);
    impl::SlotPanesHook::Install(0x00a684cc, 0);
    impl::SlotButtonHook::Install(0x00a6889c, 0);
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::SlotSeed
