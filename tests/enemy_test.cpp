// Enemy spawns, weapons and drops (rando/enemies.hpp) on a PC.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "check.hpp"
#include "rando/enemies.hpp"

using namespace Rando;
using namespace Rando::Enemies;

static constexpr unsigned kPlateauRegion = 6;
static const Weapon* Known(const char* n) {
    for (const Pool& p : kPools)
        for (unsigned i = 0; i < p.count; ++i)
            if (Eq(p.list[i].name, n)) return &p.list[i];
    return nullptr;
}
static bool Same(const char* a, const char* b) { return a == b || (a && b && Eq(a, b)); }

// What a place needs of whoever stands there, said once more in other words.
static bool Fits(bool all, const Spawn& s, const Species& to) {
    const bool hot = all ? s.kind & kIsHot : s.old & kHot;
    if (hot && !(to.flags & kLivesHot)) return false;
    if (!all) {
        const unsigned group = s.old & kGroupMask;
        return &to < kSpecies + kOldSpeciesCount && (group != kAir || to.flags & kFlies) && (group != kGuard || to.arms == Arms::Human) &&
               (!(s.old & kNoBig) || to.threat != kBig);
    }
    const bool lizalfos = strstr(to.name[0], "Lizalfos") && !strstr(to.name[0], "Bone"), keese = strstr(to.name[0], "Keese"),
               sky = strstr(to.name[0], "Guardian_C");
    const bool mine = strstr(to.name[0], "Sandworm") || strstr(to.name[0], "Octarock_Desert"),
               bones = strstr(to.name[0], "Bone") && !strstr(to.name[0], "AllDay"), sea = !strcmp(to.name[0], "Enemy_Octarock");
    if ((mine && !(s.kind & kIsSand)) || (bones && !(s.kind & kIsNight)) || (sky && (s.kind & kPlaceMask) != kInAir) ||
        (sea && (s.kind & kPlaceMask) != kInWater))
        return false;
    if (((s.kind >> kSizeShift) & 3) == kTight && to.threat == kBig) return false;
    if (((s.kind >> kSizeShift) & 3) == kNotHuge &&
        (strstr(to.name[0], "Giant") || strstr(to.name[0], "Enemy_Golem_J") || strstr(to.name[0], "Enemy_Golem_F") || strstr(to.name[0], "Enemy_Golem_I")))
        return false;
    switch (s.kind & kPlaceMask) {
        case kInAir: return keese || sky;
        case kOnFace: return keese;
        case kOnCliff: return keese || lizalfos;
        case kInWater: return keese || lizalfos || sea;
        default: return true;
    }
}
// 0: up to 1.1.1, 1: up to 1.4.0's betas, 2: now.
static Values Rules(int rules) {
    Values v = DefaultValues();
    v[Id::AllEnemies] = rules;
    return v;
}
// How many spawns the rules know that can change.
static bool Stays(bool all, const Spawn& s) { return (all && (s.kind & kStays)) || (s.kind & kIsArena); }

