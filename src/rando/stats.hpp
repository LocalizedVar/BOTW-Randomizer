#pragma once
// Randomize Stats (section Challenges): attack, shield guard, armor defence and
// durability of every weapon, bow, shield and piece of armor.
//
//   Custom   up to stats_custom more or less than in the original game: 75 in 100
//            are worse, 25 better
//   Max      1 to 999: 90 in 100 are 1 to 20; the rest go from 21 up, and the higher
//            the rarer
//   Runs with logic 5 (0.13.0): every number equally likely.
//
//
// A stat the original doesn't have stays 0: a shield has no attack of its own.
// Durability is the number of hits, as the game's files count it.
//
// All levels of a piece of armor move together: one draw decides whether it is one of
// the good ones. Custom adds the same to each, Max sorts its rolls, so the Great Fairies never make armor worse. The Master Sword
// keeps its extra power near Malice on top of what it rolled.
//
// Every number comes from the seed and the item's name alone, so nothing has to
// be stored. If these rules ever change, the old ones must stay for runs with an
// older `logic` (as in enemies.hpp).
//
// No game access here: stats_hooks.hpp puts the numbers into the game.
#include <cstdint>
#include "gear_table.hpp"
#include "placement.hpp"

namespace WiiXLaunch::BotW::Rando::Stats {

using GearTable::kRowCount;
using GearTable::kRows;

enum Stat : uint8_t { Attack, Guard, Defence, Life, kStatCount };
inline constexpr const char* kStatNames[kStatCount] = {"Attack", "Guard", "Defence", "Durability"};
inline constexpr int kLowest = 1, kHighest = 999;

inline bool On(const Values& v) { return v[Id::RandomStats] != 0; }

inline int Vanilla(unsigned row, unsigned stat) {
    const GearTable::Row& r = kRows[row];
    return stat == Attack ? r.attack : stat == Guard ? r.guard : stat == Defence ? r.defence : r.life;
}

inline SplitMix64 StatStream(uint64_t seed, unsigned row, unsigned stat) {
    Str<64> s;
    s.Add("stats/").Add(kRows[row].name).Ch('/').Num(static_cast<int>(stat));
    return Stream(seed, s.s);
}

inline constexpr uint32_t kSkewedLogic = 6;     // from here on most rolls are bad ones
inline constexpr int kUsual = 20;               // Max: where the good ones begin
inline constexpr unsigned kLevels = 5;

// Up to d more or less than `base`, the first level's number: what to add to each level.
inline int CustomStep(SplitMix64& rng, int base, int d, uint32_t logic) {
    if (logic < kSkewedLogic) return static_cast<int>(rng.Below(static_cast<uint32_t>(2 * d + 1))) - d;
    // Only what fits counts, or a wide deviation would make almost everything 1.
    const bool worse = rng.Below(100) < 75;
    const int room = worse ? base - kLowest : kHighest - base, most = room < d ? room : d;
    if (most <= 0) return 0;
    const int step = 1 + static_cast<int>(rng.Below(static_cast<uint32_t>(most)));
    return worse ? -step : step;
}
inline int MaxRoll(SplitMix64& rng, bool good, uint32_t logic) {
    if (logic < kSkewedLogic) return kLowest + static_cast<int>(rng.Below(kHighest));
    if (!good) return kLowest + static_cast<int>(rng.Below(kUsual));
    const uint32_t a = rng.Below(kHighest - kUsual), b = rng.Below(kHighest - kUsual);
    return kUsual + 1 + static_cast<int>(a < b ? a : b);
}

// `logic`: the run's, not this version's.
inline int Roll(const Values& v, uint64_t seed, uint32_t logic, unsigned row, unsigned stat) {
    const int was = Vanilla(row, stat);
    if (!On(v) || was <= 0) return was;
    SplitMix64 rng = StatStream(seed, kRows[row].like, stat);
    if (v[Id::StatsDeviation] == Val::DeviationCustom) {
        const int first = Vanilla(kRows[row].like, stat);
        const int now = was + CustomStep(rng, first > 0 ? first : was, v[Id::StatsCustom], logic);
        return now < kLowest ? kLowest : now > kHighest ? kHighest : now;
    }
    const bool good = logic >= kSkewedLogic && rng.Below(100) >= 90;
    if (kRows[row].kind != GearTable::Armor) return MaxRoll(rng, good, logic);
    int roll[kLevels];
    for (unsigned i = 0; i < kLevels; ++i) {
        const int x = MaxRoll(rng, good, logic);
        unsigned k = i;
        for (; k && roll[k - 1] > x; --k) roll[k] = roll[k - 1];
        roll[k] = x;
    }
    return roll[kRows[row].level < kLevels ? kRows[row].level : kLevels - 1];
}

// ---- every number of a run ------------------------------------------------

struct Table { bool on; int16_t now[kRowCount][kStatCount]; };
inline void Fill(Table& t, const Values& v, uint64_t seed, uint32_t logic) {
    t.on = On(v);
    for (unsigned r = 0; r < kRowCount; ++r)
        for (unsigned s = 0; s < kStatCount; ++s) t.now[r][s] = static_cast<int16_t>(Roll(v, seed, logic, r, s));
}
inline int MasterSwordGlow(const Table& t) {
    const int p = t.now[GearTable::kMasterSword][Attack] + GearTable::kMasterSwordGlow;
    return p > kHighest ? kHighest : p;
}

// ---- from an actor's name to its row --------------------------------------

class Index {
public:
    Index() {
        for (uint16_t& s : m_Slot) s = 0;
        for (unsigned i = 0; i < kRowCount; ++i) {
            uint32_t h = Fnv32(kRows[i].name) % kSlots;
            while (m_Slot[h]) h = (h + 1) % kSlots;
            m_Slot[h] = static_cast<uint16_t>(i + 1);
        }
    }
    int Find(const char* name) const {          // -1: not gear
        if (!name || (!StartsWith(name, "Weapon_") && !StartsWith(name, "Armor_"))) return -1;
        for (uint32_t h = Fnv32(name) % kSlots; m_Slot[h]; h = (h + 1) % kSlots)
            if (Eq(kRows[m_Slot[h] - 1].name, name)) return m_Slot[h] - 1;
        return -1;
    }

private:
    static constexpr unsigned kSlots = 2048;
    static_assert(kRowCount < kSlots / 2);
    uint16_t m_Slot[kSlots];
};

}  // namespace WiiXLaunch::BotW::Rando::Stats
