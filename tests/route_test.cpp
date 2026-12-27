// The intended route (rando/route.hpp) on a PC: in thousands of worlds every step is played, with rules written apart from the route's own.
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include "check.hpp"
#include "play.hpp"
#include "rando/route.hpp"

using namespace Rando;

static std::string g_Now;
static Run g_Run;
static Route::Steps g_Steps;
static unsigned g_Length[3][2], g_Worlds[3][2];            // steps by run length; [1]: with every ability to be found

static bool Can(uint32_t have, uint32_t need) {
    const bool hits = (have >> (int)Ability::Weapon | have >> (int)Ability::Bow) & 1;
    return (hits || !(need & NeedsTable::kHit)) && !(need & ~NeedsTable::kHit & ~have);
}

// Walks the route. What it says is taken from the chest it is really in, and each step only counts if Link can get there with what he has by then.
static void Walk(const Run& r) {
    const uint32_t locks = (uint32_t)r.values[Id::LinkAbilities];
    const bool all = locks == (uint32_t)Val::AbilitiesAll, extreme = all && r.values[Id::AbilityStart] == Val::StartExtreme;
    uint32_t have = ~locks & ~(15u << NeedsTable::kFirstRune) & ~NeedsTable::kHit;
    if (extreme) have |= Bit(Ability::Sprint) | Bit(Ability::Crouch);
    else if (all) have |= Bit(Ability::Climb);
    const auto has = [&](Ability a) { return (have & Bit(a)) != 0; };
    const Entrances::Map doors = Entrances::Build(r.values, r.seed);
    std::set<unsigned> done;
    bool left = false;
    unsigned cleared = 0;
    CHECK(g_Steps.count >= 6 && g_Steps.list[g_Steps.count - 1].goal == Route::kGanon);
    for (unsigned i = 0; i < g_Steps.count; ++i) {
        const Route::Step& s = g_Steps.list[i];
        CHECK(s.sure && done.insert(s.goal).second);
        CHECK(!(s.takes & ~have) && !(s.takes & ~(locks | 15u << NeedsTable::kFirstRune)));          // he has what it says it takes, and all of that are items
        CHECK(Route::Name(r, s).n && Route::Takes(r, s).n < 399);
        const auto shrine = [&](unsigned in) {
            const unsigned gate = doors.Out(in, cleared);
            CHECK(Can(have, NeedsTable::kInside[in] | NeedsTable::kGate[gate]) && has(Ability::Climb));
            CHECK(left || Entrances::IsPlateau(in));
            CHECK(s.at.gate == (int)gate && s.at.star);
        };
        if (s.goal >= Route::kRunes && s.goal < Route::kGlider) {
            shrine(NeedsTable::kRuneShrine[s.goal - Route::kRunes]);
            have |= 1u << s.goal;
            continue;
        }
        if (s.goal == Route::kLeave) {
            CHECK(has(Ability::Climb) && has(Ability::Talk) && have >> NeedsTable::kFirstRune == 15);
            CHECK(r.placement.paragliderChest < 0 || done.count(Route::kGlider));
            left = true;
            continue;
        }
        if (s.goal >= Route::kClear && s.goal < Route::kPower) {
            const unsigned beast = s.goal - Route::kClear;
            CHECK(left && (has(Ability::Weapon) || has(Ability::Bow)) && s.at.gate == (int)doors.Out(kMonkCount + beast, cleared));
            cleared |= 1u << beast;
            continue;
        }
        if (s.goal == Route::kGanon) {
            CHECK(left && has(Ability::Weapon) && has(Ability::Bow) && i + 1 == g_Steps.count);
            const int win = r.values[Id::WinConditions];
            unsigned beasts = 0, powers = 0;
            for (unsigned b = 0; b < kBeastCount; ++b) { beasts += done.count(Route::kClear + b); powers += done.count(Route::kPower + b); }
            const unsigned many = r.values[Id::RunLength] == Val::LengthShort ? 2 : 4;
            CHECK((!(win & Val::WinBeasts) || beasts >= many) && (!(win & Val::WinChampions) || powers >= many));
            CHECK(!(win & Val::WinMemories) || done.count(Route::kMemories));
            CHECK(!(win & Val::WinSword) || done.count(Route::kSword));
            continue;
        }
        if (s.goal == Route::kMemories) { CHECK(left); continue; }
        const uint16_t item = s.goal == Route::kGlider ? kParagliderItem : s.goal == Route::kSword ? kMasterSword :
                              s.goal < Route::kRunes ? (uint16_t)(kFirstAbility + s.goal) : kSpecials[3 + s.goal - Route::kPower];
        using W = Hints::Where;
        switch (s.at.where.type) {
            case W::Nowhere: CHECK(s.goal == Route::kSword && r.values[Id::MasterSword] != Val::SwordChest && left); break;
            case W::Chest:
            case W::ShrineChest: {
                const unsigned row = ChestPlaces::kRows[s.at.where.index].chest;
                const Entry& c = kChests[row];
                CHECK(r.placement.item[row] == item && !(c.flags & kDlc));
                CHECK(left || (c.flags & (kParaglider | kFirst)));
                CHECK((c.flags & kFirst) || has(Ability::Climb) || (extreme && IsWalkChest(c)));
                if (c.shrine != kNoShrine) shrine(c.shrine);
                else CHECK(Can(have, RawNeeds(row, doors)));
                break;
            }
            case W::Monk: CHECK(r.placement.spot[s.at.where.index] == item); shrine(s.at.where.index); break;
            case W::Champion:
            case W::BeastHeart: CHECK(done.count(Route::kClear + s.at.where.inside - kMonkCount)); break;
            default: CHECK(left);
        }
        if (s.goal < Route::kRunes) have |= 1u << s.goal;
    }
}

