#pragma once
#include "rando/run_state.hpp"
using namespace Rando;

// Plays a world: Link picks up every ability he can get to, over and over. Written apart from generate.hpp's
// own rule (which looks for loops), so that one checks the other. -> the abilities he can't get, and bit 31 if he
// can't leave the Great Plateau. closed: regions he never goes to, a bit each.
static uint32_t Play(const Run& r, uint32_t closed = 0) {
    const Entrances::Map doors = Entrances::Build(r.values, r.seed);
    const uint32_t locks = (uint32_t)r.values[Id::LinkAbilities];
    uint32_t have = ~locks;
    // He starts with something if everything is locked.
    const bool all = locks == 0xFFFFBu, extreme = all && r.values[Id::AbilityStart] == 1;
    if (extreme) have |= 1u << (int)Ability::Sprint | 1u << (int)Ability::Crouch;
    else if (all) have |= 1u << (int)Ability::Climb;
    bool left = false;
    have &= ~(15u << NeedsTable::kFirstRune);
    auto can = [&](uint32_t need) {
        return !(need & NeedsTable::kHit && !((have >> (int)Ability::Weapon | have >> (int)Ability::Bow) & 1)) && !(need & ~NeedsTable::kHit & ~have);
    };
    auto has = [&](Ability a) { return (have >> (int)a & 1) != 0; };
    auto enter = [&](unsigned s) {
        const unsigned g = doors.from[s];
        return ((g != 9 && g != 65) || has(Ability::Eat)) && can(NeedsTable::kGate[g]) && can(NeedsTable::kInside[s]);
    };
    // What a chest on the Great Plateau takes, wherever its shrine is.
    auto reach = [&](const Entry& c) {
        if (c.shrine != kNoShrine) return enter(c.shrine);
        if (c.flags & kNeedsArmor) return has(Ability::Armor);
        if (!(c.flags & kParaglider)) return true;
        for (const auto& p : NeedsTable::kPlateauChests)
            if (p.hash == c.hash && !can(p.need)) return false;
        return (c.flags & (kWarm | kFirst)) != 0 || has(Ability::Eat);
    };
    for (bool more = true; more;) {
        more = false;
        if (has(Ability::Climb))
            for (unsigned k = 0; k < 4; k++)
                if (!(have >> (NeedsTable::kFirstRune + k) & 1) && enter(NeedsTable::kRuneShrine[k])) {
                    have |= 1u << (NeedsTable::kFirstRune + k);
                    more = true;
                }
        for (unsigned i = 0; i < kChestCount; i++) {
            const uint16_t it = r.placement.item[i];
            if (!IsAbility(it) || has((Ability)(it - kFirstAbility))) continue;
            const Entry& c = kChests[i];
            // Still in the Shrine of Resurrection; or out of it by a clip, and can only walk to these two.
            if (!(c.flags & kFirst) && !has(Ability::Climb) && !(extreme && (c.hash == 946822747u || c.hash == 1313140003u))) continue;
            if (!(c.flags & kParaglider) && !left) continue;              // still on the Great Plateau
            if (c.flags & kDlc || !reach(c) || (closed >> ChestRegion(i, doors) & 1)) continue;
            have |= 1u << (it - kFirstAbility);
            more = true;
        }
        if (!left && has(Ability::Climb) && has(Ability::Talk)) {
            bool all = has(Ability::Climb);
            for (unsigned s : {9u, 38u, 41u, 65u}) all = all && enter(s);
            if (r.placement.paragliderChest >= 0) all = all && reach(kChests[r.placement.paragliderChest]);
            if (all) left = more = true;
        }
    }
    return ~have | (left ? 0u : 1u << 31);
}