static void Shuffles(int rules) {
    const bool all = rules != 0;
    const unsigned known = all ? kSpawnCount : kOldSpawnCount;
    for (int mode = Val::EnemiesShuffledTame; mode <= Val::EnemiesShuffledExtreme; ++mode) {
        unsigned moved = 0, bosses = 0, crossed = 0, bossMoved = 0, narrow = 0, narrowMoved = 0;
        const bool any = mode == Val::EnemiesShuffledExtreme;
        for (uint64_t seed = 0; seed < 40; ++seed) {
            static uint16_t from[kSpawnCount], twice[kSpawnCount];
            static bool used[kSpawnCount];
            Shuffle(rules, any, seed, from);
            Shuffle(rules, any, seed, twice);
            CHECK(!memcmp(from, twice, sizeof from));
            memset(used, 0, sizeof used);
            Values v = Rules(rules);
            v[Id::EnemySpawns] = (int16_t)mode;
            for (unsigned i = 0; i < kSpawnCount; ++i) {
                CHECK(from[i] < kSpawnCount && !used[from[i]]);
                used[from[i]] = true;
                const Spawn& s = kSpawns[i];
                const Spawn& f = kSpawns[from[i]];
                const Who who = Pick(v, seed, s);
                if (i >= known || Stays(all, s)) {
                    CHECK(!who && (from[i] == i || (rules < 2 && (s.kind & kIsArena))));
                    continue;
                }
                const Species& to = kSpecies[SpeciesOf(all, f)];
                CHECK(IsDlc(s) == IsDlc(f));
                if (from[i] != i) {
                    CHECK(CanBe(all, s, to, any) && Fits(all, s, to));
                    ++moved;
                }
                const unsigned was = Threat(all, s);
                if (all ? s.kind & (kPlaceMask | kIsHot | kIsSand | kIsNight) : s.old & (kGroupMask | kHot)) {
                    ++narrow;
                    narrowMoved += from[i] != i;
                }
                if (!any) CHECK(to.threat == was);
                else crossed += to.threat != was;
                if (was == kBig) {
                    ++bosses;
                    bossMoved += from[i] != i;
                }
                if (who) CHECK(who.species == &to && who.rank == Rank(all, any ? f : s));
                else CHECK(SpeciesOf(all, f) == SpeciesOf(all, s) && (!any || Rank(all, f) == Rank(all, s)));
            }
        }
        printf("rules %d shuffle %d per seed: %.0f of %u moved, special places %.0f of %.0f, bosses %.0f of %.0f, other threat %.0f\n", rules, mode,
               moved / 40.0, known, narrowMoved / 40.0, narrow / 40.0, bossMoved / 40.0, bosses / 40.0, crossed / 40.0);
        CHECK(moved > 40 * known * 9 / 10 && narrowMoved > narrow * 8 / 10 && bossMoved > bosses / 2 && (!any || crossed > 40 * 500));
    }
}

