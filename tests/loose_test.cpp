// Loose items (rando/loose_items.hpp) on a PC.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "rando/loose_items.hpp"

using namespace Rando;

static int g_Fails = 0;
#define CHECK(c)                                                          \
    do {                                                                  \
        if (!(c)) {                                                       \
            if (g_Fails < 20) printf("FAIL line %d: %s\n", __LINE__, #c); \
            ++g_Fails;                                                    \
        }                                                                 \
    } while (0)

// Weapons 0-4, arrows 5, the rest 7.
static int KindOf(unsigned t) { return t < Loose::kGearCount ? Loose::kGear[t].kind : Loose::kStuff; }

static Values Derived() {
    Values v = DefaultValues();
    Derive(v);
    return v;
}

int main() {
    using Loose::kSpots;
    constexpr unsigned n = Loose::kSpotCount;
    for (unsigned i = 1; i < n; ++i) CHECK(kSpots[i - 1].hash < kSpots[i].hash);
    for (const auto& s : kSpots) CHECK(s.was < Loose::kGearCount && s.place < Loose::kPlaceCount && s.region < 15 && Loose::FindSpot(s.hash) == &s);
    CHECK(!Loose::FindSpot(0) && !Loose::FindSpot(0xFFFFFFFF));
    // Never touched: the Master Sword in Korok Forest, the Ceremonial Trident,
    // the Test of Wood's three. Touched: the stick at the start, the sword on the rock.
    for (uint32_t h : {2427157272u, 1617641678u, 1102799451u, 1278332844u, 1749082723u}) CHECK(!Loose::FindSpot(h));
    for (uint32_t h : {1892880072u, 1900407929u, 1114992135u}) CHECK(Loose::FindSpot(h));
    // An enemy and a loose item can't be the same object.
    for (const auto& s : kSpots) CHECK(!Enemies::FindSpawn(s.hash));
    // Things: physical, and never one of a kind.
    for (unsigned t = 0; t < Loose::kThingCount; ++t) {
        const char* a = Loose::ThingName(t);
        CHECK(StartsWith(a, "Weapon_") || StartsWith(a, "Item_") || StartsWith(a, "Obj_"));
        for (const char* bad : {"Weapon_Sword_070", "Weapon_Sword_502", "Weapon_Bow_071", "PlayerStole2", "Obj_HeroSoul", "Obj_DungeonClearSeal",
                                "Obj_HeartUtuwa", "Obj_StaminaUtuwa"})
            CHECK(!StartsWith(a, bad));
    }

    // Patches: every member finds its patch, and nothing is in both tables.
    static unsigned members[Loose::kPatchCount];
    for (unsigned i = 0; i < Loose::kMemberCount; ++i) {
        const auto& m = Loose::kMembers[i];
        CHECK((!i || Loose::kMembers[i - 1].hash < m.hash) && m.patch < Loose::kPatchCount && Loose::FindPatch(m.hash) == &Loose::kPatches[m.patch]);
        CHECK(!Loose::FindSpot(m.hash));
        ++members[m.patch];
    }
    for (unsigned i = 0; i < Loose::kPatchCount; ++i) {
        const auto& p = Loose::kPatches[i];
        CHECK(p.count == members[i] && (p.flags & Loose::kWild) && Loose::FindPatch(p.hash) == &p && p.was < Loose::kGearCount &&
              p.place < Loose::kPlaceCount && p.region < 15);
    }
    CHECK(!Loose::FindPatch(0) && !Loose::FindPatch(0xFFFFFFFF));
    for (const auto& s : kSpots) CHECK(s.count == 1 && !(s.flags & Loose::kWild) && !Loose::FindPatch(s.hash));
    static unsigned grown[Loose::kThingCount];
    unsigned wildChanged = 0;
    static unsigned wildKinds[8], wields[4];
    for (int mode = 0; mode < 4; ++mode)
        for (uint64_t seed = 0; seed < 40; ++seed) {
            Values v = VanillaValues();
            v[Id::WildItems] = (int16_t)mode;
            for (const auto& p : Loose::kPatches) {
                const int t = Loose::Pick(v, seed, p);
                CHECK(t == Loose::Pick(v, seed, p) && !Loose::Falls(v, seed, p));
                const bool hot = p.flags & Loose::kHot;
                if (mode == 0 || (mode == 1 && hot)) {
                    CHECK(t < 0);
                    continue;
                }
                CHECK(t < (int)Loose::kThingCount);
                const int now = KindOf(t);
                const Loose::Wield w = Loose::WildWeapon(v, seed, p);
                CHECK((w == Loose::Wield::No) == (now >= Loose::kArrows));
                if (now != Loose::kStuff) {
                    CHECK(mode == Val::WildAnything && p.count <= Loose::kMaxWildWeapons && Loose::kGear[t].given && (!hot || Loose::kGear[t].hot));
                    CHECK(w == Loose::Wield::No || (w == Loose::Wield::Hang) == ((p.flags & Loose::kHangs) != 0));
                }
                if (mode == Val::WildAnything) {
                    wildKinds[now] += p.count;
                    ++wields[(int)w];
                }
                if (mode == 1) CHECK(Loose::Grows(Loose::ThingName(t)));
                if (hot && now == Loose::kStuff) CHECK(StartsWith(Loose::ThingName(t), "Item_Ore_"));
                if (mode == 2) {
                    ++grown[t];
                    wildChanged += !Eq(Loose::ThingName(t), Loose::ThingName(p.was));
                }
            }
        }
    for (unsigned t = Loose::kGearCount; t < Loose::kThingCount; ++t) CHECK(grown[t]);
    printf("wild: %u things in %u patches, %.0f patches change per seed\n", Loose::kMemberCount, Loose::kPatchCount, wildChanged / 40.0);
    printf("wild, Anything, per seed: swords %.0f, two-handed %.0f, spears %.0f, bows %.0f, shields %.0f, arrows %.0f, the rest %.0f\n", wildKinds[0] / 40.0,
           wildKinds[1] / 40.0, wildKinds[2] / 40.0, wildKinds[3] / 40.0, wildKinds[4] / 40.0, wildKinds[5] / 40.0, wildKinds[7] / 40.0);
    printf("  weapon patches: %.0f in trees, %.0f on cliffs, %.0f on the ground\n", wields[1] / 40.0, wields[2] / 40.0, wields[3] / 40.0);
    for (unsigned k : wields) CHECK(k);
    // What was pinned falls when something of another kind takes its place: the
    // Old Man's axe. The same kind stays put.
    {
        const Loose::Spot* axe = Loose::FindSpot(3793099266u);
        CHECK(axe);
        unsigned fell = 0;
        for (uint64_t seed = 0; axe && seed < 200; ++seed) {
            Values v = Derived();
            const int k = KindOf(Loose::Now(v, seed, *axe));
            CHECK(Loose::Falls(v, seed, *axe) == (k != 1));
            fell += k != 1;
            v[Id::LooseItems] = Val::LooseSameKind;
            CHECK(!Loose::Falls(v, seed, *axe));
        }
        CHECK(fell > 100);
    }

    static unsigned kinds[3][8], seen[Loose::kThingCount];
    for (int mode = 0; mode < 3; ++mode)
        for (uint64_t seed = 0; seed < 100; ++seed) {
            Values v = Derived();
            v[Id::LooseItems] = (int16_t)mode;
            for (const auto& s : kSpots) {
                const int t = Loose::Pick(v, seed, s);
                CHECK(t == Loose::Pick(v, seed, s));
                CHECK(Loose::Now(v, seed, s) == (t < 0 ? s.was : (unsigned)t));
                const int was = Loose::kGear[s.was].kind, now = KindOf(t < 0 ? s.was : t);
                const bool hot = s.flags & Loose::kHot;
                if (mode == 0) {
                    CHECK(t < 0);
                    continue;
                }
                ++kinds[mode][now];
                if (t < 0) {
                    CHECK(hot && was >= Loose::kArrows);
                    continue;
                }
                CHECK(t < (int)Loose::kThingCount);
                ++seen[t];
                if (t < (int)Loose::kGearCount) CHECK(Loose::kGear[t].given);
                if (mode == 1 || (s.flags & Loose::kSameKind)) CHECK(now == (was == Loose::kSmall ? Loose::kArrows : was));
                if (was == Loose::kSmall) CHECK(now >= Loose::kArrows);
                if (hot) CHECK(now < Loose::kArrows ? Loose::kGear[t].hot : StartsWith(Loose::ThingName(t), "Item_Ore_"));
            }
        }
    for (unsigned t = 0; t < Loose::kThingCount; ++t) CHECK((seen[t] > 0) == (t >= Loose::kGearCount || Loose::kGear[t].given));
    // Seeds differ; other settings don't matter; the words change, older runs' words don't.
    Values v = Derived(), w = v;
    w[Id::EnemySpawns] = 0;
    w[Id::Chests] = 0;
    w[Id::EnemyWeapons] = 0;
    unsigned moved = 0;
    for (const auto& s : kSpots) {
        CHECK(Loose::Pick(v, 1, s) == Loose::Pick(w, 1, s));
        moved += Loose::Pick(v, 1, s) != Loose::Pick(v, 2, s);
    }
    CHECK(moved > n * 9 / 10);
    static const char* const kNames[8] = {"swords", "two-handed", "spears", "bows", "shields", "arrows", "single arrows", "ores, food, parts"};
    printf("loose items per seed   same kind  anything\n");
    for (int k = 0; k < 8; ++k) printf("  %-20s %9.1f %9.1f\n", kNames[k], kinds[1][k] / 100.0, kinds[2][k] / 100.0);
    printf("loose_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
