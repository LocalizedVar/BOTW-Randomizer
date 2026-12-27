#pragma once
// A preset as a code to read out, write down or send: "1C4K-90TW-...". Export Preset shows it, Import Preset takes it.
//
//   1       which kind of code this is (kScheme)
//   ...     the settings in the order of kFields, 5 bits a letter: 0 = as usual, or 1 and the value. What is as usual at the end is left out.
//   xyz     a checksum, so that a slip of the finger is told and not played
//
// Capitals, blanks and dashes don't matter, and what looks alike is the same: O is 0, I and L are 1.
//
// kFields IS FOR GOOD: a code somebody has written down has to give the same preset in every later version. So never change a line; a new setting
// goes to the end, and its `usual` is what the game was like without it (that is what older codes mean). An older version tells that there is more
// in a code than it knows.
//
// No game access here; tests/data_test.cpp has codes that have to stay as they are.
#include <cstdint>
#include "settings.hpp"

namespace Rando::PresetCode {

inline constexpr char kScheme = '1';
inline constexpr unsigned kMost = 60;                      // letters with dashes: has to fit into the field of the on-screen keyboard
inline constexpr unsigned kCheck = 3;
using Code = Str<kMost + 4>;
enum class Read : uint8_t { Ok, Wrong, Newer };

struct Field { Id id; uint8_t bits; int16_t usual; };      // bits 0: the value is 0 or 1, and the first bit says it all
inline constexpr Field kFields[] = {
    {Id::Chests, 3, 1}, {Id::Progression, 8, 31}, {Id::World, 3, 2}, {Id::Shops, 0, 1}, {Id::ShrineEntrances, 0, 0}, {Id::BeastEntrances, 0, 0},
    {Id::Dlc, 0, 1}, {Id::EnemySpawns, 3, 4}, {Id::EnemyWeapons, 0, 1}, {Id::EnemyDrops, 0, 1}, {Id::OldMan, 3, 3}, {Id::MasterSword, 2, 0},
    {Id::LinkAbilities, 24, 0}, {Id::AbilityStart, 2, 0}, {Id::WinConditions, 6, 0}, {Id::HintCurrency, 3, 1}, {Id::HintItemRegion, 6, 1},
    {Id::HintItemExact, 6, 5}, {Id::HintShrineRegion, 6, 1}, {Id::HintShrineExact, 6, 5}, {Id::HintBeastRegion, 6, 1}, {Id::HintBeastExact, 6, 5},
    {Id::Hearts, 2, 0}, {Id::InventorySlots, 2, 0}, {Id::Permadeath, 0, 0}, {Id::RandomStats, 0, 0}, {Id::StatsDeviation, 0, 1},
    {Id::StatsCustom, 10, 10}, {Id::Cutscenes, 2, 1}, {Id::InstantText, 0, 1}, {Id::TextAdvance, 0, 1}, {Id::Timer, 0, 0}, {Id::BeastTracker, 0, 0},
    {Id::PlateauTracker, 0, 0}, {Id::GanonTracker, 0, 0}, {Id::PositionHud, 0, 0}, {Id::MarkerWarp, 0, 0},
    {Id::RunLength, 3, 1}, {Id::NeededRegions, 3, 0}, {Id::HintRegionCheck, 6, 2}, {Id::Mystery, 0, 0},
    {Id::FoodEffects, 0, 0}, {Id::ArmorEffects, 0, 0},                                                                // 1.4.0
};

namespace impl {
inline constexpr const char* kLetters = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
inline constexpr unsigned kMostLetters = 80;               // more than fits: the field is what limits it

inline int Letter(char c) {
    if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
    if (c == 'O') c = '0';
    if (c == 'I' || c == 'L') c = '1';
    for (int i = 0; i < 32; ++i) if (kLetters[i] == c) return i;
    return -1;
}
inline uint32_t Sum(const uint8_t* letters, unsigned n) {  // of the first letter, too
    uint32_t h = 2166136261u;
    for (unsigned i = 0; i < n; ++i) h = (h ^ letters[i]) * 16777619u;
    return (h ^ h >> 15) & 0x7FFF;
}
constexpr bool Complete() {                                // every setting of the menu once, and its values fit
    for (unsigned s = 0; s < kSettingCount; ++s) {
        unsigned n = 0;
        for (const Field& f : kFields) {
            if (static_cast<unsigned>(f.id) != s) continue;
            ++n;
            if (kSettings[s].max >= 1 << (f.bits ? f.bits : 1) || kSettings[s].min < 0) return false;
        }
        if (n != (kSettings[s].section == Section::Hidden ? 0u : 1u)) return false;
    }
    return true;
}
static_assert(Complete(), "a new setting has to be added at the end of kFields");
}  // namespace impl

inline Code Write(const Values& v) {
    uint8_t to[impl::kMostLetters] = {static_cast<uint8_t>(impl::Letter(kScheme))};
    unsigned at = 5, end = 5;                              // in bits
    const auto put = [&](uint32_t value, unsigned bits) {
        while (bits--) { if (value >> bits & 1) to[at / 5] |= static_cast<uint8_t>(16 >> at % 5); ++at; }
    };
    for (const Field& f : kFields) {
        const unsigned s = static_cast<unsigned>(f.id);
        // What does nothing isn't worth a letter. The DLC does something for those who have it, even if it isn't here.
        const int32_t x = f.id == Id::Dlc || IsOpen(v, s) ? v.v[s] : f.usual;
        put(x != f.usual, 1);
        if (x == f.usual) continue;
        if (f.bits) put(static_cast<uint32_t>(x), f.bits);
        end = at;
    }
    unsigned n = (end + 4) / 5;
    const uint32_t sum = impl::Sum(to, n);
    for (unsigned i = kCheck; i--;) to[n++] = static_cast<uint8_t>(sum >> 5 * i & 31);
    Code c;
    for (unsigned i = 0; i < n; ++i) { if (i && i % 4 == 0) c.Ch('-'); c.Ch(impl::kLetters[to[i]]); }
    return c;
}

// Only `Ok` changes `out`.
inline Read Decode(const char* text, Values& out) {
    uint8_t in[impl::kMostLetters];
    unsigned n = 0;
    for (; *text; ++text) {
        if (*text == ' ' || *text == '-') continue;
        const int l = impl::Letter(*text);
        if (l < 0 || n == impl::kMostLetters) return Read::Wrong;
        in[n++] = static_cast<uint8_t>(l);
    }
    if (n < 1 + kCheck) return Read::Wrong;
    n -= kCheck;
    uint32_t sum = 0;
    for (unsigned i = 0; i < kCheck; ++i) sum = sum << 5 | in[n + i];
    if (sum != impl::Sum(in, n)) return Read::Wrong;
    if (in[0] != impl::Letter(kScheme)) return Read::Newer;
    unsigned at = 5;
    const auto get = [&](unsigned bits) {                  // past the end is all 0
        uint32_t value = 0;
        for (; bits--; ++at) value = value << 1 | (at < n * 5 ? in[at / 5] >> (4 - at % 5) & 1u : 0u);
        return value;
    };
    Values v = VanillaValues();
    for (const Field& f : kFields) {
        const unsigned s = static_cast<unsigned>(f.id);
        const int32_t x = !get(1) ? f.usual : f.bits ? static_cast<int32_t>(get(f.bits)) : !f.usual;
        if (ClampValue(s, x) != x) return Read::Newer;
        v.v[s] = x;
    }
    while (at < n * 5) if (get(1)) return Read::Newer;
    Retire(v);
    out = v;
    return Read::Ok;
}

}  // namespace Rando::PresetCode
