#pragma once
// Shuffled entrances: which shrine or Divine Beast is behind which entrance.
//
// A gate and an inside share one number: 0 - 119 shrines, 120 - 123 Divine
// Beasts in placement.hpp's order. The map is worked out from the seed whenever
// it is needed, so saves don't hold it. If the rules here ever change, the old
// ones must stay for runs with an older `logic`.
//
//   - The four shrines of the Great Plateau only trade among themselves: they
//     have to be done before Link can leave.
//   - Everything else trades with everything else; the beasts only if their own
//     setting is on. Anything may land on itself.
//   - Coupled: leaving a place always leads to the gate that leads to it.
//
// A CLEARED BEAST can't be entered again, and its own entrance goes away with it
// (the beast flies off), even if it was cleared through another gate. So the
// gate that led to it leads on to whatever was behind the beast's own entrance,
// and nothing is ever cut off. Out() follows the same path backwards.
//
// No game access here: entrance_hooks.hpp applies it, tools/rando_test checks it.
#include <cstdint>
#include "entrance_table.hpp"
#include "placement.hpp"

namespace WiiXLaunch::BotW::Rando::Entrances {

inline constexpr unsigned kGateCount = kMonkCount + kBeastCount;
static_assert(sizeof(EntranceTable::kSquare) / sizeof(EntranceTable::kSquare[0]) == kGateCount);

inline constexpr bool IsBeast(unsigned n) { return n >= kMonkCount; }
inline constexpr bool IsPlateau(unsigned n) {
    for (uint8_t p : EntranceTable::kPlateau) if (p == n) return true;
    return false;
}
inline bool Shuffled(const Values& v) { return v[Id::ShrineEntrances] != 0; }
inline bool BeastsShuffled(const Values& v) { return Shuffled(v) && v[Id::BeastEntrances] != 0; }

struct Map {
    uint8_t to[kGateCount];       // gate -> inside
    uint8_t from[kGateCount];     // inside -> gate

    // `cleared`: bit n is set once beast n is.
    unsigned In(unsigned gate, unsigned cleared) const { return Follow(to, gate, cleared); }
    unsigned Out(unsigned inside, unsigned cleared) const { return Follow(from, inside, cleared); }

private:
    static unsigned Follow(const uint8_t (&m)[kGateCount], unsigned start, unsigned cleared) {
        unsigned n = m[start];
        while (n != start && IsBeast(n) && (cleared >> (n - kMonkCount) & 1)) n = m[n];
        return n;
    }
};

inline void Shuffle(Map& m, const uint8_t* pool, unsigned n, uint64_t seed, const char* stream) {
    uint8_t to[kGateCount];
    for (unsigned i = 0; i < n; ++i) to[i] = pool[i];
    SplitMix64 rng = Stream(seed, stream);
    for (unsigned i = n; i > 1; --i) {
        const unsigned k = rng.Below(i);
        const uint8_t t = to[i - 1]; to[i - 1] = to[k]; to[k] = t;
    }
    for (unsigned i = 0; i < n; ++i) m.to[pool[i]] = to[i];
}

inline Map Build(const Values& v, uint64_t seed) {
    Map m;
    for (unsigned i = 0; i < kGateCount; ++i) m.to[i] = static_cast<uint8_t>(i);
    if (Shuffled(v)) {
        Shuffle(m, EntranceTable::kPlateau, 4, seed, "entrances/plateau");
        uint8_t pool[kGateCount];
        unsigned n = 0;
        for (unsigned i = 0; i < (BeastsShuffled(v) ? kGateCount : kMonkCount); ++i) if (!IsPlateau(i)) pool[n++] = static_cast<uint8_t>(i);
        Shuffle(m, pool, n, seed, "entrances/world");
    }
    for (unsigned i = 0; i < kGateCount; ++i) m.from[m.to[i]] = static_cast<uint8_t>(i);
    return m;
}

// ---- the game's names -----------------------------------------------------

inline Str<24> Numbered(const char* before, unsigned shrine, const char* after = "") {   // Dungeon007
    Str<24> s;
    return s.Add(before).Ch(static_cast<char>('0' + shrine / 100)).Ch(static_cast<char>('0' + shrine / 10 % 10))
            .Ch(static_cast<char>('0' + shrine % 10)).Add(after);
}
// "Dungeon012" -> 12, "RemainsWind" -> 120, anything else -> -1.
inline int FromMapName(const char* map) {
    if (!map) return -1;
    for (unsigned b = 0; b < kBeastCount; ++b) if (Eq(map, EntranceTable::kBeastMaps[b])) return static_cast<int>(kMonkCount + b);
    if (!StartsWith(map, "Dungeon")) return -1;
    unsigned n = 0, d = 7;
    for (; map[d] >= '0' && map[d] <= '9' && d < 10; ++d) n = n * 10 + static_cast<unsigned>(map[d] - '0');
    return d == 10 && !map[d] && n < kMonkCount ? static_cast<int>(n) : -1;
}
inline Str<40> InsideMap(unsigned n) {                    // where a scene change goes in
    Str<40> s;
    if (IsBeast(n)) return s.Add("MainFieldDungeon/").Add(EntranceTable::kBeastMaps[n - kMonkCount]);
    return s.Add("CDungeon/").Add(Numbered("Dungeon", n).s);
}
inline Str<40> OutsideMap(unsigned n) { Str<40> s; return s.Add("MainField/").Add(EntranceTable::kSquare[n]); }
// On a shrine's lift, or next to it as after fast travel. A beast has one spot for both.
inline Str<40> OutsideSpot(unsigned n, bool onLift) {
    Str<40> s;
    if (IsBeast(n)) return s.Add(EntranceTable::kBeastMaps[n - kMonkCount]).Add("_Escape");
    return s.Add(onLift ? Numbered("CDungeon", n, "_1").s : Numbered("StartPos_CDungeon", n).s);
}

}  // namespace WiiXLaunch::BotW::Rando::Entrances
