#pragma once
// What the way to each Divine Beast takes: its quest, until it can be entered. By hand, unlike needs_table.hpp.
//
// Used by the panel in the corner (tracker.hpp) and the route in the spoiler log (route.hpp). It never decides where anything is.
#include <cstdint>
#include "generate.hpp"

namespace Rando::BeastQuests {

inline constexpr uint32_t kFight = Bit(Ability::Weapon) | Bit(Ability::Bow);
inline constexpr uint32_t kWarmth = Bit(Ability::Armor) | Bit(Ability::Eat);     // against heat, too: elixirs

// One ability of each group. 0: no more groups.
inline constexpr uint32_t kQuest[kBeastCount][5] = {
    {Bit(Ability::Talk), Bit(Ability::Bow), kWarmth, 0, 0},    // Medoh: Teba, his targets and the cannons, the cold up there
    {Bit(Ability::Talk), Bit(Ability::Ride), Bit(Ability::Bow), Bit(Ability::Swim),
     Bit(Ability::Armor)},                                              // Ruta: on Sidon's back, shock arrows, up its waterfalls in Zora armor
    {Bit(Ability::Talk), Bit(Ability::Whistle), kWarmth, kFight, 0},    // Rudania: Yunobo goes and stops by whistle, the heat, monsters at the bridge
    {Bit(Ability::Talk), Bit(Ability::Armor), Bit(Ability::Ride), Bit(Ability::Shield),
     Bit(Ability::Bow)},    // Naboris: dressed for Gerudo Town, on a sand seal with a shield, bomb arrows
};

}  // namespace Rando::BeastQuests