// What a run needs is where the setting needed_regions says. Champions' abilities can only move if something there is random.
static void Regions(const Run& r) {
    using W = Hints::Where;
    const uint32_t regions = KeyRegions(r.values, r.seed);
    const int picked = r.values[Id::NeededRegions];
    CHECK(CountFlags((int)regions) == (picked == 0 ? 15 : picked == 1 ? 9 : picked == 2 ? 6 : 4) && (regions >> kPlateauRegion & 1));
    for (unsigned i = 0; picked && i < g_Steps.count; ++i) {
        const Route::Step& s = g_Steps.list[i];
        if (s.at.where.type == W::Nowhere) continue;
        const bool power = s.goal >= Route::kPower && s.goal < Route::kMemories;
        if (!power || (r.values[Id::Chests] && r.values[Id::Progression] & Val::FromBeasts)) CHECK(s.at.star && (regions >> s.at.spot.region & 1));
    }
}

// "Nothing you need is here" has to be true: he wins without ever going to any of those regions.
static unsigned g_Free;
static void Spared(const Run& r) {
    const uint32_t left = Route::RegionsLeft(g_Steps, 0), closed = kAllRegions & ~left & ~(1u << kPlateauRegion);
    g_Free += CountFlags((int)closed);
    CHECK(!(Play(r, closed) & (1u << 31 | Bit(Ability::Weapon) | Bit(Ability::Bow))));
    uint64_t all = 0;
    for (unsigned i = 0; i < g_Steps.count; ++i) all |= Route::One(g_Steps.list[i].goal);
    CHECK(Route::RegionsLeft(g_Steps, all) == 0);
    CHECK(Route::MemoriesLeft(g_Steps, 0) == ((r.values[Id::WinConditions] & Val::WinMemories) != 0) && !Route::MemoriesLeft(g_Steps, all));
}

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    unsigned worlds = 0, steps = 0, longest = 0;
    for (unsigned n = 0; n < 6000; ++n) {
        SplitMix64 rng{Mix64(n)};
        Values v = DefaultValues();
        if (n) {
            const auto roll = [&](Id id, unsigned below) { v[id] = (int)rng.Below(below); };
            roll(Id::Chests, 3); roll(Id::OldMan, 4); roll(Id::Progression, Val::FromAll + 1); roll(Id::WinConditions, 16); roll(Id::MasterSword, 2);
            roll(Id::ShrineEntrances, 2); roll(Id::BeastEntrances, 2); roll(Id::Dlc, 2); roll(Id::AbilityStart, 2);
            roll(Id::RunLength, 3); roll(Id::NeededRegions, 4);
            v[Id::Mystery] = n % 10 == 9;
            v[Id::LinkAbilities] = n % 3 == 0 ? Val::AbilitiesAll : n % 3 == 1 ? (int)rng.Below(1u << kAbilityCount) & Val::AbilitiesAll : 0;
        }
        char seed[16];
        sprintf(seed, "%u", n);
        g_Now = std::string("world ") + seed;
        BuildRun(g_Run, v, seed);
        Route::Build(g_Run, g_Steps);
        Walk(g_Run);
        Regions(g_Run);
        Spared(g_Run);
        g_Length[g_Run.values[Id::RunLength]][n % 3 == 0] += v[Id::Mystery] ? 0 : g_Steps.count;
        g_Worlds[g_Run.values[Id::RunLength]][n % 3 == 0] += !v[Id::Mystery];
        if (!n) CHECK(g_Steps.count == 7);                 // the usual settings: four runes, the Paraglider, the Old Man, Ganon
        ++worlds;
        steps += g_Steps.count;
        if (g_Steps.count > longest) longest = g_Steps.count;
    }
    // Steps by run length, with a few abilities to be found and with all of them.
    printf("regions with nothing needed: %.1f of 14\nsteps, short to long:", (double)g_Free / worlds);
    for (int all = 0; all < 2; ++all) {
        double each[3];
        for (int l = 0; l < 3; ++l) printf(" %.1f", each[l] = (double)g_Length[l][all] / g_Worlds[l][all]);
        CHECK(each[0] + 1 < each[1] && each[1] <= each[2] + (all ? 0 : 0.5));
        printf(all ? "\n" : ", all abilities:");
    }
    // A run whose abilities can't all be reached, as if from another version: it still ends.
    for (unsigned n = 0; n < 300; ++n) {
        Values v = DefaultValues();
        v[Id::LinkAbilities] = Val::AbilitiesAll;
        v[Id::WinConditions] = 15;
        char seed[16];
        sprintf(seed, "%u", n);
        BuildRun(g_Run, v, seed);
        SplitMix64 rng{n};
        for (unsigned k = 0; k < 400; ++k) {
            uint16_t &a = g_Run.placement.item[rng.Below(kChestCount)], &b = g_Run.placement.item[rng.Below(kChestCount)];
            const uint16_t t = a;
            a = b;
            b = t;
        }
        for (uint16_t& i : g_Run.placement.item) if (IsAbility(i) && rng.Below(9) == 0) i = 0;
        g_Run.logic = 5 + n % 12;
        Route::Build(g_Run, g_Steps);
        CHECK(g_Steps.count && g_Steps.list[g_Steps.count - 1].goal == Route::kGanon);
        for (unsigned i = 0; i < g_Steps.count; ++i) CHECK(Route::Takes(g_Run, g_Steps.list[i]).n < 399);
    }
    printf("route_test: %s (%d failed), %u worlds, %u steps in the middle, %u at most\n", g_Fails ? "FAILED" : "ok", g_Fails, worlds, steps / worlds, longest);
    return g_Fails != 0;
}
