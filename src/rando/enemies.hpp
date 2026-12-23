#pragma once
// Seed + settings -> which enemy stands at a spawn, what it holds and what it
// drops. No game access here: enemy_hooks.hpp asks these questions when the
// game creates an enemy, and the PC tests run the same code.
//
// Nothing is stored: every answer is worked out from the seed and the spawn's
// own map id (for the shuffles: once per run, see Prepare). The same spawn gives the same
// answer every time it is asked, so an enemy and its drops come back unchanged
// after a blood moon, a reload or a restart.
//
// Changing anything here changes worlds already being played. Bump
// kLogicVersion and keep the old rules for runs with an older `logic`.
#include <cstdint>
#include "enemy_table.hpp"
#include "placement.hpp"

namespace Rando::Enemies {

using namespace EnemyTable;

enum class Arms : uint8_t { None, Human, Lynel, Hinox, Rod };
enum : uint8_t { kSmall = 0, kMedium = 1, kBig = 2 };
enum : uint8_t { kLivesHot = 1, kFlies = 2, kOnlyHot = 4, kCanGuard = 8 };

// names: by rank (red, blue, black, silver). The game still raises the rank of
// a spawn as the player progresses, exactly as it does for its own enemies.
struct Species { const char* name[4]; uint8_t threat; Arms arms; uint8_t flags; uint8_t wild, similar; };
inline constexpr Species kSpecies[] = {
#define RANKS(n) {"Enemy_" n "_Junior", "Enemy_" n "_Middle", "Enemy_" n "_Senior", "Enemy_" n "_Dark"}
#define ONE(n) {"Enemy_" n, "Enemy_" n, "Enemy_" n, "Enemy_" n}
#define THREE(n) {"Enemy_" n "_Junior", "Enemy_" n "_Middle", "Enemy_" n "_Senior", "Enemy_" n "_Senior"}
#define MAGE(n) {"Enemy_Wizzrobe_" n, "Enemy_Wizzrobe_" n, "Enemy_Wizzrobe_" n "_Senior", "Enemy_Wizzrobe_" n "_Senior"}
    {RANKS("Bokoblin"), kMedium, Arms::Human, kCanGuard, 44, 30},
    {RANKS("Moriblin"), kMedium, Arms::Human, kCanGuard, 36, 25},
    {RANKS("Lizalfos"), kMedium, Arms::Human, kCanGuard, 36, 25},
    {ONE("Lizalfos_Fire"), kMedium, Arms::Human, kCanGuard | kLivesHot, 6, 4},
    {ONE("Lizalfos_Ice"), kMedium, Arms::Human, kCanGuard, 6, 4},
    {ONE("Lizalfos_Electric"), kMedium, Arms::Human, kCanGuard, 6, 4},
    {ONE("Moriblin_Senior_Volcano"), kMedium, Arms::Human, kCanGuard | kLivesHot | kOnlyHot, 10, 6},
    {ONE("Bokoblin_Bone_Junior_AllDay"), kMedium, Arms::Human, 0, 8, 2},
    {MAGE("Fire"), kMedium, Arms::Rod, kLivesHot, 4, 1},
    {MAGE("Ice"), kMedium, Arms::Rod, 0, 4, 1},
    {MAGE("Electric"), kMedium, Arms::Rod, 0, 4, 1},
    {RANKS("Lynel"), kBig, Arms::Lynel, 0, 10, 60},
    {THREE("Giant"), kBig, Arms::Hinox, 0, 7, 40},
    {THREE("Chuchu"), kSmall, Arms::None, 0, 6, 12},
    {THREE("Chuchu_Fire"), kSmall, Arms::None, kLivesHot, 5, 10},
    {THREE("Chuchu_Ice"), kSmall, Arms::None, 0, 5, 10},
    {THREE("Chuchu_Electric"), kSmall, Arms::None, 0, 5, 10},
    {ONE("Octarock_Forest"), kSmall, Arms::None, 0, 5, 12},
    {ONE("Octarock_Stone"), kSmall, Arms::None, kLivesHot, 4, 10},
    {ONE("Octarock_Snow"), kSmall, Arms::None, 0, 3, 6},
    {ONE("Golem_Little"), kSmall, Arms::None, 0, 4, 10},
    {ONE("Golem_Little_Fire"), kSmall, Arms::None, kLivesHot, 3, 6},
    {ONE("Golem_Little_Ice"), kSmall, Arms::None, 0, 3, 6},
    {ONE("Keese_AllDay"), kSmall, Arms::None, kFlies, 3, 5},
    {ONE("Keese_Fire_AllDay"), kSmall, Arms::None, kFlies | kLivesHot, 2, 4},
    {ONE("Keese_Ice_AllDay"), kSmall, Arms::None, kFlies, 2, 4},
    {ONE("Keese_Electric_AllDay"), kSmall, Arms::None, kFlies, 2, 4},
#undef RANKS
#undef ONE
#undef THREE
#undef MAGE
};
inline constexpr unsigned kSpeciesCount = sizeof(kSpecies) / sizeof(kSpecies[0]);

// The two lists in the table: the base game's spawns, then the DLC's.
inline constexpr unsigned kLists[][2] = {{0, kBaseSpawnCount}, {kBaseSpawnCount, kSpawnCount}};
inline const Spawn* FindSpawn(uint32_t hash) {
    for (const auto& list : kLists) {
        unsigned lo = list[0], hi = list[1];
        while (lo < hi) {
            const unsigned mid = (lo + hi) / 2;
            if (kSpawns[mid].hash < hash) lo = mid + 1; else hi = mid;
        }
        if (lo < list[1] && kSpawns[lo].hash == hash) return &kSpawns[lo];
    }
    return nullptr;
}
inline bool IsDlc(const Spawn& s) { return &s - kSpawns >= static_cast<int>(kBaseSpawnCount); }
// One of the DLC's, in a world where those stay as they are.
inline bool LeftAlone(const Values& v, uint32_t hash) {
    if (v[Id::Dlc]) return false;
    const Spawn* s = FindSpawn(hash);
    return s && IsDlc(*s);
}
inline unsigned Rank(const Spawn& s) { return (s.kind >> 6) & 3; }

// One stream per question and spawn, so no answer depends on another setting.
inline SplitMix64 Roll(uint64_t seed, const char* what, uint32_t id) {
    return SplitMix64{Mix64(Mix64(seed ^ Fnv64(what)) ^ (id * 0x9E3779B97F4A7C15ull))};
}

// any: whatever its threat.
inline bool CanBe(const Spawn& s, const Species& to, bool any) {
    const unsigned group = s.kind & kGroupMask, threat = (s.kind >> 2) & 3;
    if ((s.kind & kHot) ? !(to.flags & kLivesHot) : (to.flags & kOnlyHot) != 0) return false;
    if (group == kAir) return (to.flags & kFlies) != 0;
    if (group == kGuard) return (to.flags & kCanGuard) != 0;
    if ((s.kind & kNoBig) && to.threat == kBig) return false;
    return any || to.threat == threat || ((s.kind & (kNoBig | kHot)) && threat == kBig);
}

// ---- shuffled -------------------------------------------------------------

inline unsigned SpeciesOf(const Spawn& s) { return (s.kind >> kSpeciesShift) & kSpeciesMask; }

// from[i]: the spawn whose enemy now stands at spawn i. Starts as it was and
// trades random pairs, as long as both can live in their new place. The DLC's trade among
// themselves: most of them only exist in Master Mode, and the others must not miss any.
inline void Shuffle(bool any, uint64_t seed, uint16_t (&from)[kSpawnCount]) {
    static_assert(kSpawnCount < 0xFFFF);
    auto lives = [&](unsigned at, unsigned who) {
        const Species& to = kSpecies[SpeciesOf(kSpawns[who])];
        return CanBe(kSpawns[at], to, any) && (any || to.threat == ((kSpawns[at].kind >> 2) & 3));
    };
    for (unsigned i = 0; i < kSpawnCount; ++i) from[i] = static_cast<uint16_t>(i);
    SplitMix64 rng{Mix64(seed ^ Fnv64(any ? "enemy/shuffle/any" : "enemy/shuffle/similar"))};
    uint16_t list[kSpawnCount];
    for (const auto& part : kLists) for (unsigned threat = 0; threat < (any ? 1u : 3u); ++threat) {
        unsigned n = 0;
        for (unsigned i = part[0]; i < part[1]; ++i)
            if (any || ((kSpawns[i].kind >> 2) & 3) == threat) list[n++] = static_cast<uint16_t>(i);
        for (unsigned k = 0; k < 10 * n; ++k) {             // nothing if n is 0
            const unsigned a = list[k % n], b = list[rng.Below(n)];
            if (!lives(a, from[b]) || !lives(b, from[a])) continue;
            const uint16_t t = from[a]; from[a] = from[b]; from[b] = t;
        }
    }
}

// The last two shuffles asked for. The game asks from several threads, but only
// for the current run's, which Prepare made before the run became current.
struct Shuffled { uint64_t seed; int mode; uint16_t from[kSpawnCount]; };
inline Shuffled g_Shuffled[2];
inline unsigned g_NextShuffle = 0;
inline const Shuffled* FindShuffle(int mode, uint64_t seed) {
    for (const Shuffled& s : g_Shuffled) if (s.mode == mode && s.seed == seed) return &s;
    return nullptr;
}
inline const Shuffled& Prepare(const Values& v, uint64_t seed) {
    const int mode = v[Id::EnemySpawns];
    if (const Shuffled* s = FindShuffle(mode, seed)) { g_NextShuffle = s == &g_Shuffled[0]; return *s; }
    Shuffled& s = g_Shuffled[g_NextShuffle];
    if (mode != Val::EnemiesShuffledTame && mode != Val::EnemiesShuffledExtreme) return s;
    s.mode = 0;
    Shuffle(mode == Val::EnemiesShuffledExtreme, seed, s.from);
    s.seed = seed; s.mode = mode;
    g_NextShuffle ^= 1;
    return s;
}

// What stands there now. No species: what always did.
struct Who {
    const Species* species = nullptr;
    unsigned rank = 0;
    explicit operator bool() const { return species != nullptr; }
    const char* Name() const { return species->name[rank]; }
};
inline Who Pick(const Values& v, uint64_t seed, const Spawn& s) {
    const int mode = v[Id::EnemySpawns];
    if (mode == Val::EnemiesVanilla || (IsDlc(s) && !v[Id::Dlc])) return {};
    if (mode == Val::EnemiesShuffledTame || mode == Val::EnemiesShuffledExtreme) {
        const Shuffled* f = FindShuffle(mode, seed);
        if (!f) f = &Prepare(v, seed);
        const Spawn& was = kSpawns[f->from[&s - kSpawns]];
        // Tame keeps each place as hard as it was; Extreme moves the rank along.
        const unsigned rank = mode == Val::EnemiesShuffledTame ? Rank(s) : Rank(was);
        if (SpeciesOf(was) == SpeciesOf(s) && rank == Rank(s)) return {};
        return {&kSpecies[SpeciesOf(was)], rank};
    }
    if (s.kind & kShuffleOnly) return {};
    const bool any = mode == Val::EnemiesRandomWild;
    unsigned total = 0;
    for (const Species& to : kSpecies) if (CanBe(s, to, any)) total += any ? to.wild : to.similar;
    if (!total) return {};
    unsigned r = Roll(seed, "enemy/spawn", s.hash).Below(total);
    for (const Species& to : kSpecies) {
        if (!CanBe(s, to, any)) continue;
        const unsigned w = any ? to.wild : to.similar;
        if (r < w) return {&to, Rank(s)};
        r -= w;
    }
    return {};
}

// ---- weapons --------------------------------------------------------------

enum Class : uint8_t { kSword, kLsword, kSpear, kBow, kShield, kClassCount };
struct Pool { const Weapon* list; unsigned count; };
inline constexpr Pool kPools[kClassCount] = {
    {kSwords, kSwordCount}, {kLswords, kLswordCount}, {kSpears, kSpearCount}, {kBows, kBowCount}, {kShields, kShieldCount}};
inline int ClassOf(const char* weapon) {
    static constexpr const char* kPrefix[kClassCount] = {"Weapon_Sword_", "Weapon_Lsword_", "Weapon_Spear_", "Weapon_Bow_", "Weapon_Shield_"};
    for (int c = 0; c < kClassCount; ++c) if (StartsWith(weapon, kPrefix[c])) return c;
    return -1;
}
// The elemental rods: Wizzrobes can't fight with anything else.
inline bool IsRod(const char* w) {
    static constexpr const char* kRods[] = {"Weapon_Sword_048", "Weapon_Sword_049", "Weapon_Sword_050",
                                            "Weapon_Sword_060", "Weapon_Sword_061", "Weapon_Sword_062"};
    for (const char* r : kRods) if (Eq(w, r)) return true;
    return false;
}
inline const char* AnyWeapon(SplitMix64& rng, int cls, bool hot, bool all) {       // all: also what only came with logic 14
    const Pool& p = kPools[cls];
    auto fits = [&](const Weapon& w) { return (!hot || w.hot) && (all || !w.added); };    // wood burns near Death Mountain
    unsigned n = 0;
    for (unsigned i = 0; i < p.count; ++i) n += fits(p.list[i]);
    unsigned k = rng.Below(n);
    for (unsigned i = 0; i < p.count; ++i) if (fits(p.list[i]) && k-- == 0) return p.list[i].name;
    return p.list[0].name;
}

inline constexpr const char* kEmpty = "Default";      // the map's own word for "nothing"

// slot: 1-5 for EquipItem1-5, 0 for ArrowName (always a real arrow: that's what
// the map gives even to enemies without a bow). `was`: what the map says there
// ("" if nothing). Returns what it holds, or null to leave it alone.
inline const char* Equipment(const Values& v, uint64_t seed, uint32_t hash, unsigned slot, const char* was) {
    static constexpr const char* kPlain[kClassCount][3] = {
        {"Weapon_Sword_001", "Weapon_Sword_002", "Weapon_Sword_003"}, {"Weapon_Lsword_001", "Weapon_Lsword_002", "Weapon_Lsword_003"},
        {"Weapon_Spear_001", "Weapon_Spear_002", "Weapon_Spear_003"}, {"Weapon_Bow_001", "Weapon_Bow_002", "Weapon_Bow_002"},
        {"Weapon_Shield_002", "Weapon_Shield_003", "Weapon_Shield_003"}};
    static constexpr const char* kLynel[kClassCount][3] = {
        {"Weapon_Sword_016", "Weapon_Sword_017", "Weapon_Sword_018"}, {"Weapon_Lsword_016", "Weapon_Lsword_017", "Weapon_Lsword_018"},
        {"Weapon_Spear_016", "Weapon_Spear_017", "Weapon_Spear_018"}, {"Weapon_Bow_009", "Weapon_Bow_026", "Weapon_Bow_032"},
        {"Weapon_Shield_016", "Weapon_Shield_017", "Weapon_Shield_018"}};
    if (slot > 5) return nullptr;
    const bool random = v[Id::EnemyWeapons] != 0, all = v[Id::AllWeapons] != 0;
    const Spawn* s = FindSpawn(hash);
    const Who who = s ? Pick(v, seed, *s) : Who{};
    const Species* to = who.species;
    const bool hot = s && (s->kind & kHot) && (to || !(s->kind & kShuffleOnly));
    SplitMix64 rng = Roll(seed, "enemy/weapon", hash + slot);
    auto swap = [&]() -> const char* {
        const int cls = slot && random && !IsRod(was) ? ClassOf(was) : -1;
        return cls < 0 ? nullptr : AnyWeapon(rng, cls, hot, all);
    };
    if (!to) return swap();
    if (to->arms == Arms::Human && (s->kind & kArmed)) {
        // Fights with what the one before it would have had, but without a
        // lookout's horn: only lookouts know how to use one.
        return slot >= 3 ? kEmpty : swap();
    }
    if (slot == 0 && to->arms != Arms::Lynel) return "NormalArrow";
    const unsigned rank = who.rank > 2 ? 2 : who.rank;
    const uint32_t style = Roll(seed, "enemy/style", hash).Below(100);
    auto give = [&](int cls) {
        if (random || hot) return AnyWeapon(rng, cls, hot, all);
        return to->arms == Arms::Lynel ? kLynel[cls][rank] : kPlain[cls][rank];
    };
    switch (to->arms) {
        case Arms::Human: {
            const int cls = style < 45 ? kSword : style < 65 ? kLsword : style < 85 ? kSpear : kBow;
            if (slot == 1) return give(cls);
            return slot == 2 && style < 25 ? give(kShield) : kEmpty;
        }
        case Arms::Lynel: {
            static constexpr const char* kArrow[5] = {"NormalArrow", "NormalArrow", "FireArrow", "IceArrow", "ElectricArrow"};
            const int cls = style < 40 ? kSword : style < 70 ? kLsword : kSpear;
            if (slot == 0) return kArrow[style % 5];
            if (slot == 1) return give(cls);
            if (slot == 2) return cls == kSword ? give(kShield) : kEmpty;
            return slot == 3 ? give(kBow) : kEmpty;
        }
        case Arms::Hinox:                          // on its necklace
            return slot == 3 ? give(kSword) : slot == 4 ? give(kBow) : slot == 5 ? give(style & 1 ? kSpear : kLsword) : kEmpty;
        case Arms::Rod: {
            if (slot != 1) return kEmpty;
            const bool big = rank == 2;
            const char* n = to->name[0] + Len("Enemy_Wizzrobe_");
            return *n == 'F' ? (big ? "Weapon_Sword_048" : "Weapon_Sword_060") : *n == 'I' ? (big ? "Weapon_Sword_049" : "Weapon_Sword_061")
                                                                               : (big ? "Weapon_Sword_050" : "Weapon_Sword_062");
        }
        default: return kEmpty;
    }
}

// ---- drops ----------------------------------------------------------------

// Whole enemies that drop things. Not their loose parts, bosses or dragons.
inline bool IsDropper(const char* actor) {
    static constexpr const char* kFamilies[] = {"Bokoblin", "Moriblin", "Lizalfos", "Lynel_", "Giant_", "Wizzrobe_", "Chuchu", "Keese",
                                                "Octarock", "Golem_", "Guardian_", "Sandworm"};
    static constexpr const char* kParts[] = {"_Head", "_Arm_", "WeakPoint", "_Eye", "_Chin", "_Rib", "_Attention", "Swarm", "_Practice"};
    if (!StartsWith(actor, "Enemy_")) return false;
    bool family = false;
    for (const char* f : kFamilies) family |= StartsWith(actor + 6, f);
    for (const char* c = actor; family && *c; ++c)
        for (const char* p : kParts) if (StartsWith(c, p)) return false;
    return family;
}
inline bool KeepsDrops(uint32_t hash) {
    for (uint32_t h : kKeepDrops) if (h == hash) return true;
    return false;
}

inline constexpr unsigned kMaxDrops = 3;
// Indices into kDrops, all different. Returns how many: 1 to 3.
inline unsigned PickDrops(uint64_t seed, uint32_t id, unsigned (&out)[kMaxDrops]) {
    SplitMix64 rng = Roll(seed, "enemy/drops", id);
    unsigned total = 0;
    for (const Drop& d : kDrops) total += d.weight;
    const unsigned r = rng.Below(100), want = r < 45 ? 1 : r < 85 ? 2 : 3;
    unsigned n = 0;
    while (n < want) {
        unsigned w = rng.Below(total), i = 0;
        while (w >= kDrops[i].weight) w -= kDrops[i++].weight;
        bool seen = false;
        for (unsigned k = 0; k < n; ++k) seen |= out[k] == i;
        if (!seen) out[n++] = i;
    }
    return n;
}

}  // namespace Rando::Enemies
