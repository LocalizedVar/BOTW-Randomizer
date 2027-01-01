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
#include "common.hpp"
#include "enemy_table.hpp"
#include "placement.hpp"

namespace Rando::Enemies {

using namespace EnemyTable;

enum class Arms : uint8_t { None, Human, Lynel, Hinox, Rod, Scout, Yiga };
enum : uint8_t { kSmall = 0, kMedium = 1, kBig = 2 };
enum : uint16_t { kLivesHot = 1, kFlies = 2, kOnlyHot = 4, kCanGuard = 8,
                  // Only asked since 1.2.0. kOnlyNight: the game sends it away by day.
                  kHangs = 16, kClimbs = 32, kSwims = 64, kOnlyWater = 128, kOnlySand = 256, kOnlyNight = 512, kOnlyAir = 1024, kHuge = 2048,
                  kGuardian = 4096, kTalus = 8192 };

// names: by rank (red, blue, black, silver). The game still raises the rank of
// a spawn as the player progresses, exactly as it does for its own enemies.
struct Species { const char* name[4]; uint8_t threat; Arms arms; uint16_t flags; uint8_t wild, similar; };
inline constexpr Species kSpecies[] = {
#define RANKS(n) {"Enemy_" n "_Junior", "Enemy_" n "_Middle", "Enemy_" n "_Senior", "Enemy_" n "_Dark"}
#define ONE(n) {"Enemy_" n, "Enemy_" n, "Enemy_" n, "Enemy_" n}
#define THREE(n) {"Enemy_" n "_Junior", "Enemy_" n "_Middle", "Enemy_" n "_Senior", "Enemy_" n "_Senior"}
#define MAGE(n) {"Enemy_Wizzrobe_" n, "Enemy_Wizzrobe_" n, "Enemy_Wizzrobe_" n "_Senior", "Enemy_Wizzrobe_" n "_Senior"}
    {RANKS("Bokoblin"), kMedium, Arms::Human, kCanGuard, 44, 30},
    {RANKS("Moriblin"), kMedium, Arms::Human, kCanGuard, 36, 25},
    {RANKS("Lizalfos"), kMedium, Arms::Human, kCanGuard | kClimbs | kSwims, 36, 25},
    {ONE("Lizalfos_Fire"), kMedium, Arms::Human, kCanGuard | kLivesHot | kClimbs | kSwims, 6, 4},
    {ONE("Lizalfos_Ice"), kMedium, Arms::Human, kCanGuard | kClimbs | kSwims, 6, 4},
    {ONE("Lizalfos_Electric"), kMedium, Arms::Human, kCanGuard | kClimbs | kSwims, 6, 4},
    {ONE("Moriblin_Senior_Volcano"), kMedium, Arms::Human, kCanGuard | kLivesHot | kOnlyHot, 10, 6},
    {ONE("Bokoblin_Bone_Junior_AllDay"), kMedium, Arms::Human, 0, 8, 2},
    {MAGE("Fire"), kMedium, Arms::Rod, kLivesHot, 4, 1},
    {MAGE("Ice"), kMedium, Arms::Rod, 0, 4, 1},
    {MAGE("Electric"), kMedium, Arms::Rod, 0, 4, 1},
    {RANKS("Lynel"), kBig, Arms::Lynel, 0, 10, 60},
    {THREE("Giant"), kBig, Arms::Hinox, kHuge, 7, 40},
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
    {ONE("Keese_AllDay"), kSmall, Arms::None, kFlies | kHangs | kClimbs | kSwims, 3, 5},
    {ONE("Keese_Fire_AllDay"), kSmall, Arms::None, kFlies | kLivesHot | kHangs | kClimbs | kSwims, 2, 4},
    {ONE("Keese_Ice_AllDay"), kSmall, Arms::None, kFlies | kHangs | kClimbs | kSwims, 2, 4},
    {ONE("Keese_Electric_AllDay"), kSmall, Arms::None, kFlies | kHangs | kClimbs | kSwims, 2, 4},
    // From here on: since 1.2.0.
    {ONE("Moriblin_Bone_Junior"), kMedium, Arms::Human, kOnlyNight, 24, 16},
    {ONE("Lizalfos_Bone_Junior"), kMedium, Arms::Human, kOnlyNight, 24, 16},
    {ONE("Giant_Bone_AllDay"), kBig, Arms::Hinox, kHuge, 3, 15},
    {THREE("Golem"), kBig, Arms::None, kHuge | kTalus, 4, 25},
    {ONE("Golem_Fire"), kBig, Arms::None, kHuge | kTalus | kLivesHot, 1, 8},
    {ONE("Golem_Ice"), kBig, Arms::None, kHuge | kTalus, 1, 8},
    {ONE("Sandworm"), kBig, Arms::None, kHuge | kOnlySand, 90, 150},
    {ONE("Octarock_Desert"), kSmall, Arms::None, kOnlySand, 40, 40},
    {ONE("Octarock"), kSmall, Arms::None, kOnlyWater | kSwims, 60, 30},
    {ONE("Guardian_A"), kBig, Arms::None, kGuardian | kLivesHot, 5, 20},
    {ONE("Guardian_A_Fixed_Moss"), kBig, Arms::None, kGuardian | kLivesHot, 5, 20},
    {ONE("Guardian_B"), kBig, Arms::None, kGuardian | kLivesHot, 3, 10},
    {ONE("Guardian_C"), kBig, Arms::None, kGuardian | kLivesHot | kFlies | kOnlyAir, 2, 20},
    {ONE("Guardian_Mini_Baby"), kSmall, Arms::None, kLivesHot, 5, 10},
    {THREE("Guardian_Mini"), kMedium, Arms::Scout, kLivesHot, 12, 10},
    {ONE("Assassin_Junior"), kMedium, Arms::Yiga, 0, 8, 6},
    {ONE("Assassin_Shooter_Junior"), kMedium, Arms::Yiga, 0, 6, 5},
    {ONE("Assassin_Middle"), kMedium, Arms::Yiga, 0, 5, 4},
#undef RANKS
#undef ONE
#undef THREE
#undef MAGE
};
inline constexpr unsigned kSpeciesCount = sizeof(kSpecies) / sizeof(kSpecies[0]), kOldSpeciesCount = 27;

// The rules of a run: `all` is Id::AllEnemies. Without it only the first two lists and the first
// kOldSpeciesCount species exist, and a spawn is what Spawn::old says. From 2 on (since 1.4.0) the
// Scouts of the Tests of Strength (kIsArena) take no part in the shuffles. They stay in every run: see Pick.

// The lists in the table: the base game's spawns, then the DLC's, and the same again for those that only change since 1.2.0.
inline constexpr unsigned kLists[][2] = {{0, kBaseSpawnCount}, {kBaseSpawnCount, kOldSpawnCount}, {kOldSpawnCount, kNewDlcAt}, {kNewDlcAt, kSpawnCount}};
inline const Spawn* FindSpawn(uint32_t hash) {
    for (const auto& list : kLists) {
        if (const int at = FindHash(kSpawns + list[0], list[1] - list[0], hash); at >= 0) return &kSpawns[list[0] + static_cast<unsigned>(at)];
    }
    return nullptr;
}
inline bool IsDlc(const Spawn& s) {
    const unsigned i = static_cast<unsigned>(&s - kSpawns);
    return i >= kNewDlcAt || (i >= kBaseSpawnCount && i < kOldSpawnCount);
}
inline bool Exists(const Values& v, const Spawn& s) { return v[Id::AllEnemies] || &s - kSpawns < static_cast<int>(kOldSpawnCount); }
// As the run's rules know it.
inline const Spawn* FindSpawn(const Values& v, uint32_t hash) {
    const Spawn* s = FindSpawn(hash);
    return s && Exists(v, *s) ? s : nullptr;
}
// One of the DLC's, in a world where those stay as they are.
inline bool LeftAlone(const Values& v, uint32_t hash) {
    if (v[Id::Dlc]) return false;
    const Spawn* s = FindSpawn(v, hash);
    return s && IsDlc(*s);
}
inline unsigned Rank(bool all, const Spawn& s) { return all ? (s.kind >> kRankShift) & 3 : (s.old >> 6) & 3; }
inline unsigned Threat(bool all, const Spawn& s) { return all ? (s.kind >> kThreatShift) & 3 : (s.old >> 2) & 3; }
inline unsigned SpeciesOf(bool all, const Spawn& s) { return all ? s.kind >> kNowSpeciesShift : (s.old >> kSpeciesShift) & kSpeciesMask; }

// One stream per question and spawn, so no answer depends on another setting.
inline SplitMix64 Roll(uint64_t seed, const char* what, uint32_t id) {
    return SplitMix64{Mix64(Mix64(seed ^ Fnv64(what)) ^ (id * 0x9E3779B97F4A7C15ull))};
}

// any: whatever its threat.
inline bool CouldBe(const Spawn& s, const Species& to, bool any) {      // up to 1.1.1
    const unsigned group = s.old & kGroupMask, threat = Threat(false, s);
    if ((s.old & kHot) ? !(to.flags & kLivesHot) : (to.flags & kOnlyHot) != 0) return false;
    if (group == kAir) return (to.flags & kFlies) != 0;
    if (group == kGuard) return (to.flags & kCanGuard) != 0;
    if ((s.old & kNoBig) && to.threat == kBig) return false;
    return any || to.threat == threat || ((s.old & (kNoBig | kHot)) && threat == kBig);
}
inline bool CanBe(bool all, const Spawn& s, const Species& to, bool any) {
    if (!all) return CouldBe(s, to, any);
    const uint32_t place = s.kind & kPlaceMask, size = (s.kind >> kSizeShift) & 3;
    const unsigned threat = Threat(true, s);
    if (s.kind & kStays) return false;
    if ((s.kind & kIsHot) ? !(to.flags & kLivesHot) : (to.flags & kOnlyHot) != 0) return false;
    if ((to.flags & kOnlyNight) && !(s.kind & kIsNight)) return false;
    if ((to.flags & kOnlySand) && !(s.kind & kIsSand)) return false;
    if ((to.flags & kOnlyWater) && place != kInWater) return false;
    if ((to.flags & kOnlyAir) && place != kInAir) return false;
    if (size == kTight ? to.threat == kBig : size == kNotHuge && (to.flags & kHuge)) return false;
    const unsigned needs = place == kInAir ? kFlies : place == kOnFace ? kHangs : place == kOnCliff ? kClimbs : place == kInWater ? kSwims : 0;
    if (needs && !(to.flags & needs)) return false;
    // Something big in a place where hardly anything big can live: whatever can.
    return any || to.threat == threat || (threat == kBig && (needs || size == kTight || (s.kind & kIsHot)));
}

// ---- shuffled -------------------------------------------------------------

// from[i]: the spawn whose enemy now stands at spawn i. Starts as it was and
// trades random pairs, as long as both can live in their new place. The DLC's trade among
// themselves: most of them only exist in Master Mode, and the others must not miss any.
inline void Shuffle(int rules, bool any, uint64_t seed, uint16_t (&from)[kSpawnCount]) {
    static_assert(kSpawnCount < 0xFFFF);
    const bool all = rules != 0;
    const uint32_t stays = !all ? 0 : rules == 1 ? kStays : kStays | kIsArena;
    auto lives = [&](unsigned at, unsigned who) {
        const Species& to = kSpecies[SpeciesOf(all, kSpawns[who])];
        return CanBe(all, kSpawns[at], to, any) && (any || to.threat == Threat(all, kSpawns[at]));
    };
    for (unsigned i = 0; i < kSpawnCount; ++i) from[i] = static_cast<uint16_t>(i);
    SplitMix64 rng{Mix64(seed ^ Fnv64(any ? "enemy/shuffle/any" : "enemy/shuffle/similar"))};
    uint16_t list[kSpawnCount];
    const unsigned count = all ? kSpawnCount : kOldSpawnCount, trades = all ? 30 : 10;       // more kinds of places now: fewer trades are possible
    for (unsigned dlc = 0; dlc < 2; ++dlc) for (unsigned threat = 0; threat < (any ? 1u : 3u); ++threat) {
        unsigned n = 0;
        for (unsigned i = 0; i < count; ++i)
            if (IsDlc(kSpawns[i]) == (dlc != 0) && (any || Threat(all, kSpawns[i]) == threat) && !(kSpawns[i].kind & stays))
                list[n++] = static_cast<uint16_t>(i);
        for (unsigned k = 0; k < trades * n; ++k) {         // nothing if n is 0
            const unsigned a = list[k % n], b = list[rng.Below(n)];
            if (!lives(a, from[b]) || !lives(b, from[a])) continue;
            const uint16_t t = from[a]; from[a] = from[b]; from[b] = t;
        }
    }
}

// The last two shuffles asked for: the current run's, and the one that is about to be.
struct Shuffled { uint64_t seed; int mode; uint16_t from[kSpawnCount]; };
inline Shuffled g_Shuffled[2];
inline unsigned g_NextShuffle = 0;
inline const Shuffled* FindShuffle(int mode, uint64_t seed) {
    for (const Shuffled& s : g_Shuffled) if (s.mode == mode && s.seed == seed) return &s;
    return nullptr;
}
inline int ShuffleKey(const Values& v) { return v[Id::EnemySpawns] + 16 * v[Id::AllEnemies]; }
// Null: these settings don't shuffle. It stays until two others have been asked for. Any thread may ask.
inline const Shuffled* Prepare(const Values& v, uint64_t seed) {
    const int mode = v[Id::EnemySpawns], key = ShuffleKey(v);
    if (mode != Val::EnemiesShuffledTame && mode != Val::EnemiesShuffledExtreme) return nullptr;
    const OneAtATime<Shuffled> lock;
    if (const Shuffled* s = FindShuffle(key, seed)) {
        g_NextShuffle = s == &g_Shuffled[0];
        return s;
    }
    Shuffled& s = g_Shuffled[g_NextShuffle];
    s.mode = 0;
    Shuffle(v[Id::AllEnemies], mode == Val::EnemiesShuffledExtreme, seed, s.from);
    s.seed = seed; s.mode = key;
    g_NextShuffle ^= 1;
    return &s;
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
    const bool all = v[Id::AllEnemies] != 0;
    if (mode == Val::EnemiesVanilla || (IsDlc(s) && !v[Id::Dlc]) || !Exists(v, s) || (all && (s.kind & kStays))) return {};
    if (s.kind & kIsArena) return {};      // also in runs from before 1.4.0: the scene that wakes it waits for a Scout forever
    if (const Shuffled* f = Prepare(v, seed)) {
        const Spawn& was = kSpawns[f->from[&s - kSpawns]];
        // Tame keeps each place as hard as it was; Extreme moves the rank along.
        const unsigned rank = Rank(all, mode == Val::EnemiesShuffledTame ? s : was);
        if (SpeciesOf(all, was) == SpeciesOf(all, s) && rank == Rank(all, s)) return {};
        return {&kSpecies[SpeciesOf(all, was)], rank};
    }
    if (!all && (s.old & kShuffleOnly)) return {};
    const bool any = mode == Val::EnemiesRandomWild;
    const unsigned kinds = all ? kSpeciesCount : kOldSpeciesCount;
    unsigned total = 0;
    for (unsigned i = 0; i < kinds; ++i) if (CanBe(all, s, kSpecies[i], any)) total += any ? kSpecies[i].wild : kSpecies[i].similar;
    if (!total) return {};
    unsigned r = Roll(seed, "enemy/spawn", s.hash).Below(total);
    for (unsigned i = 0; i < kinds; ++i) {
        const Species& to = kSpecies[i];
        if (!CanBe(all, s, to, any)) continue;
        const unsigned w = any ? to.wild : to.similar;
        if (r < w) return {&to, Rank(all, s)};
        r -= w;
    }
    return {};
}

// ---- what the map says about one of its kind -------------------------------

// Guardians and Taluses are put together from settings of their map object: a Guardian without them
// has no legs and chases nobody. Null: not ours to say.
inline Who At(const Values& v, uint64_t seed, uint32_t hash) {
    const Spawn* s = FindSpawn(v, hash);
    return s ? Pick(v, seed, *s) : Who{};
}
inline bool IsMapText(const char* key) { return StartsWith(key, "GuardianLegType") || Eq(key, "GolemSleepType") || Eq(key, "GolemWeakPointLocation"); }
inline const char* MapText(const Values& v, uint64_t seed, uint32_t hash, const char* key) {
    static constexpr const char* kSleep[] = {"SleepForward_A", "SleepForward_B"};
    static constexpr const char* kWeak[] = {"Point_A", "Point_B"};      // every kind of Talus has these
    const Who who = At(v, seed, hash);
    if (!who) return nullptr;
    if ((who.species->flags & kGuardian) && StartsWith(key, "GuardianLegType")) return "Guardian_A_Leg";
    if (!(who.species->flags & kTalus)) return nullptr;
    const uint32_t r = Roll(seed, "enemy/talus", hash).Below(4);
    return Eq(key, "GolemSleepType") ? kSleep[r & 1] : Eq(key, "GolemWeakPointLocation") ? kWeak[r >> 1] : nullptr;
}
inline const float* MapNumber(const Values& v, uint64_t seed, uint32_t hash, const char* key) {
    static constexpr float kChaseRange = 200.0f;            // every Guardian on the map has this
    if (!Eq(key, "ChaseRange")) return nullptr;
    const Who who = At(v, seed, hash);
    return who && (who.species->flags & kGuardian) ? &kChaseRange : nullptr;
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
// The one of this Wizzrobe: of fire, ice or lightning.
inline const char* RodOf(const char* wizzrobe, bool senior) {
    const char kind = wizzrobe[Len("Enemy_Wizzrobe_")];
    if (kind == 'F') return senior ? "Weapon_Sword_048" : "Weapon_Sword_060";
    if (kind == 'I') return senior ? "Weapon_Sword_049" : "Weapon_Sword_061";
    return senior ? "Weapon_Sword_050" : "Weapon_Sword_062";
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

// What they fight with who would have none of their own, by rank.
inline constexpr const char* kPlain[kClassCount][3] = {
    {"Weapon_Sword_001", "Weapon_Sword_002", "Weapon_Sword_003"}, {"Weapon_Lsword_001", "Weapon_Lsword_002", "Weapon_Lsword_003"},
    {"Weapon_Spear_001", "Weapon_Spear_002", "Weapon_Spear_003"}, {"Weapon_Bow_001", "Weapon_Bow_002", "Weapon_Bow_002"},
    {"Weapon_Shield_002", "Weapon_Shield_003", "Weapon_Shield_003"}};
// style: 0 to 99
inline int UsualClass(uint32_t style) { return style < 45 ? kSword : style < 65 ? kLsword : style < 85 ? kSpear : kBow; }
// What one of a species holds in a slot. give(class, usual, burns): the usual, or a random one; burns: also where the usual would burn.
template <class Give> inline const char* SpeciesArms(const Species& to, unsigned rank, unsigned slot, uint32_t style, Give give) {
    static constexpr const char* kLynel[kClassCount][3] = {
        {"Weapon_Sword_016", "Weapon_Sword_017", "Weapon_Sword_018"}, {"Weapon_Lsword_016", "Weapon_Lsword_017", "Weapon_Lsword_018"},
        {"Weapon_Spear_016", "Weapon_Spear_017", "Weapon_Spear_018"}, {"Weapon_Bow_009", "Weapon_Bow_026", "Weapon_Bow_032"},
        {"Weapon_Shield_016", "Weapon_Shield_017", "Weapon_Shield_018"}};
    const auto plain = [&](int cls) { return give(cls, kPlain[cls][rank], true); };
    switch (to.arms) {
        case Arms::Human: {
            const int cls = UsualClass(style);
            if (slot == 1) return plain(cls);
            return slot == 2 && style < 25 ? plain(kShield) : kEmpty;
        }
        case Arms::Lynel: {
            static constexpr const char* kArrow[5] = {"NormalArrow", "NormalArrow", "FireArrow", "IceArrow", "ElectricArrow"};
            const int cls = style < 40 ? kSword : style < 70 ? kLsword : kSpear;
            if (slot == 0) return kArrow[style % 5];
            if (slot == 1) return give(cls, kLynel[cls][rank], true);
            if (slot == 2) return cls == kSword ? give(kShield, kLynel[kShield][rank], true) : kEmpty;
            return slot == 3 ? give(kBow, kLynel[kBow][rank], true) : kEmpty;
        }
        case Arms::Hinox:                          // on its necklace
            return slot == 3 ? plain(kSword) : slot == 4 ? plain(kBow) : slot == 5 ? plain(style & 1 ? kSpear : kLsword) : kEmpty;
        case Arms::Rod: {
            if (slot != 1) return kEmpty;
            return RodOf(to.name[0], rank == 2);
        }
        case Arms::Scout: {                        // as many arms as its size
            static constexpr const char* kAncient[kClassCount][3] = {
                {"Weapon_Sword_013", "Weapon_Sword_014", "Weapon_Sword_015"}, {"Weapon_Lsword_013", "Weapon_Lsword_014", "Weapon_Lsword_015"},
                {"Weapon_Spear_013", "Weapon_Spear_014", "Weapon_Spear_015"}, {}, {"Weapon_Shield_013", "Weapon_Shield_014", "Weapon_Shield_015"}};
            static constexpr Class kHolds[3][2][3] = {
                {{kSword}, {kSpear}}, {{kSword, kShield}, {kSpear, kLsword}}, {{kSword, kShield, kSpear}, {kSword, kLsword, kSpear}}};
            if (!slot || slot > rank + 1) return kEmpty;
            const Class cls = kHolds[rank][style & 1][slot - 1];
            return give(cls, kAncient[cls][rank], false);
        }
        case Arms::Yiga: {
            if (slot != 1) return kEmpty;
            const char* n = to.name[0] + Len("Enemy_Assassin_");
            const Class cls = *n == 'S' ? kBow : *n == 'M' ? kLsword : kSword;
            return give(cls, cls == kBow ? "Weapon_Bow_040" : cls == kLsword ? "Weapon_Lsword_074" : "Weapon_Sword_053", false);
        }
        default: return kEmpty;
    }
}

// slot: 1-5 for EquipItem1-5, 0 for ArrowName (always a real arrow: that's what
// the map gives even to enemies without a bow). `was`: what the map says there
// ("" if nothing). Returns what it holds, or null to leave it alone.
inline const char* Equipment(const Values& v, uint64_t seed, uint32_t hash, unsigned slot, const char* was) {
    if (slot > 5) return nullptr;
    const bool random = v[Id::EnemyWeapons] != 0, all = v[Id::AllWeapons] != 0;
    const bool every = v[Id::AllEnemies] != 0;
    const Spawn* s = FindSpawn(v, hash);
    const Who who = s ? Pick(v, seed, *s) : Who{};
    const Species* to = who.species;
    const bool hot = s && (every ? (s->kind & kIsHot) != 0 : (s->old & kHot) && (to || !(s->old & kShuffleOnly)));
    SplitMix64 rng = Roll(seed, "enemy/weapon", hash + slot);
    auto swap = [&]() -> const char* {
        const int cls = slot && random && !IsRod(was) ? ClassOf(was) : -1;
        return cls < 0 ? nullptr : AnyWeapon(rng, cls, hot, all);
    };
    if (!to) return swap();
    if (to->arms == Arms::Human && (every ? s->kind & kIsArmed : s->old & kArmed)) {
        // Fights with what the one before it would have had, but without a
        // lookout's horn: only lookouts know how to use one.
        return slot >= 3 ? kEmpty : swap();
    }
    if (slot == 0 && to->arms != Arms::Lynel) return "NormalArrow";
    const unsigned rank = who.rank > 2 ? 2 : who.rank;
    const uint32_t style = Roll(seed, "enemy/style", hash).Below(100);
    const auto give = [&](int cls, const char* usual, bool burns) { return random || (burns && hot) ? AnyWeapon(rng, cls, hot, all) : usual; };
    return SpeciesArms(*to, rank, slot, style, give);
}
// Up to 1.1.1 no Guardian and nobody of the Yiga Clan held anything else. Those of the hideout,
// of a quest and of the first shrine still don't.
inline bool KeepsArms(const char* actor, bool all) {
    if (!StartsWith(actor, "Enemy_Guardian") && !StartsWith(actor, "Enemy_Assassin")) return false;
    if (!all) return true;
    for (const char* c = actor; *c; ++c)
        for (const char* p : {"_Azito", "_Quest", "_Practice", "_Assassin_Senior"}) if (StartsWith(c, p)) return true;
    return false;
}

// ---- those no map places --------------------------------------------------

// The game also puts enemies around Link as he goes: skeletons at night, Keese, Chuchus, Lizalfos,
// Octoroks, Pebblits, the Yiga Clan. They have no map id, and which of them come and when is chance
// anyway, so here `roll` is, too. Since 1.2.0; null: stays.
// Nothing big, since these come in groups and right next to Link. And no Yiga Footsoldier: the game
// only sends those as a traveler (act::selectYigaAssassinNameAndWeapon) and drops the request.
inline const Species* SpeciesNamed(const char* actor) {
    for (const Species& s : kSpecies) for (const char* n : s.name) if (Eq(n, actor)) return &s;
    return nullptr;
}
inline const char* Ambient(const Values& v, const char* actor, uint64_t roll) {
    static constexpr const char* kFamilies[] = {"Bokoblin_Bone_Junior", "Moriblin_Bone_Junior", "Lizalfos", "Keese", "Chuchu", "Octarock", "Golem_Little",
                                                "Assassin_Middle", "Assassin_Shooter_Junior"};
    const int mode = v[Id::EnemySpawns];
    if (!v[Id::AllEnemies] || mode == Val::EnemiesVanilla || !StartsWith(actor, "Enemy_")) return nullptr;
    bool known = false, hot = false, night = false;
    for (const char* f : kFamilies) known |= StartsWith(actor + 6, f);
    if (!known) return nullptr;
    for (const char* c = actor; *c; ++c) { hot |= StartsWith(c, "_Fire"); night |= StartsWith(c, "_Bone"); }
    const bool water = Eq(actor, "Enemy_Octarock"), sand = Eq(actor, "Enemy_Octarock_Desert");
    const bool any = mode == Val::EnemiesRandomWild || mode == Val::EnemiesShuffledExtreme;
    const bool small =
        !StartsWith(actor + 6, "Bokoblin") && !StartsWith(actor + 6, "Moriblin") && !StartsWith(actor + 6, "Lizalfos") && !StartsWith(actor + 6, "Assassin");
    auto weight = [&](const Species& to) -> unsigned {
        const uint16_t f = to.flags;
        if (to.threat == kBig || (f & (kOnlyAir | kOnlyHot)) || Eq(to.name[0], "Enemy_Assassin_Junior")) return 0;
        if ((hot && !(f & kLivesHot)) || (water && !(f & kSwims)) || (!water && (f & kOnlyWater)) || (!sand && (f & kOnlySand)) || (!night && (f & kOnlyNight)))
            return 0;
        if (!any && to.threat != (small ? kSmall : kMedium)) return 0;
        return any ? to.wild : to.similar;
    };
    unsigned total = 0;
    for (const Species& s : kSpecies) total += weight(s);
    if (!total) return nullptr;
    SplitMix64 rng{Mix64(roll)};
    unsigned r = rng.Below(total);
    const unsigned luck = rng.Below(100), rank = luck < 60 ? 0 : luck < 90 ? 1 : 2;
    for (const Species& s : kSpecies) {
        const unsigned w = weight(s);
        if (r < w) return s.name[rank];
        r -= w;
    }
    return nullptr;
}
// What one of them holds. The game arms its own from a table for the area, which doesn't know ours:
// `was` is then empty. id: this one's, the same each time it asks.
inline const char* AmbientArms(const Values& v, uint64_t seed, const char* actor, uint32_t id, unsigned slot, const char* was) {
    if (!slot || slot > 5) return nullptr;
    const bool random = v[Id::EnemyWeapons] != 0, all = v[Id::AllWeapons] != 0;
    SplitMix64 rng = Roll(seed, "enemy/ambient", id + slot);
    bool hot = false;
    for (const char* c = actor; *c; ++c) hot |= StartsWith(c, "_Fire") || StartsWith(c, "_Volcano");
    if (const int cls = ClassOf(was); cls >= 0) return random && !IsRod(was) ? AnyWeapon(rng, cls, hot, all) : nullptr;
    const Species* s = slot == 1 && v[Id::EnemySpawns] != Val::EnemiesVanilla ? SpeciesNamed(actor) : nullptr;
    if (!s) return nullptr;
    unsigned rank = 0;
    while (rank < 2 && !Eq(s->name[rank], actor)) ++rank;
    if (s->arms == Arms::Rod) return RodOf(actor, rank != 0);
    if (s->arms == Arms::Scout) return rank == 0 ? "Weapon_Sword_013" : rank == 1 ? "Weapon_Sword_014" : "Weapon_Sword_015";
    if (s->arms != Arms::Human) return nullptr;
    const uint32_t style = Roll(seed, "enemy/ambient/style", id).Below(100);
    const int cls = UsualClass(style);
    return random || hot ? AnyWeapon(rng, cls, hot, all) : kPlain[cls][rank];
}

// ---- drops ----------------------------------------------------------------

// Whole enemies that drop things. Not their loose parts, bosses or dragons.
inline bool IsDropper(const char* actor, bool all) {
    static constexpr const char* kFamilies[] = {"Bokoblin", "Moriblin", "Lizalfos", "Lynel_", "Giant_", "Wizzrobe_", "Chuchu", "Keese",
                                                "Octarock", "Golem_", "Guardian_", "Sandworm"};
    static constexpr const char* kParts[] = {"_Head", "_Arm_", "WeakPoint", "_Eye", "_Chin", "_Rib", "_Attention", "Swarm", "_Practice"};
    if (!StartsWith(actor, "Enemy_")) return false;
    bool family = false;
    for (const char* f : kFamilies) family |= StartsWith(actor + 6, f);
    if (all) family |= StartsWith(actor + 6, "Assassin_") && !StartsWith(actor + 6, "Assassin_Senior");
    for (const char* c = actor; family && *c; ++c)
        for (const char* p : kParts) if (StartsWith(c, p)) return false;
    return family;
}
// The Lizalfos with the shock arrows for the Zora. Since 1.2.0 they may be somebody else, who then
// leaves kZoraDrop.
inline constexpr const char* kZoraDrop = "Obj_ElectricArrow_A_03";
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
