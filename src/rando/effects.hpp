#pragma once
// What food and armor do (settings food_effects and armor_effects): the effects of the original game change places.
//
//   Food    each ingredient gets the effect of another one, with its strength and time. All that is made of it follows.
//   Armor   each piece gets the effect of another one, and keeps it when it is upgraded.
//
// What protects from cold, heat and fire stays where it is (effect_table.hpp), so nothing here changes what the logic says. The extra of a whole
// set stays, too, and so does what only one piece can do, such as going up waterfalls.
//
// No game access here: effect_hooks.hpp puts it into the game, tests/data_test.cpp checks it.
#include <cstdint>
#include "effect_table.hpp"
#include "placement.hpp"

namespace Rando::Effects {

using namespace EffectTable;

struct Table {
    uint8_t food[kFoodCount];                              // whose effect each one has: a row of kFoods
    uint8_t piece[kPieceCount];                            // the same in kPieces
};

// Extra hearts and stamina need no time. The others do, and some ingredients have no room for one.
inline constexpr bool NeedsTime(Effect e) { return e != LifeMaxUp && e != GutsRecover && e != ExGutsMaxUp; }

inline Table Build(const Values& v, uint64_t seed) {
    Table t;
    for (unsigned i = 0; i < kFoodCount; ++i) t.food[i] = static_cast<uint8_t>(i);
    for (unsigned i = 0; i < kPieceCount; ++i) t.piece[i] = static_cast<uint8_t>(i);
    const auto change = [](uint8_t& a, uint8_t& b) { const uint8_t was = a; a = b; b = was; };
    if (v[Id::FoodEffects]) {
        SplitMix64 rng = Stream(seed, "effects/food");
        for (unsigned i = kFoodCount - 1; i; --i) change(t.food[i], t.food[rng.Below(i + 1)]);
        for (unsigned i = 0; i < kFoodCount; ++i) {        // there are more effects without time than there are ingredients without room
            if (kFoods[i].time || !NeedsTime(kFoods[t.food[i]].effect)) continue;
            unsigned k;
            do k = rng.Below(kFoodCount); while (!kFoods[k].time || NeedsTime(kFoods[t.food[k]].effect));
            change(t.food[i], t.food[k]);
        }
    }
    if (v[Id::ArmorEffects]) {
        SplitMix64 rng = Stream(seed, "effects/armor");
        for (unsigned i = kPieceCount - 1; i; --i) change(t.piece[i], t.piece[rng.Below(i + 1)]);
    }
    return t;
}

// Which piece an actor is, -1: none that takes part.
inline int PieceOf(const char* name) {
    if (!name || !StartsWith(name, "Armor_")) return -1;
    unsigned low = 0, high = kWornCount;
    while (low < high) {
        const unsigned at = (low + high) / 2;
        const int order = strcmp(kWorn[at].name, name);
        if (!order) return kWorn[at].piece;
        if (order < 0) low = at + 1; else high = at;
    }
    return -1;
}

}  // namespace Rando::Effects
