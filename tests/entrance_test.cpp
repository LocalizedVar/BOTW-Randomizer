// Shuffled entrances (rando/entrances.hpp) on a PC.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstring>
#include "rando/entrances.hpp"
#include "rando/run_state.hpp"

using namespace Rando;
using namespace Rando::Entrances;

static int g_Fails = 0;
#define CHECK(c)                                                            \
    do {                                                                    \
        if (!(c)) {                                                         \
            if (g_Fails++ < 20) printf("FAIL line %d: %s\n", __LINE__, #c); \
        }                                                                   \
    } while (0)

int main() {
    Values v = DefaultValues();
    CHECK(!Shuffled(v) && !Shuffled(VanillaValues()));
    v[Id::ShrineEntrances] = 0;
    v[Id::BeastEntrances] = 1;    // greyed out: no effect
    for (uint64_t seed = 0; seed < 50; ++seed) {
        const Entrances::Map m = Build(v, seed);
        for (unsigned i = 0; i < kGateCount; ++i) CHECK(m.to[i] == i && m.from[i] == i);
    }

    // Where 4 gates lead, over many seeds: every order of the Plateau about equally often.
    static int plateau[4][4], seen[kGateCount][kGateCount];
    int beastFromShrine = 0, shrineFromBeast = 0, self = 0;
    const int kSeeds = 20000;
    for (int s = 0; s < kSeeds; ++s) {
        const int beasts = s & 1;
        v[Id::ShrineEntrances] = 1;
        v[Id::BeastEntrances] = (int16_t)beasts;
        const uint64_t seed = Mix64(s);
        const Entrances::Map m = Build(v, seed);
        if (s < 50) {
            const Entrances::Map again = Build(v, seed);
            CHECK(!memcmp(&m, &again, sizeof(m)));
        }
        bool hit[kGateCount] = {};
        for (unsigned g = 0; g < kGateCount; ++g) {
            CHECK(m.to[g] < kGateCount && !hit[m.to[g]]);
            hit[m.to[g]] = true;            // one each
            CHECK(m.from[m.to[g]] == g);    // coupled
            CHECK(IsPlateau(g) == IsPlateau(m.to[g]));
            if (!beasts && IsBeast(g)) CHECK(m.to[g] == g);
            beastFromShrine += !IsBeast(g) && IsBeast(m.to[g]);
            shrineFromBeast += IsBeast(g) && !IsBeast(m.to[g]);
            self += m.to[g] == g;
            ++seen[g][m.to[g]];
        }
        for (int a = 0; a < 4; ++a)
            for (int b = 0; b < 4; ++b) plateau[a][b] += m.to[EntranceTable::kPlateau[a]] == EntranceTable::kPlateau[b];

        // With any set of beasts cleared: every place that can still be entered has exactly
        // one gate that is still there, and leaving goes back to that gate.
        for (unsigned cleared = 0; cleared < 16; ++cleared) {
            auto gone = [&](unsigned n) { return IsBeast(n) && (cleared >> (n - kMonkCount) & 1); };
            int reached[kGateCount] = {};
            for (unsigned g = 0; g < kGateCount; ++g) {
                if (gone(g)) continue;
                const unsigned in = m.In(g, cleared);
                CHECK(!gone(in));
                ++reached[in];
                CHECK(m.Out(in, cleared) == g);
            }
            for (unsigned n = 0; n < kGateCount; ++n) CHECK(reached[n] == !gone(n));
            // Right after a beast's last scenes, already marked as cleared: back to the
            // gate Link came in by, unless that is the beast's own.
            for (unsigned b = kMonkCount; b < kGateCount; ++b)
                if (!gone(b)) CHECK(m.Out(b, cleared | 1u << (b - kMonkCount)) == m.Out(b, cleared));
        }
    }
    for (auto& a : plateau)
        for (int n : a) CHECK(n > kSeeds / 4 * 0.93 && n < kSeeds / 4 * 1.07);
    int empty = 0;
    for (unsigned g = 0; g < kGateCount; ++g)
        for (unsigned i = 0; i < kGateCount; ++i) empty += IsPlateau(g) == IsPlateau(i) && !seen[g][i];
    CHECK(empty == 0);
    printf("%d seeds: shrine -> beast %.2f, beast -> shrine %.2f per seed with beasts, %.2f lead to themselves\n", kSeeds, beastFromShrine / (kSeeds / 2.0),
           shrineFromBeast / (kSeeds / 2.0), self / (double)kSeeds);

    // Names.
    CHECK(FromMapName("Dungeon000") == 0 && FromMapName("Dungeon119") == 119 && FromMapName("Dungeon120") == -1 && FromMapName("Dungeon12") == -1);
    CHECK(FromMapName("Dungeon0381") == -1 && FromMapName("RemainsWind") == 120 && FromMapName("RemainsElectric") == 123 && FromMapName("Remains") == -1);
    CHECK(FromMapName("E-6") == -1 && FromMapName("") == -1 && FromMapName(nullptr) == -1 && FromMapName("FinalTrial") == -1);
    CHECK(!strcmp(InsideMap(38).s, "CDungeon/Dungeon038") && !strcmp(InsideMap(123).s, "MainFieldDungeon/RemainsElectric"));
    CHECK(!strcmp(OutsideMap(38).s, "MainField/E-6") && !strcmp(OutsideMap(121).s, "MainField/I-4"));
    CHECK(!strcmp(OutsideSpot(38, true).s, "CDungeon038_1") && !strcmp(OutsideSpot(38, false).s, "StartPos_CDungeon038"));
    CHECK(!strcmp(OutsideSpot(123, true).s, "RemainsElectric_Escape") && !strcmp(OutsideSpot(120, false).s, "RemainsWind_Escape"));
    for (unsigned n = 0; n < kGateCount; ++n) CHECK(FromMapName(strchr(InsideMap(n).s, '/') + 1) == (int)n);

    // The beasts' used entrances are kept by a save, and never carried into a new run.
    {
        static Run a, b;
        static uint8_t buf[kRunFileMax];
        Values w = DefaultValues();
        w[Id::ShrineEntrances] = 1;
        w[Id::BeastEntrances] = 1;
        w[Id::BeastGates] = 9;
        BuildRun(a, w, "ganon");
        CHECK(a.values[Id::BeastGates] == 0);
        a.values[Id::BeastGates] = 5;
        const uint32_t n = SerializeRun(a, buf, sizeof(buf));
        CHECK(n && DeserializeRun(buf, n, b) == LoadResult::Ok && b.values[Id::BeastGates] == 5 && b.values[Id::ShrineEntrances] == 1 &&
              b.values[Id::BeastEntrances] == 1);
        const Entrances::Map x = Build(a.values, a.seed), y = Build(b.values, b.seed);
        CHECK(!memcmp(&x, &y, sizeof(x)));
        Values plain = w;
        plain[Id::ShrineEntrances] = plain[Id::BeastEntrances] = plain[Id::BeastGates] = 0;
        Values gates = plain;
        gates[Id::BeastGates] = 15;
        CHECK(!strcmp(RaceCode(plain, 1).s, RaceCode(gates, 1).s));
    }

    printf(g_Fails ? "entrances: %d FAILED\n" : "entrances: OK\n", g_Fails);
    return g_Fails != 0;
}