int main() {
    for (const auto& list : kLists)
        for (unsigned i = list[0] + 1; i < list[1]; ++i) CHECK(kSpawns[i - 1].hash < kSpawns[i].hash);
    for (unsigned i = 0; i < kSpawnCount; ++i)
        for (const auto& list : kLists)
            if (i < list[0] || i >= list[1])
                for (unsigned lo = list[0], hi = list[1]; lo < hi;) {
                    const unsigned mid = (lo + hi) / 2;
                    if (kSpawns[mid].hash < kSpawns[i].hash) lo = mid + 1;
                    else {
                        CHECK(kSpawns[mid].hash != kSpawns[i].hash);
                        hi = mid;
                    }
                }
    // The DLC's are found, too, stay as they are without it, and never trade with the others. The new ones are unknown to older runs.
    for (int rules : {0, 1, 2}) {
        const bool all = rules != 0;
        Values on = Rules(rules), off = on;
        off[Id::Dlc] = 0;
        unsigned changed = 0;
        for (int mode = 1; mode < 5; ++mode) {
            on[Id::EnemySpawns] = off[Id::EnemySpawns] = mode;
            for (uint64_t seed = 1; seed < 6; ++seed)
                for (const Spawn& s : kSpawns) {
                    const unsigned i = &s - kSpawns;
                    CHECK(FindSpawn(s.hash) == &s && IsDlc(s) == ((i >= kBaseSpawnCount && i < kOldSpawnCount) || i >= kNewDlcAt));
                    CHECK(FindSpawn(on, s.hash) == (all || i < kOldSpawnCount ? &s : nullptr));
                    const Who a = Pick(on, seed, s), b = Pick(off, seed, s);
                    if (!all && i >= kOldSpawnCount) CHECK(!a);
                    if (IsDlc(s)) {
                        CHECK(!b);
                        changed += (bool)a;
                    } else CHECK((bool)a == (bool)b && (!a || Same(a.Name(), b.Name())));
                }
        }
        CHECK(changed > 1000);
    }
    CHECK(!FindSpawn(0) && !FindSpawn(0xFFFFFFFF));
    // The table's species numbers, in kSpecies' order.
    {
        unsigned hinox = 0, left = 0, last = 0, arenas = 0;
        for (unsigned i = 0; i < kOldSpawnCount; ++i) {
            const Spawn& s = kSpawns[i];
            CHECK(SpeciesOf(false, s) < kOldSpeciesCount);
            const Species& was = kSpecies[SpeciesOf(false, s)];
            CHECK(was.threat == Threat(false, s));
            CHECK(((s.old & kShuffleOnly) != 0) == (was.arms == Arms::Hinox));
            hinox += was.arms == Arms::Hinox;
            if ((s.old & kGroupMask) == kAir) CHECK(was.flags & kFlies);
            if ((s.old & kGroupMask) == kGuard) CHECK(was.flags & kCanGuard);
            if (s.old & kArmed) CHECK(was.arms == Arms::Human);
            if (!Stays(true, s)) CHECK(SpeciesOf(true, s) == SpeciesOf(false, s) && Rank(true, s) == Rank(false, s) && Threat(true, s) == Threat(false, s));
        }
        CHECK(hinox == 23);
        static bool seen[kSpeciesCount];
        for (const Spawn& s : kSpawns) {
            if (s.kind & kStays) {
                ++left;
                continue;
            }
            CHECK(SpeciesOf(true, s) < kSpeciesCount);
            const Species& was = kSpecies[SpeciesOf(true, s)];
            if (s.kind & kIsArena) {
                ++arenas;
                CHECK(was.arms == Arms::Scout && (s.kind & kIsInside));
            }
            seen[SpeciesOf(true, s)] = true;
            CHECK(was.threat == Threat(true, s));
            if (s.kind & kIsArmed) CHECK(was.arms == Arms::Human);
            CHECK(((s.kind & kPlaceMask) == kInAir || (s.kind & kPlaceMask) == kOnFace) == ((was.flags & kFlies) != 0));
            if (was.flags & kOnlySand) CHECK(s.kind & kIsSand || (s.kind & kPlaceMask) == kInWater);
            if (was.flags & kOnlyNight) CHECK(s.kind & kIsNight);
            last += (s.kind & kIsInside) != 0;
        }
        CHECK(left < 5 && last > 250 && arenas == 24);     // 20 shrines, one of the DLC's, and three in the DLC's other places
        for (unsigned i = 0; i < kSpeciesCount - 3; ++i) CHECK(seen[i]);    // of the Yiga Clan only archers wait on the map itself
        CHECK(StartsWith(kSpecies[11].name[0], "Enemy_Lynel") && StartsWith(kSpecies[12].name[0], "Enemy_Giant") &&
              StartsWith(kSpecies[17].name[0], "Enemy_Octarock_Forest") && StartsWith(kSpecies[26].name[0], "Enemy_Keese_Electric"));
        // What cutscenes look for by its name: the Guardians at the Temple of Time.
        for (uint32_t h : {3564093310u, 948025218u, 1684975308u}) CHECK(!FindSpawn(h));
    }
    // The shuffles: everyone still exists, and everyone can live where they are.
    for (int rules : {0, 1, 2}) Shuffles(rules);
    // Asking for a third shuffle leaves the one made last alone. The same seed under the older rules is another one.
    {
        Values a = Rules(2);
        a[Id::EnemySpawns] = Val::EnemiesShuffledTame;
        const int key = ShuffleKey(a);
        const Shuffled* one = Prepare(a, 1);
        const Shuffled* two = Prepare(a, 2);
        CHECK(one != two && FindShuffle(key, 1) == one && FindShuffle(key, 2) == two);
        CHECK(Prepare(a, 3) == one && FindShuffle(key, 2) == two);
        CHECK(Prepare(a, 2) == two && Prepare(a, 4) == one && FindShuffle(key, 2) == two);
        for (int older : {1, 0}) {
            a[Id::AllEnemies] = older;
            CHECK(!FindShuffle(ShuffleKey(a), 2));
        }
        a[Id::EnemySpawns] = Val::EnemiesVanilla;
        CHECK(!Prepare(a, 2));
    }

    static unsigned count[2][5][kSpeciesCount];
    unsigned plateau = 0, zora = 0, zoraOther = 0;
    for (int rules = 0; rules < 2; ++rules)
        for (int mode = 0; mode < 5; ++mode)
            for (int weapons = 0; weapons < 2; ++weapons)
                for (uint64_t seed = 0; seed < 40; ++seed) {
                    const bool all = rules != 0;
                    Values v = Rules(2 * rules);
                    v[Id::EnemySpawns] = (int16_t)mode;
                    v[Id::EnemyWeapons] = (int16_t)weapons;
                    for (const Spawn& s : kSpawns) {
                        if (!Exists(v, s)) continue;
                        const Who who = Pick(v, seed, s);
                        const Species* to = who.species;
                        const bool shuffled = mode == Val::EnemiesShuffledTame || mode == Val::EnemiesShuffledExtreme;
                        CHECK(to == Pick(v, seed, s).species && At(v, seed, s.hash).species == to);
                        if (!shuffled) CHECK((to != nullptr) == (mode != 0 && !Stays(all, s) && (all || !(s.old & kShuffleOnly))));
                        CHECK(who.rank < 4 && (mode == Val::EnemiesShuffledExtreme || !to || who.rank == Rank(all, s)));
                        const bool hot = all ? s.kind & kIsHot : s.old & kHot, armed = all ? s.kind & kIsArmed : s.old & kArmed;
                        if (to) {
                            if (weapons) ++count[rules][mode][to - kSpecies];
                            CHECK(Fits(all, s, *to));
                            if (all && weapons && mode == Val::EnemiesRandomWild && s.region == kPlateauRegion) plateau += to->threat == kBig;
                            if (mode == Val::EnemiesRandomTame && Threat(all, s) < kBig) CHECK(to->threat == Threat(all, s));
                        }
                        if (all && KeepsDrops(s.hash)) {
                            ++zora;
                            zoraOther += to != nullptr;
                        }
                        // A Guardian comes with its legs and its eyes, a Talus with its weak spot, and nobody else is asked.
                        const bool guardian = to && strstr(to->name[0], "Guardian_") && !strstr(to->name[0], "Mini"),
                                   talus = to && strstr(to->name[0], "Enemy_Golem_") && !strstr(to->name[0], "Little");
                        CHECK((MapText(v, seed, s.hash, "GuardianLegType5") != nullptr) == guardian &&
                              (MapNumber(v, seed, s.hash, "ChaseRange") != nullptr) == guardian && !MapNumber(v, seed, s.hash, "BeamRange"));
                        CHECK((MapText(v, seed, s.hash, "GolemSleepType") != nullptr) == talus &&
                              (MapText(v, seed, s.hash, "GolemWeakPointLocation") != nullptr) == talus);
                        // What a camp's Bokoblin, a Wizzrobe and an unarmed one would have on the map.
                        static const char* const kWas[3][6] = {{"FireArrow", "Weapon_Lsword_001", "Default", "Weapon_Bow_004", "Default", "Default"},
                                                               {"NormalArrow", "Weapon_Sword_060", "", "", "", ""},
                                                               {"", "", "", "", "", ""}};
                        for (int w = 0; w < 3; ++w) {
                            if ((w == 0) != armed) continue;
                            bool any = false;
                            for (unsigned slot = 0; slot <= 6; ++slot) {
                                const char* was = slot < 6 ? kWas[w][slot] : "";
                                const char* now = Equipment(v, seed, s.hash, slot, was);
                                CHECK(Same(now, Equipment(v, seed, s.hash, slot, was)));
                                if (!to && (!weapons || !slot || slot > 5)) CHECK(!now);
                                if (!now) continue;
                                if (slot == 0) {
                                    CHECK(!to || strstr(now, "Arrow") || to->arms == Arms::None);
                                    continue;
                                }
                                if (Eq(now, kEmpty)) continue;
                                any = true;
                                const Weapon* k = Known(now);
                                const bool rod = IsRod(now), own = to && !weapons && (to->arms == Arms::Scout || to->arms == Arms::Yiga);
                                CHECK(k || rod || own);
                                if (k && hot && weapons && (to || all || !(s.old & kShuffleOnly))) CHECK(k->hot);
                                if (rod) CHECK(to && to->arms == Arms::Rod && slot == 1);
                                if (!to || (to->arms == Arms::Human && w == 0)) CHECK(ClassOf(now) == ClassOf(was));
                                if (to && to->arms == Arms::Hinox) CHECK(slot >= 3);
                                if (to && to->arms == Arms::None) CHECK(false);
                                if (to && to->arms == Arms::Scout) CHECK(ClassOf(now) != kBow && slot <= who.rank + 1);
                                if (to && to->arms == Arms::Yiga)
                                    CHECK(slot == 1 && ClassOf(now) == (strstr(who.Name(), "Shooter")  ? kBow
                                                                        : strstr(who.Name(), "Middle") ? kLsword
                                                                                                       : kSword));
                            }
                            if (to && w && to->arms != Arms::None) CHECK(any);
                            if (!to && w == 1) CHECK(!any);    // a Wizzrobe keeps its rod
                        }
                        unsigned a[kMaxDrops], b[kMaxDrops];
                        const unsigned n = PickDrops(seed, s.hash, a);
                        CHECK(n >= 1 && n <= kMaxDrops && PickDrops(seed, s.hash, b) == n);
                        for (unsigned i = 0; i < n; ++i) {
                            CHECK(a[i] < kDropCount && a[i] == b[i]);
                            for (unsigned j = 0; j < i; ++j) CHECK(a[i] != a[j]);
                        }
                    }
                    // An armed one that isn't in the table (a rider, say): same kind of weapon, or nothing changed.
                    const char* r = Equipment(v, seed, 12345, 1, "Weapon_Spear_001");
                    CHECK(weapons ? r && ClassOf(r) == kSpear : !r);
                    CHECK(!Equipment(v, seed, 12345, 1, "Weapon_Sword_060") && !Equipment(v, seed, 12345, 1, "BokoblinPipe") &&
                          !Equipment(v, seed, 12345, 2, "None"));
                }
    printf("Great Plateau, random wild: %.1f big ones per seed; Zora arrows: %u spots, %u with somebody else\n", plateau / 40.0, zora, zoraOther);
    CHECK(plateau > 40 * 3 && zoraOther > zora / 2);
    for (unsigned i = 0; i < kSpeciesCount; ++i) {
        CHECK((count[0][4][i] > 0) == (i < kOldSpeciesCount) && count[1][4][i] > 40);
        CHECK(count[1][3][i] > 0);
    }
    // Seeds differ, neighbouring spawns differ, settings don't leak into each other.
    Values v = Rules(2), w = v;
    w[Id::EnemyWeapons] = 0;
    w[Id::EnemyDrops] = 0;
    w[Id::Chests] = 0;
    unsigned moved = 0;
    for (const Spawn& s : kSpawns) {
        CHECK(Pick(v, 1, s).species == Pick(w, 1, s).species);
        moved += Pick(v, 1, s).species != Pick(v, 2, s).species;
    }
    CHECK(moved > kSpawnCount / 2);
    for (const char* n : {"Enemy_Bokoblin_Junior", "Enemy_Lynel_Dark", "Enemy_Giant_Senior", "Enemy_Guardian_A", "Enemy_Golem_Little"})
        CHECK(IsDropper(n, false) && IsDropper(n, true));
    for (const char* n : {"Enemy_Assassin_Junior", "Enemy_Assassin_Azito_Middle"}) CHECK(!IsDropper(n, false) && IsDropper(n, true));
    for (const char* n : {"Enemy_Assassin_Azito_Middle", "Enemy_Assassin_Senior", "Enemy_Assassin_Middle_Quest", "Enemy_Guardian_Mini_Practice"})
        CHECK(KeepsArms(n, false) && KeepsArms(n, true));
    for (const char* n : {"Enemy_Assassin_Junior", "Enemy_Guardian_Mini_Senior"}) CHECK(KeepsArms(n, false) && !KeepsArms(n, true));
    CHECK(!KeepsArms("Enemy_Bokoblin_Junior", false));
    for (const char* n :
         {"Enemy_Guardian_A_Head", "Enemy_Dragon_Fire", "Enemy_SiteBoss_Bow", "Enemy_Ganon", "Enemy_Golem_Arm_L", "Enemy_Assassin_Senior", "Npc_X", ""})
        CHECK(!IsDropper(n, true));
    // Those the game puts around Link.
    for (int mode = 0; mode < 5; ++mode)
        for (const char* n : {"Enemy_Keese", "Enemy_Keese_Fire", "Enemy_Keese_Swarm", "Enemy_Chuchu_Middle", "Enemy_Lizalfos_Bone_Junior",
                              "Enemy_Lizalfos_Fire", "Enemy_Octarock", "Enemy_Octarock_Desert", "Enemy_Golem_Little_Ice", "Enemy_Assassin_Middle",
                              "Enemy_Assassin_Shooter_Junior", "Enemy_Bokoblin_Bone_Junior"}) {
            Values e = Rules(2), old = Rules(0);
            e[Id::EnemySpawns] = old[Id::EnemySpawns] = (int16_t)mode;
            unsigned others = 0;
            for (uint64_t roll = 0; roll < 4000; ++roll) {
                const char* now = Ambient(e, n, roll);
                CHECK(!Ambient(old, n, roll) && (now != nullptr) == (mode != Val::EnemiesVanilla));
                if (!now) continue;
                others += !Eq(now, n);
                const Species* to = SpeciesNamed(now);
                CHECK(to && to->threat != kBig && !Eq(now, "Enemy_Assassin_Junior") && !strstr(now, "Volcano"));
                if (!to) continue;
                if (strstr(n, "_Fire")) CHECK(to->flags & kLivesHot);
                if (Eq(n, "Enemy_Octarock")) CHECK(strstr(now, "Keese") || strstr(now, "Lizalfos") || Eq(now, n));
                else CHECK(!Eq(now, "Enemy_Octarock"));
                if (!strstr(n, "_Bone")) CHECK(!strstr(now, "_Bone") || strstr(now, "AllDay"));
                for (int weapons = 0; weapons < 2; ++weapons) {
                    e[Id::EnemyWeapons] = (int16_t)weapons;
                    const char* arm = AmbientArms(e, 5, now, (uint32_t)roll, 1, "");
                    CHECK(Same(arm, AmbientArms(e, 5, now, (uint32_t)roll, 1, "")) && !AmbientArms(e, 5, now, (uint32_t)roll, 2, "") &&
                          !AmbientArms(e, 5, now, (uint32_t)roll, 0, "NormalArrow"));
                    CHECK((arm != nullptr) == (to->arms == Arms::Human || to->arms == Arms::Rod || to->arms == Arms::Scout));
                    if (arm && to->arms == Arms::Rod) CHECK(IsRod(arm) && !AmbientArms(e, 5, now, (uint32_t)roll, 1, arm));
                    const char* spear = AmbientArms(e, 5, now, (uint32_t)roll, 1, "Weapon_Spear_001");
                    CHECK(weapons ? spear && ClassOf(spear) == kSpear : !spear);
                }
            }
            CHECK(mode == Val::EnemiesVanilla || others > (Eq(n, "Enemy_Octarock") ? 800u : 2000u));
        }
    for (const char* n : {"Enemy_Dragon_Fire", "Animal_Fox_A", "Enemy_Assassin_Senior", "Enemy_Ganon", ""}) CHECK(!Ambient(Rules(2), n, 1));
    // Nothing that is only a number, an ability or a key item.
    for (const Drop& d : kDrops) {
        CHECK(StartsWith(d.name, "Item_") || StartsWith(d.name, "Animal_Insect") || StartsWith(d.name, "Obj_") || StartsWith(d.name, "PutRupee"));
        for (const char* bad : {"PlayerStole2", "Obj_HeroSoul", "Obj_DungeonClearSeal", "Obj_HeartUtuwa", "Obj_StaminaUtuwa", "Obj_WarpDLC", "Obj_KorokNuts"})
            CHECK(!StartsWith(d.name, bad));
    }
    printf("enemies per seed    old similar, wild    new shuffled, similar, wild\n");
    for (unsigned i = 0; i < kSpeciesCount; ++i)
        printf("  %-28s %6.1f %6.1f %8.1f %6.1f %6.1f\n", kSpecies[i].name[0] + 6, count[0][3][i] / 40.0, count[0][4][i] / 40.0, count[1][2][i] / 40.0,
               count[1][3][i] / 40.0, count[1][4][i] / 40.0);
    printf("enemy_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
