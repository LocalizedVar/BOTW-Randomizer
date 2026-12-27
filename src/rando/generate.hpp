#pragma once
// Seed + settings -> the whole world: placement.hpp's chests and rewards, and Link's abilities among them, so that all of them can be found.
//
// What it takes to get to a place is in needs_table.hpp, and kNeedsArmor and kWarm for chests out in the world. The abilities are placed one after
// the other, each only where what it takes to get there doesn't, over any number of steps, take the ability itself. So there is always one
// that Link can get next, whatever the entrances lead to. What the Great Plateau must hold is said at PlaceAbilities.
//
// No game access here; datagen/shuffle.py mirrors it, see placement.hpp.
#include <cstdint>
#include "chest_places.hpp"
#include "entrances.hpp"
#include "needs_table.hpp"
#include "placement.hpp"

namespace Rando {

static_assert(kAbilityCount <= NeedsTable::kFirstRune);
inline constexpr uint32_t Bit(Ability a) { return 1u << static_cast<unsigned>(a); }

// Chests on the Great Plateau that Link can walk to: no climbing, no jumping, no rune.
inline constexpr uint32_t kWalkChests[] = {946822747u, 1313140003u};
inline constexpr bool IsWalkChest(const Entry& c) {
    for (uint32_t h : kWalkChests) if (h == c.hash) return true;
    return false;
}

// What stands in for NeedsTable::kHit: the one he is sure to find on the Great Plateau.
inline Ability PlateauHit(const Values& vals, uint64_t seed) {
    const auto in = [&](Ability a) { return IsAbilityIn(vals[Id::LinkAbilities], a, kLogicVersion); };
    if (!in(Ability::Weapon)) return Ability::Count;                 // a branch will do
    return in(Ability::Bow) && Stream(seed, "abilities/hit").Below(2) ? Ability::Bow : Ability::Weapon;
}

// The abilities that getting to a chest may take, and the runes.
inline uint32_t RawNeeds(unsigned chest, const Entrances::Map& doors) {
    const Entry& c = kChests[chest];
    uint32_t need = 0;
    if (c.shrine != kNoShrine) need = NeedsTable::kInside[c.shrine] | NeedsTable::kGate[doors.from[c.shrine]];
    else if (c.flags & kNeedsArmor) need = Bit(Ability::Armor);
    else if (c.flags & kParaglider) {
        need = c.flags & (kWarm | kFirst) ? 0 : Bit(Ability::Eat);
        for (const NeedsTable::Chest& p : NeedsTable::kPlateauChests) if (p.hash == c.hash) need |= p.need;
    }
    return need;
}
// The same with an ability for kHit: `hit` from PlateauHit.
inline uint32_t ChestNeeds(unsigned chest, const Entrances::Map& doors, Ability hit) {
    const uint32_t need = RawNeeds(chest, doors);
    return need & NeedsTable::kHit ? (need & ~NeedsTable::kHit) | (hit == Ability::Count ? 0 : Bit(hit)) : need;
}

// ---- regions ----------------------------------------------------------------

// The region of each chest; inside a shrine it is that of the entrance leading there (ChestRegion).
inline constexpr unsigned kPlateauRegion = 6;
struct ChestRegions { uint8_t of[kChestCount]; };
inline constexpr ChestRegions kChestRegions = [] {
    ChestRegions r{};
    for (const ChestPlaces::Row& row : ChestPlaces::kRows) r.of[row.chest] = row.region;
    return r;
}();
inline unsigned GateRegion(unsigned gate) {
    return Entrances::IsBeast(gate) ? EntranceTable::kBeastGates[gate - kMonkCount].region : ChestPlaces::kShrines[gate].region;
}
inline unsigned ChestRegion(unsigned chest, const Entrances::Map& doors) {
    const uint8_t shrine = kChests[chest].shrine;
    return shrine < kMonkCount ? GateRegion(doors.from[shrine]) : kChestRegions.of[chest];             // the shrines of the DLC have no door here
}
// The setting needed_regions: a bit for each region that can have what Link needs. The Great Plateau always can.
inline constexpr unsigned kMapRegions = ChestPlaces::kBeastRegion;
inline constexpr uint32_t kAllRegions = (1u << kMapRegions) - 1;
inline uint32_t KeyRegions(const Values& vals, uint64_t seed) {
    constexpr unsigned kHowMany[] = {kMapRegions - 1, 8, 5, 3};
    const int how = vals[Id::NeededRegions];
    if (how == Val::RegionsAll) return kAllRegions;
    uint8_t list[kMapRegions];
    unsigned n = 0;
    for (unsigned r = 0; r < kMapRegions; ++r) if (r != kPlateauRegion) list[n++] = static_cast<uint8_t>(r);
    SplitMix64 rng = Stream(seed, "regions");
    uint32_t picked = 1u << kPlateauRegion;
    for (unsigned i = 0; i < kHowMany[how]; ++i) {
        const unsigned k = rng.Below(n);
        picked |= 1u << list[k];
        list[k] = list[--n];
    }
    return picked;
}
// Is what is in a shrine or a Divine Beast in one of those regions, whatever Link does first? Not behind another beast's entrance: once that beast is
// cleared, the way there is somewhere else (entrances.hpp).
inline bool InKeyRegions(uint32_t regions, unsigned inside, const Entrances::Map& doors) {
    const unsigned gate = doors.from[inside];
    return (regions >> GateRegion(gate) & 1) && (regions == kAllRegions || !Entrances::IsBeast(gate) || gate == inside);
}
inline bool ChestInKeyRegions(uint32_t regions, unsigned chest, const Entrances::Map& doors) {
    const uint8_t shrine = kChests[chest].shrine;
    return shrine < kMonkCount ? InKeyRegions(regions, shrine, doors) : (regions >> kChestRegions.of[chest] & 1) != 0;
}

// ---- Link's abilities -------------------------------------------------------

// THE GREAT PLATEAU is a world of its own, as Link can't leave it before its four shrines are done and he has talked to the Old Man. So it holds
//   Climbing     in one of the two chests he wakes up next to: the way out takes it. If all abilities are missing, he starts with it, or
//                (Extreme) it is in one of kWalkChests.
//   Talking      the Old Man won't hand over his reward without a word.
//   Eating       two of the shrines are in the cold. It is never there, or behind them.
//   PlateauHit   Using Weapons or Archery, if he can use neither: there is a boulder to be hit in Owa Daim. With only Using Weapons missing, that: he
//                may not find a bow.
// Everything else can be anywhere, one in three in a shrine. Not in a place of the DLC.
//
// The runes count, too (since logic 13): each is in its own shrine, and with shuffled entrances the way into that one may take food. A chest under
// water takes Magnesis, which takes whatever is asked of Link at the entrance that leads to it, and so on. They never move, so they are only steps
// on the way: NeedsTable::kFirstRune.
//
// Run Length: of eight such chests a short run takes the one that asks for the fewest abilities and runes, with what those ask for, a long one the
// one that asks for the most, and two in three are in a shrine.
//
// What was in the chest is dropped if there is plenty of it. Anything else takes the place of something that nobody misses (CommonChest).
inline void PlaceAbilities(const Values& vals, uint64_t seed, Placement& out) {
    SplitMix64 rng = Stream(seed, "abilities");
    const Entrances::Map doors = Entrances::Build(vals, seed);
    const Ability hit = PlateauHit(vals, seed);
    uint32_t takes[kAbilityCount] = {};        // of those placed: what it takes to get there
    const uint32_t regions = KeyRegions(vals, seed);
    const int length = vals[Id::RunLength];
    auto all = [&](uint32_t need) {            // with what that takes, and so on
        for (uint32_t was = 0; was != need;) {
            was = need;
            for (unsigned a = 0; a < kAbilityCount; ++a) if (was >> a & 1) need |= takes[a];
            for (unsigned r = 0; r < sizeof(NeedsTable::kRuneShrine); ++r)
                if (was >> (NeedsTable::kFirstRune + r) & 1) need |= NeedsTable::kGate[doors.from[NeedsTable::kRuneShrine[r]]];
        }
        return need;
    };
    uint32_t asks = 15u << NeedsTable::kFirstRune;                   // what makes the way longer: abilities to be found, and runes
    for (unsigned a = 0; a < kAbilityCount; ++a) {
        const Ability it = static_cast<Ability>(a);
        if (IsAbilityIn(vals[Id::LinkAbilities], it, kLogicVersion) && !IsStartAbility(vals, it, kLogicVersion)) asks |= Bit(it);
    }
    auto pick = [&](auto&& fits) {
        if (length == Val::LengthNormal) return AnyChest(rng, fits);
        static uint16_t s_Fits[kChestCount];
        unsigned n = 0;
        for (unsigned i = 0; i < kChestCount; ++i) if (fits(i)) s_Fits[n++] = static_cast<uint16_t>(i);
        int best = -1, most = 0;
        for (unsigned k = 0; n && k < 8; ++k) {
            const unsigned i = s_Fits[rng.Below(n)];
            const int c = CountFlags(static_cast<int32_t>(all(ChestNeeds(i, doors, hit)) & asks));
            if (best >= 0 && (length == Val::LengthShort ? c >= most : c <= most)) continue;
            best = static_cast<int>(i);
            most = c;
        }
        return best;
    };
    auto place = [&](Ability a) {
        if (!IsAbilityIn(vals[Id::LinkAbilities], a, kLogicVersion) || IsStartAbility(vals, a, kLogicVersion)) return;
        const bool walk = a == Ability::Climb && IsStartAbility(vals, Ability::Sprint, kLogicVersion);
        const bool plateau = a == Ability::Talk || a == Ability::Eat || a == hit;
        auto fits = [&](unsigned i) {
            const Entry& c = kChests[i];
            if (!(c.flags & kAbility) || static_cast<int>(i) == out.paragliderChest || IsAbility(out.item[i])) return false;
            if (walk ? !IsWalkChest(c) : ((c.flags & kFirst) != 0) != (a == Ability::Climb)) return false;
            if (plateau && !(c.flags & kParaglider)) return false;
            return !(all(ChestNeeds(i, doors, hit)) & Bit(a));
        };
        const bool shrine = a != Ability::Climb && rng.Below(3) < (length == Val::LengthLong ? 2u : 1u);
        auto near = [&](unsigned i) { return ChestInKeyRegions(regions, i, doors) && fits(i); };
        int at = pick([&](unsigned i) { return ((kChests[i].flags & kShrine) != 0) == shrine && near(i); });
        if (at < 0 && regions != kAllRegions) at = pick(near);
        if (at < 0) at = pick(fits);
        if (at < 0) return;                    // can't be: there are more such chests than abilities
        takes[static_cast<unsigned>(a)] = ChestNeeds(static_cast<unsigned>(at), doors, hit);
        const uint16_t was = out.item[at];
        out.item[at] = AbilityItem(a);
        if (IsPlenty(was)) return;
        if (const int to = CommonChest(rng, out); to >= 0) out.item[to] = was;
    };
    // First those with the fewest chests to choose from.
    const Ability first[] = {Ability::Climb, Ability::Eat, Ability::Talk, hit};
    for (Ability a : first) if (a != Ability::Count) place(a);
    // In a long run what the last fight takes comes last: then it can be behind all the others.
    const auto late = [&](Ability a) { return length == Val::LengthLong && (a == Ability::Weapon || a == Ability::Bow); };
    for (int last = 0; last < 2; ++last)
        for (unsigned a = 0; a < kAbilityCount; ++a) {
            const Ability it = static_cast<Ability>(a);
            bool done = late(it) != (last != 0);
            for (Ability f : first) done |= it == f;
            if (!done) place(it);
        }
}

// With the Champions' abilities as a win condition and only some regions for what Link needs: into a chest there, or to a monk. It trades places with
// what is there, but not with a Heart Container: SpreadHearts has put those where they are easy to get to. If nothing there is random, it stays
// where it is.
inline void GatherChampionAbilities(const Values& vals, uint64_t seed, Placement& out) {
    if (vals[Id::NeededRegions] == Val::RegionsAll || !(vals[Id::WinConditions] & Val::WinChampions) || !(vals[Id::Progression] & Val::FromBeasts)) return;
    const uint32_t regions = KeyRegions(vals, seed);
    const Entrances::Map doors = Entrances::Build(vals, seed);
    SplitMix64 rng = Stream(seed, "regions/champions");
    auto power = [](uint16_t item) { for (unsigned i = 3; i < 7; ++i) if (item == kSpecials[i]) return true; return false; };
    static uint16_t* s_To[kChestCount + kMonkCount];
    unsigned n = 0;
    const auto free = [&](uint16_t& at) { if (!power(at) && !IsOwn(at) && at != kMasterSword && at != kHeartItem) s_To[n++] = &at; };
    if (vals[Id::Chests] != Val::ChestsVanilla)
        for (unsigned i = 0; i < kChestCount; ++i)
            if (ChestTakesSpecials(kChests[i]) && !IsExtra(kChests[i]) && static_cast<int>(i) != out.paragliderChest && ChestInKeyRegions(regions, i, doors))
                free(out.item[i]);
    if (vals[Id::Progression] & Val::FromShrines)
        for (unsigned s = 0; s < kMonkCount; ++s) if (InKeyRegions(regions, s, doors)) free(out.spot[s]);
    auto move = [&](uint16_t& from, int spot) {
        for (unsigned tries = 0; n && tries < 1000; ++tries) {
            const unsigned k = rng.Below(n);
            uint16_t& to = *s_To[k];
            if (spot >= 0 && !SpotTakes(static_cast<unsigned>(spot), to)) continue;
            const uint16_t t = to; to = from; from = t;
            s_To[k] = s_To[--n];
            return;
        }
    };
    for (unsigned i = 0; i < kChestCount; ++i) if (power(out.item[i]) && !ChestInKeyRegions(regions, i, doors)) move(out.item[i], -1);
    for (unsigned s = 0; s < kSpotCount; ++s) {
        if (out.spot[s] >= kItemCount || !power(out.spot[s])) continue;
        const bool beast = s >= kFirstChampion && s < kFirstKorok;
        if (s < kMonkCount ? InKeyRegions(regions, s, doors) : beast ? InKeyRegions(regions, kMonkCount + (s - kFirstChampion) % kBeastCount, doors)
            : IsKorok(s) && (regions >> KorokTable::kKoroks[s - kFirstKorok].region & 1)) continue;
        move(out.spot[s], static_cast<int>(s));
    }
}

inline void Generate(const Values& vals, uint64_t seed, Placement& out) {
    Distribute(vals, seed, out);
    ShuffleGroup(vals, seed, kMaster, "chests/master", out);
    ShuffleGroup(vals, seed, kTrial, "chests/trial", out);
    FreeChampionAbilities(vals, seed, out);
    SpreadHearts(vals, seed, out);
    AddSlots(vals, seed, out);
    PlaceAbilities(vals, seed, out);
    PlaceMasterSword(vals, seed, out, [regions = KeyRegions(vals, seed), doors = Entrances::Build(vals, seed)](unsigned i) {
        return ChestInKeyRegions(regions, i, doors);
    });
    AddWeapons(vals, seed, out);
    GatherChampionAbilities(vals, seed, out);
}

}  // namespace Rando
