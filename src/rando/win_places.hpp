#pragma once
// Where the run begins, where it ends, and what has to be done in between (setting win_conditions).
#include "placement.hpp"

namespace Rando::Win {

inline constexpr float kSanctum[3] = {-254, 297, -1061};   // Ganon waits here
// In front of the Shrine of Resurrection, where the game's own map point StartPoint_Start is.
inline constexpr float kOutside[3] = {-1102.17f, 235.49f, 1880.04f};

inline constexpr unsigned kConditions = 4;
struct Condition { int bit; const char* name; int need; };
inline constexpr Condition kList[kConditions] = {
    {Val::WinBeasts, "Divine Beasts", static_cast<int>(kBeastCount)},
    {Val::WinChampions, "Champion Abilities", static_cast<int>(kBeastCount)},
    {Val::WinMemories, "Memories", 13},
    {Val::WinSword, "Master Sword", 1},
};
// A short run asks for half of them.
inline int HowMany(const Values& v, unsigned i) { return v[Id::RunLength] == Val::LengthShort && kList[i].need > 1 ? kList[i].need / 2 : kList[i].need; }
inline bool Needs(const Values& v, unsigned i) { return (v[Id::WinConditions] & kList[i].bit) != 0; }

}  // namespace Rando::Win
