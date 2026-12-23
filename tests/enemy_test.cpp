// Enemy spawns, weapons and drops (rando/enemies.hpp) on a PC.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "wiixlaunch/botw/rando/enemies.hpp"

using namespace WiiXLaunch::BotW::Rando;
using namespace WiiXLaunch::BotW::Rando::Enemies;

static int g_Fails = 0;
#define CHECK(c) do { if (!(c)) { if (g_Fails < 20) printf("FAIL line %d: %s\n", __LINE__, #c); ++g_Fails; } } while (0)

static const Weapon* Known(const char* n) {
    for (const Pool& p : kPools) for (unsigned i = 0; i < p.count; ++i) if (Eq(p.list[i].name, n)) return &p.list[i];
    return nullptr;
}
static bool Same(const char* a, const char* b) { return a == b || (a && b && Eq(a, b)); }

int main() {
    for (unsigned i = 1; i < kSpawnCount; ++i) CHECK(i == kBaseSpawnCount || kSpawns[i - 1].hash < kSpawns[i].hash);
    // The DLC's are found, too, stay as they are without it, and never trade with the others.
    { Values on = DefaultValues(), off = on; off[Id::Dlc] = 0; unsigned changed = 0;
      for (int mode = 1; mode < 5; ++mode) { on[Id::EnemySpawns] = off[Id::EnemySpawns] = mode; for (uint64_t seed = 1; seed < 6; ++seed) for (const Spawn& s : kSpawns) {
        CHECK(FindSpawn(s.hash) == &s && IsDlc(s) == (&s >= kSpawns + kBaseSpawnCount));
        const Who a = Pick(on, seed, s), b = Pick(off, seed, s); if (IsDlc(s)) { CHECK(!b); changed += (bool)a; } else CHECK((bool)a == (bool)b && (!a || Same(a.Name(), b.Name()))); } }
      CHECK(changed > 1000); }
    CHECK(!FindSpawn(0) && !FindSpawn(0xFFFFFFFF));
    // The table's species numbers, in kSpecies' order.
    { unsigned hinox = 0;
      for (const Spawn& s : kSpawns) {
        CHECK(SpeciesOf(s) < kSpeciesCount); const Species& was = kSpecies[SpeciesOf(s)];
        CHECK(was.threat == ((s.kind >> 2) & 3)); CHECK(((s.kind & kShuffleOnly) != 0) == (was.arms == Arms::Hinox)); hinox += was.arms == Arms::Hinox;
        if ((s.kind & kGroupMask) == kAir) CHECK(was.flags & kFlies);
        if ((s.kind & kGroupMask) == kGuard) CHECK(was.flags & kCanGuard);
        if (s.kind & kArmed) CHECK(was.arms == Arms::Human); }
      CHECK(hinox == 23);
      CHECK(StartsWith(kSpecies[11].name[0], "Enemy_Lynel") && StartsWith(kSpecies[12].name[0], "Enemy_Giant") && StartsWith(kSpecies[17].name[0], "Enemy_Octarock_Forest") && StartsWith(kSpecies[26].name[0], "Enemy_Keese_Electric")); }
    // The shuffles: everyone still exists, and everyone can live where they are.
    for (int mode = Val::EnemiesShuffledTame; mode <= Val::EnemiesShuffledExtreme; ++mode) {
        unsigned moved = 0, bosses = 0, lynelAtHinox = 0, hinoxAtLynel = 0, silver = 0, hot = 0, hotMoved = 0, air = 0, airMoved = 0, crossed = 0;
        for (uint64_t seed = 0; seed < 40; ++seed) {
            static uint16_t from[kSpawnCount], twice[kSpawnCount]; static bool used[kSpawnCount];
            const bool any = mode == Val::EnemiesShuffledExtreme;
            Shuffle(any, seed, from); Shuffle(any, seed, twice); CHECK(!memcmp(from, twice, sizeof from));
            memset(used, 0, sizeof used);
            Values v = DefaultValues(); v[Id::EnemySpawns] = (int16_t)mode;
            for (unsigned i = 0; i < kSpawnCount; ++i) {
                CHECK(from[i] < kSpawnCount && !used[from[i]]); used[from[i]] = true;
                const Spawn& s = kSpawns[i]; const Spawn& f = kSpawns[from[i]]; const Species& to = kSpecies[SpeciesOf(f)];
                if (from[i] != i) { CHECK(CanBe(s, to, any)); if (s.kind & kHot) { CHECK(to.flags & kLivesHot); ++hotMoved; } if ((s.kind & kGroupMask) == kAir) ++airMoved; ++moved; }
                hot += (s.kind & kHot) != 0; air += (s.kind & kGroupMask) == kAir;
                const unsigned was = (s.kind >> 2) & 3;
                if (!any) CHECK(to.threat == was); else crossed += to.threat != was;
                if (was == kBig) { ++bosses; const bool h = s.kind & kShuffleOnly; lynelAtHinox += h && to.arms == Arms::Lynel; hinoxAtLynel += !h && to.arms == Arms::Hinox; }
                const Who who = Pick(v, seed, s);
                if (who) { CHECK(who.species == &to && who.rank == Rank(any ? f : s)); silver += who.rank == 3; }
                else CHECK(SpeciesOf(f) == SpeciesOf(s) && (!any || Rank(f) == Rank(s)));
            }
        }
        printf("shuffle %d per seed: %.0f of %u moved, hot %.0f of %.0f, air %.0f of %.0f, boss spots %.0f (Lynel for Hinox %.1f, Hinox for Lynel %.1f), other threat %.0f\n", mode, moved / 40.0, kSpawnCount,
               hotMoved / 40.0, hot / 40.0, airMoved / 40.0, air / 40.0, bosses / 40.0, lynelAtHinox / 40.0, hinoxAtLynel / 40.0, crossed / 40.0);
        CHECK(moved > 40 * kSpawnCount * 9 / 10 && (mode == Val::EnemiesShuffledTame ? lynelAtHinox == hinoxAtLynel && lynelAtHinox > 40 * 5 : crossed > 40 * 500));
    }
    // Asking for a third shuffle leaves the one made last alone.
    { Values a = DefaultValues(); a[Id::EnemySpawns] = Val::EnemiesShuffledTame; const Shuffled* one = &Prepare(a, 1); const Shuffled* two = &Prepare(a, 2);
      CHECK(one != two && FindShuffle(1, 1) == one && FindShuffle(1, 2) == two); CHECK(&Prepare(a, 3) == one && FindShuffle(1, 2) == two);
      CHECK(&Prepare(a, 2) == two && &Prepare(a, 4) == one && FindShuffle(1, 2) == two); }

    static unsigned count[5][kSpeciesCount];
    for (int mode = 0; mode < 5; ++mode) for (int weapons = 0; weapons < 2; ++weapons) for (uint64_t seed = 0; seed < 40; ++seed) {
        Values v = DefaultValues();
        v[Id::EnemySpawns] = (int16_t)mode; v[Id::EnemyWeapons] = (int16_t)weapons;
        for (const Spawn& s : kSpawns) {
            CHECK(FindSpawn(s.hash) == &s);
            const Who who = Pick(v, seed, s);
            const Species* to = who.species;
            const bool shuffled = mode == Val::EnemiesShuffledTame || mode == Val::EnemiesShuffledExtreme;
            CHECK(to == Pick(v, seed, s).species);
            if (!shuffled) CHECK((to != nullptr) == (mode != 0 && !(s.kind & kShuffleOnly)));
            CHECK(who.rank < 4 && (mode == Val::EnemiesShuffledExtreme || !to || who.rank == Rank(s)));
            const unsigned group = s.kind & kGroupMask;
            const bool hot = s.kind & kHot;
            if (to) {
                if (weapons) ++count[mode][to - kSpecies];
                if (hot) CHECK(to->flags & kLivesHot);
                if (group == kAir) CHECK(to->flags & kFlies);
                if (group == kGuard) CHECK(to->arms == Arms::Human);
                if (s.kind & kNoBig) CHECK(to->threat != kBig);
                if (mode == Val::EnemiesRandomTame && ((s.kind >> 2) & 3) < kBig) CHECK(to->threat == ((s.kind >> 2) & 3));
            }
            // What a camp's Bokoblin, a Wizzrobe and an unarmed one would have on the map.
            static const char* const kWas[3][6] = {{"FireArrow", "Weapon_Lsword_001", "Default", "Weapon_Bow_004", "Default", "Default"},
                                                   {"NormalArrow", "Weapon_Sword_060", "", "", "", ""}, {"", "", "", "", "", ""}};
            for (int w = 0; w < 3; ++w) {
                if ((w == 0) != ((s.kind & kArmed) != 0)) continue;
                bool any = false;
                for (unsigned slot = 0; slot <= 6; ++slot) {
                    const char* was = slot < 6 ? kWas[w][slot] : "";
                    const char* now = Equipment(v, seed, s.hash, slot, was);
                    CHECK(Same(now, Equipment(v, seed, s.hash, slot, was)));
                    if (!to && (!weapons || !slot || slot > 5)) CHECK(!now);
                    if (!now) continue;
                    if (slot == 0) { CHECK(!to || strstr(now, "Arrow") || to->arms == Arms::None); continue; }
                    if (Eq(now, kEmpty)) continue;
                    any = true;
                    const Weapon* k = Known(now);
                    const bool rod = IsRod(now);
                    CHECK(k || rod);
                    if (k && hot && weapons && (to || !(s.kind & kShuffleOnly))) CHECK(k->hot);
                    if (rod) CHECK(to && to->arms == Arms::Rod && slot == 1);
                    if (!to || (to->arms == Arms::Human && w == 0)) CHECK(ClassOf(now) == ClassOf(was));
                    if (to && to->arms == Arms::Hinox) CHECK(slot >= 3);
                    if (to && to->arms == Arms::None) CHECK(false);
                }
                if (to && w && to->arms != Arms::None) CHECK(any);
                if (!to && w == 1) CHECK(!any);          // a Wizzrobe keeps its rod
            }
            unsigned a[kMaxDrops], b[kMaxDrops];
            const unsigned n = PickDrops(seed, s.hash, a);
            CHECK(n >= 1 && n <= kMaxDrops && PickDrops(seed, s.hash, b) == n);
            for (unsigned i = 0; i < n; ++i) { CHECK(a[i] < kDropCount && a[i] == b[i]); for (unsigned j = 0; j < i; ++j) CHECK(a[i] != a[j]); }
        }
        // An armed one that isn't in the table (a rider, say): same kind of weapon, or nothing changed.
        const char* r = Equipment(v, seed, 12345, 1, "Weapon_Spear_001");
        CHECK(weapons ? r && ClassOf(r) == kSpear : !r);
        CHECK(!Equipment(v, seed, 12345, 1, "Weapon_Sword_060") && !Equipment(v, seed, 12345, 1, "BokoblinPipe") && !Equipment(v, seed, 12345, 2, "None"));
    }
    // Seeds differ, neighbouring spawns differ, settings don't leak into each other.
    Values v = DefaultValues(), w = v;
    w[Id::EnemyWeapons] = 0; w[Id::EnemyDrops] = 0; w[Id::Chests] = 0;
    unsigned moved = 0;
    for (const Spawn& s : kSpawns) { CHECK(Pick(v, 1, s).species == Pick(w, 1, s).species); moved += Pick(v, 1, s).species != Pick(v, 2, s).species; }
    CHECK(moved > kSpawnCount / 2);
    for (const char* n : {"Enemy_Bokoblin_Junior", "Enemy_Lynel_Dark", "Enemy_Giant_Senior", "Enemy_Guardian_A", "Enemy_Golem_Little"}) CHECK(IsDropper(n));
    for (const char* n : {"Enemy_Guardian_A_Head", "Enemy_Dragon_Fire", "Enemy_SiteBoss_Bow", "Enemy_Ganon", "Enemy_Golem_Arm_L", "Enemy_Assassin_Junior", "Npc_X", ""}) CHECK(!IsDropper(n));
    // Nothing that is only a number, an ability or a key item.
    for (const Drop& d : kDrops) {
        CHECK(StartsWith(d.name, "Item_") || StartsWith(d.name, "Animal_Insect") || StartsWith(d.name, "Obj_") || StartsWith(d.name, "PutRupee"));
        for (const char* bad : {"PlayerStole2", "Obj_HeroSoul", "Obj_DungeonClearSeal", "Obj_HeartUtuwa", "Obj_StaminaUtuwa", "Obj_WarpDLC", "Obj_KorokNuts"}) CHECK(!StartsWith(d.name, bad));
    }
    printf("enemies per seed    similar    wild\n");
    for (unsigned i = 0; i < kSpeciesCount; ++i) printf("  %-28s %6.1f %6.1f\n", kSpecies[i].name[0] + 6, count[3][i] / 40.0, count[4][i] / 40.0);
    printf("enemy_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
