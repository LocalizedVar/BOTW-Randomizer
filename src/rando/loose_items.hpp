#pragma once
// Seed + settings -> what lies where a loose weapon, arrow, ore or food item
// lay in the original game, and what grows where. Like enemies.hpp: no game access, nothing rolled in
// game, nothing stored. The same spot gives the same answer every time, so it
// comes back unchanged after a blood moon, a reload or a restart.
//
// These can all be picked up again and again, so nothing you need to progress
// is ever among them: only things that exist as an object.
//
// Changing anything here (or the order of kGear or kDrops) changes worlds
// already being played. Bump kLogicVersion and keep the old rules for runs with
// an older `logic`.
#include <cstdint>
#include "enemies.hpp"
#include "loose_table.hpp"

namespace Rando::Loose {

using namespace LooseTable;

// A thing: an index in kGear, or kGearCount + an index in EnemyTable::kDrops.
inline constexpr unsigned kThingCount = kGearCount + EnemyTable::kDropCount;
inline const char* ThingName(unsigned t) { return t < kGearCount ? kGear[t].name : EnemyTable::kDrops[t - kGearCount].name; }

// The patch that something growing belongs to.
inline const Spot* FindPatch(uint32_t hash) {
    unsigned lo = 0, hi = kMemberCount;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        if (kMembers[mid].hash < hash) lo = mid + 1; else hi = mid;
    }
    return lo < kMemberCount && kMembers[lo].hash == hash ? &kPatches[kMembers[lo].patch] : nullptr;
}
inline const Spot* FindSpot(uint32_t hash) {
    unsigned lo = 0, hi = LooseTable::kSpotCount;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        if (kSpots[mid].hash < hash) lo = mid + 1; else hi = mid;
    }
    return lo < LooseTable::kSpotCount && kSpots[lo].hash == hash ? &kSpots[lo] : nullptr;
}

inline unsigned AnyGear(SplitMix64& rng, unsigned kind, bool hot, bool all) {      // all: also what only came with logic 14
    auto fits = [&](const Gear& g) { return g.given && (all || g.given == 1) && g.kind == kind && (!hot || g.hot); };
    unsigned n = 0;
    for (const Gear& g : kGear) n += fits(g);
    unsigned k = n ? rng.Below(n) : 0;
    for (unsigned i = 0; n && i < kGearCount; ++i) if (fits(kGear[i]) && k-- == 0) return i;
    return kGearCount;
}
inline bool Grows(const char* n) {
    return StartsWith(n, "Item_Fruit_") || StartsWith(n, "Item_Mushroom") || StartsWith(n, "Item_PlantGet_");
}
template <typename F> unsigned AnyDrop(SplitMix64& rng, F fits) {
    auto weight = [&](const EnemyTable::Drop& d) -> unsigned { return fits(d.name) ? d.weight : 0; };
    unsigned total = 0;
    for (const auto& d : EnemyTable::kDrops) total += weight(d);
    unsigned w = rng.Below(total), i = 0;
    while (w >= weight(EnemyTable::kDrops[i])) w -= weight(EnemyTable::kDrops[i++]);
    return kGearCount + i;
}
inline unsigned AnyStuff(SplitMix64& rng, bool hot) {       // food roasts near Death Mountain; ores don't
    return AnyDrop(rng, [&](const char* n) { return !hot || StartsWith(n, "Item_Ore_"); });
}

// The two plants that grow on cliffs (kGear has them under the name you pick up).
inline bool OnCliff(const Spot& s) { return Eq(kGear[s.was].name, "Item_MushroomGet_D") || Eq(kGear[s.was].name, "Item_PlantGet_O"); }
// A weapon is a lot more work for the game than an apple, so an orchard of a
// hundred never becomes a hundred claymores. 98% of the patches are smaller.
inline constexpr unsigned kMaxWildWeapons = 12;

// What a patch grows now.
inline int PickWild(const Values& v, uint64_t seed, const Spot& s) {
    const int mode = v[Id::WildItems];
    const bool hot = (s.flags & kHot) != 0, all = v[Id::AllWeapons] != 0;
    if (mode == Val::WildVanilla || (hot && mode == Val::WildSameKind)) return -1;
    SplitMix64 rng = Enemies::Roll(seed, "loose/wild", s.hash);
    if (mode == Val::WildAnything) {
        const unsigned r = rng.Below(100);
        if (r < 30 && s.count <= kMaxWildWeapons) return static_cast<int>(AnyGear(rng, rng.Below(kArrows), hot, all));
        if (r >= 30 && r < 40 && s.count <= kMaxWildWeapons && !hot) return static_cast<int>(AnyGear(rng, kArrows, false, all));
    }
    return static_cast<int>(mode == Val::WildSameKind ? AnyDrop(rng, Grows) : AnyStuff(rng, hot));
}

// What lies there now, as a thing; -1: what always did.
inline int Pick(const Values& v, uint64_t seed, const Spot& s) {
    if (s.flags & kWild) return PickWild(v, seed, s);
    const int mode = v[Id::LooseItems];
    if (mode == Val::LooseVanilla) return -1;
    const unsigned was = kGear[s.was].kind;
    const bool hot = (s.flags & kHot) != 0, same = mode == Val::LooseSameKind || (s.flags & kSameKind);
    SplitMix64 rng = Enemies::Roll(seed, "loose/item", s.hash);
    unsigned kind = was == kSmall ? kArrows : was;
    if (!same) {
        // Single arrows lie around in tens: never a heap of ten weapons.
        const unsigned r = rng.Below(100), weapons = was == kSmall ? 0 : 55, arrows = weapons + (was == kSmall ? 25 : 12);
        kind = r < weapons ? rng.Below(kArrows) : r < arrows ? kArrows : kStuff;
    }
    if (kind == kArrows && hot) {                           // bomb arrows would blow up
        if (same) return -1;
        kind = kStuff;
    }
    return static_cast<int>(kind == kStuff ? AnyStuff(rng, hot) : AnyGear(rng, kind, hot, v[Id::AllWeapons] != 0));
}
inline unsigned Now(const Values& v, uint64_t seed, const Spot& s) {
    const int t = Pick(v, seed, s);
    return t < 0 ? s.was : static_cast<unsigned>(t);
}
// The map can fix a thing in place: an axe in a stump, an arrow in a wall.
// Something of another kind would hang in the air there, so it has to fall.
// Ores and food stay where the map put them, whatever they are now.
inline bool Falls(const Values& v, uint64_t seed, const Spot& s) {
    const int t = Pick(v, seed, s);
    const unsigned was = kGear[s.was].kind, now = t < 0 ? was : t < static_cast<int>(kGearCount) ? kGear[t].kind : kStuff;
    return was != kStuff && now != was;
}
// A weapon isn't pinned like a plant. In a tree it hangs from the fruit's own
// link. On a cliff it has to be pinned or it drops out of reach. On the ground
// it starts a little higher: a plant's roots are in the soil, and a weapon
// starting there could fall through.
enum class Wield : uint8_t { No, Hang, Pin, Lift };
inline Wield WildWeapon(const Values& v, uint64_t seed, const Spot& s) {
    const int t = s.flags & kWild ? PickWild(v, seed, s) : -1;
    if (t < 0 || t >= static_cast<int>(kGearCount) || kGear[t].kind >= kArrows) return Wield::No;
    return s.flags & kHangs ? Wield::Hang : OnCliff(s) ? Wield::Pin : Wield::Lift;
}

}  // namespace Rando::Loose
