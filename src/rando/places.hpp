#pragma once
// Every place that holds something, by one number, and the flag the game sets once it is taken. For the debug menu.
//
// The numbers: rows of ChestPlaces::kRows, then spots (placement.hpp), then the Old Man, then loose items (Loose::kSpots), then what grows
// (Loose::kPatches).
#include <cstdint>
#include "chest_places.hpp"
#include "entrances.hpp"
#include "flag_table.hpp"
#include "loose_items.hpp"
#include "placement.hpp"
#include "quest_table.hpp"

namespace Rando::Places {

inline constexpr unsigned kOldMan = kChestCount + kSpotCount, kFirstLoose = kOldMan + 1, kFirstWild = kFirstLoose + Loose::kSpotCount,
                          kCount = kFirstWild + Loose::kPatchCount;
static_assert(sizeof(FlagTable::kChest) == kChestCount && sizeof(FlagTable::kKorok) == KorokTable::kKorokCount && sizeof(FlagTable::kLoose) == Loose::kSpotCount);

inline constexpr const char* kOldManFlag = "FindDungeon_Finish";       // his quest is over: the Great Plateau can be left

// Empty: the game keeps none. For Goddess Statues it counts the trades. What grows is many plants in one, and comes back.
inline Str<80> Flag(unsigned place) {
    Str<80> s;
    const auto name = [&](uint8_t before, uint32_t hash) { if (before != 255) s.Add(FlagTable::kBefore[before]).Ch('_').Num(hash); };
    if (place < kChestCount) {
        const unsigned c = ChestPlaces::kRows[place].chest;
        name(FlagTable::kChest[c], kChests[c].hash);
    } else if (place < kOldMan) {
        const unsigned spot = place - kChestCount;
        if (MonkShrine(spot) >= 0) s.Add(Entrances::Numbered("Clear_Dungeon", static_cast<unsigned>(MonkShrine(spot))).s);
        else if (IsQuest(spot)) {                          // Ballad_Rito: the flag is called BalladOfHeroRito_Finish
            const char* key = QuestTable::kQuests[spot - kFirstQuest].key;
            if (StartsWith(key, "Ballad_")) s.Add("BalladOfHero").Add(key + 7); else s.Add(key);
            s.Add("_Finish");
        } else if (IsKorok(spot)) name(FlagTable::kKorok[spot - kFirstKorok], KorokTable::kKoroks[spot - kFirstKorok].hash);
        else if (spot >= kFirstChampion) s.Add("Clear_").Add(EntranceTable::kBeastMaps[(spot - kFirstChampion) % kBeastCount]);
    } else if (place == kOldMan) s.Add(kOldManFlag);
    else if (place < kFirstWild) name(FlagTable::kLoose[place - kFirstLoose], Loose::kSpots[place - kFirstLoose].hash);
    return s;
}

}  // namespace Rando::Places
