// Randomize Stats (rando/stats.hpp) on a PC.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include "rando/run_state.hpp"
#include "rando/stats.hpp"

using namespace Rando;
using namespace Stats;

static int g_Fails = 0;
static void Fill(Table& t, const Values& v, uint64_t seed) { Stats::Fill(t, v, seed, kLogicVersion); }
#define CHECK(c)                                                          \
    do {                                                                  \
        if (!(c)) {                                                       \
            if (g_Fails < 40) printf("FAIL line %d: %s\n", __LINE__, #c); \
            ++g_Fails;                                                    \
        }                                                                 \
    } while (0)

static Values With(int on, int mode, int custom) {
    Values v = DefaultValues();
    v[Id::RandomStats] = (int16_t)on;
    v[Id::StatsDeviation] = (int16_t)mode;
    v[Id::StatsCustom] = (int16_t)custom;
    return v;
}

int main() {
    static Table t, u;
    // The table: names are found, groups point to a row that stands for itself, levels rise.
    auto index = std::make_unique<Index>();
    for (unsigned i = 0; i < kRowCount; ++i) {
        CHECK(index->Find(kRows[i].name) == (int)i);
        CHECK(kRows[kRows[i].like].like == kRows[i].like && kRows[kRows[i].like].kind == kRows[i].kind && kRows[i].level < 5);
        if (kRows[i].kind != GearTable::Armor)
            for (unsigned s = 0; s < kStatCount; ++s) CHECK(Vanilla(i, s) == Vanilla(kRows[i].like, s));
    }
    for (const char* n : {"", "Weapon_", "Weapon_Sword_502", "Armor_999_Head", "Enemy_Lynel_Dark", "Weapon_Sword_0010"}) CHECK(index->Find(n) == -1);
    CHECK(index->Find(nullptr) == -1 && !strcmp(kRows[GearTable::kMasterSword].name, "Weapon_Sword_070"));

    // Off, and not in the presets.
    for (const Values& v : {DefaultValues(), VanillaValues(), With(0, 1, 500)}) {
        Fill(t, v, 5);
        CHECK(!t.on && MasterSwordGlow(t) == 60);
        for (unsigned i = 0; i < kRowCount; ++i)
            for (unsigned s = 0; s < kStatCount; ++s) CHECK(t.now[i][s] == Vanilla(i, s));
    }

    // Both ways of rolling.
    unsigned rolls = 0, high = 0, low = 0, made[5] = {}, good[5] = {}, same[5] = {};
    int least = 9999, most = 0;
    bool up = false, down = false;
    for (int seed = 0; seed < 200; ++seed)
        for (int mode = 0; mode < 5; ++mode) {
            const int custom[5] = {0, 1, 10, 200, 998}, d = custom[mode];
            const Values v = With(1, mode ? Val::DeviationCustom : Val::DeviationMax, mode ? d : 7);
            Fill(t, v, seed);
            Fill(u, v, seed);
            CHECK(!memcmp(&t, &u, sizeof t) && t.on);
            for (unsigned i = 0; i < kRowCount; ++i)
                for (unsigned s = 0; s < kStatCount; ++s) {
                    const int was = Vanilla(i, s), now = t.now[i][s];
                    if (was <= 0) {
                        CHECK(now == was);
                        continue;
                    }
                    CHECK(now >= 1 && now <= 999);
                    if (mode) CHECK(now >= was - d && now <= was + d);
                    if (mode == 2) {
                        up |= now == was + 10;
                        down |= now == was - 10;
                    }
                    if (kRows[i].like == i && was > 1) {
                        ++made[mode];
                        good[mode] += mode ? now > was : now > 20;
                        same[mode] += now == was;
                    }
                    if (kRows[i].kind != GearTable::Armor) {
                        CHECK(now == t.now[kRows[i].like][s]);
                        if (!mode) {
                            ++rolls;
                            high += now > 748;
                            low += now <= 12;
                            least = now < least ? now : least;
                            most = now > most ? now : most;
                        }
                    } else
                        for (unsigned k = 0; k < kRowCount; ++k)    // upgrading never makes it worse
                            if (seed < 20 && kRows[k].kind == GearTable::Armor && kRows[k].like == kRows[i].like && kRows[k].level > kRows[i].level)
                                CHECK(t.now[k][s] >= now);
                }
            const int m = t.now[GearTable::kMasterSword][Attack];
            CHECK(MasterSwordGlow(t) == (m + 30 > 999 ? 999 : m + 30));
        }
    // One in ten is above 20 on Max; one in four is better on Custom, and nothing stays as it was.
    CHECK(up && down && least == 1 && most > 950 && low > rolls / 2 && high * 80 < rolls);
    auto share = [&](int m) { return (double)good[m] / made[m]; };
    CHECK(share(0) > 0.09 && share(0) < 0.11);
    for (int m = 2; m < 5; ++m) CHECK(share(m) > 0.24 && share(m) < 0.26 && !same[m]);
    printf("stats_test: Max: %.1f%% above 20, %.1f%% up to 12, %.2f%% above 748; Custom 10: %.1f%% better\n", 100 * share(0), 100.0 * low / rolls,
           100.0 * high / rolls, 100 * share(2));
    // Runs from 0.13.0 keep their numbers: sword 1 of seed Zelda, as its log had it.
    Stats::Fill(t, With(1, 0, 10), 1, 5);
    {
        double sum = 0;
        unsigned n = 0;
        for (unsigned i = 0; i < kRowCount; ++i)
            if (kRows[i].kind != GearTable::Armor) {
                sum += t.now[i][Life];
                ++n;
            }
        CHECK(sum / n > 350 && sum / n < 650);
    }
    Stats::Fill(t, With(1, 1, 321), SeedFromText("Zelda"), 5);
    CHECK(t.now[0][Attack] == 215 && t.now[0][Life] == 134);
    Fill(t, With(1, 0, 10), 1);
    Fill(u, With(1, 0, 10), 2);
    CHECK(memcmp(&t, &u, sizeof t));

    // The settings: they show in the keywords only while they do something.
    const Phrase off = SectionKeywords(DefaultValues(), (unsigned)Section::Challenge);
    auto words = [](const Values& v) { return SectionKeywords(v, (unsigned)Section::Challenge); };
    CHECK(Eq(words(With(0, 1, 500)).s, off.s) && Eq(words(With(0, 0, 5)).s, off.s) && Eq(words(With(1, 0, 5)).s, words(With(1, 0, 50)).s));
    CHECK(!Eq(words(With(1, 0, 5)).s, off.s) && !Eq(words(With(1, 1, 5)).s, words(With(1, 1, 50)).s) && !Eq(words(With(1, 1, 10)).s, words(With(1, 0, 10)).s));
    CHECK(Blocker(With(0, 0, 5), (unsigned)Id::StatsCustom) == Id::RandomStats && Blocker(With(1, 0, 5), (unsigned)Id::StatsCustom) == Id::StatsDeviation);

    // Saved with the run.
    static Run a, b;
    static uint8_t buf[kRunFileMax];
    BuildRun(a, With(1, 1, 321), "Zelda");
    const uint32_t n = SerializeRun(a, buf, sizeof buf);
    CHECK(n && DeserializeRun(buf, n, b) == LoadResult::Ok && b.values[Id::StatsCustom] == 321 && b.values[Id::RandomStats] == 1);
    CHECK(b.logic == kLogicVersion);
    Fill(t, a.values, a.seed);
    Fill(u, b.values, b.seed);
    CHECK(!memcmp(&t, &u, sizeof t));
    printf("stats_test: %u rows; sword 1 of seed Zelda: attack %d, durability %d. %s (%d failed)\n", kRowCount, t.now[0][Attack], t.now[0][Life],
           g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
