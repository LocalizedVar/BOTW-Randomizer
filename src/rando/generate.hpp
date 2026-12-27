#pragma once
// Seed + settings -> the whole world: placement.hpp's chests and rewards, and Link's abilities among them, so that all of them can be found.
//
// What it takes to get to a place is in needs_table.hpp, and kNeedsArmor and kWarm for chests out in the world. The abilities are placed one after
// the other, each only where what it takes to get there doesn't, over any number of steps, take the ability itself. So there is always one
// that Link can get next, whatever the entrances lead to. What the Great Plateau must hold is said at PlaceAbilities.
//
// No game access here; datagen/shuffle.py mirrors it, see placement.hpp.
#include <cstdint>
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
// What was in the chest is dropped if there is plenty of it. Anything else takes the place of something that nobody misses (CommonChest).
inline void PlaceAbilities(const Values& vals, uint64_t seed, Placement& out) {
    SplitMix64 rng = Stream(seed, "abilities");
    const Entrances::Map doors = Entrances::Build(vals, seed);
    const Ability hit = PlateauHit(vals, seed);
    uint32_t takes[kAbilityCount] = {};        // of those placed: what it takes to get there
    auto pick = [&](auto&& fits) { return AnyChest(rng, fits); };
    auto all = [&](uint32_t need) {            // with what that takes, and so on
        for (uint32_t was = 0; was != need;) {
            was = need;
            for (unsigned a = 0; a < kAbilityCount; ++a) if (was >> a & 1) need |= takes[a];
            for (unsigned r = 0; r < sizeof(NeedsTable::kRuneShrine); ++r)
                if (was >> (NeedsTable::kFirstRune + r) & 1) need |= NeedsTable::kGate[doors.from[NeedsTable::kRuneShrine[r]]];
        }
        return need;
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
        const bool shrine = a != Ability::Climb && rng.Below(3) == 0;
        int at = pick([&](unsigned i) { return ((kChests[i].flags & kShrine) != 0) == shrine && fits(i); });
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
    for (unsigned a = 0; a < kAbilityCount; ++a) {
        bool done = false;
        for (Ability f : first) done |= static_cast<Ability>(a) == f;
        if (!done) place(static_cast<Ability>(a));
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
    PlaceMasterSword(vals, seed, out);
    AddWeapons(vals, seed, out);
}

}  // namespace Rando
