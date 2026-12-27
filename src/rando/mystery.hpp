#pragma once
// The setting `mystery`: the seed rolls the settings of a run, and nobody is told until it is over (summary.hpp).
//
// The rolled values are kept in the save like any others. The rules are weighted so that most runs have something to look for, and none is out of
// reach: a start without climbing (Extreme) takes a trick and is never rolled. A CHANGE HERE GIVES OTHER SETTINGS FOR THE SAME SEED: raise
// kLogicVersion then. No game access here; tests/data_test.cpp plays some.
#include <cstdint>
#include "own_items.hpp"
#include "placement.hpp"
#include "settings.hpp"

namespace Rando {

// Each setting from its own numbers, so that a new one leaves the others as they are.
inline int32_t RollSetting(Id id, uint64_t seed) {
    const SettingInfo& s = Info(id);
    SplitMix64 rng = Stream(seed, Str<48>().Add("mystery/").Add(s.key).s);
    const auto one = [&](unsigned in) { return rng.Below(in) == 0; };
    const auto some = [&](int32_t of) { return static_cast<int32_t>(rng.Next()) & of; };
    switch (id) {
        case Id::Chests: return one(3) ? Val::ChestsRandom : Val::ChestsShuffled;
        case Id::Progression: return one(2) ? Val::FromAll : some(Val::FromAll) | Val::FromShrines | Val::FromBeasts;
        case Id::World: return one(4) ? Val::WorldVanilla : one(2) ? Val::WorldSameKind : Val::WorldAnything;
        case Id::EnemySpawns: return static_cast<int32_t>(rng.Below(5));
        case Id::Shops: case Id::EnemyWeapons: case Id::EnemyDrops: return !one(4);
        case Id::ShrineEntrances: case Id::BeastEntrances: case Id::MasterSword: case Id::RandomStats: case Id::FoodEffects:
        case Id::ArmorEffects: return one(2);
        case Id::OldMan: return static_cast<int32_t>(rng.Below(4));
        case Id::LinkAbilities: return one(4) ? 0 : one(3) ? Val::AbilitiesAll : some(Val::AbilitiesAll);
        case Id::WinConditions: {                          // two steps: which side of an & is worked out first is up to the compiler
            const int32_t win = some(Val::WinAll);
            return win & (one(2) ? Val::WinAll : ~Val::WinMemories);
        }
        case Id::RunLength: return one(2) ? Val::LengthNormal : one(2) ? Val::LengthShort : Val::LengthLong;
        case Id::NeededRegions: return one(2) ? Val::RegionsAll : 1 + static_cast<int32_t>(rng.Below(3));
        case Id::Hearts: case Id::InventorySlots: return one(6);
        case Id::StatsCustom: { constexpr int32_t kMost[] = {5, 10, 20, 40}; return kMost[rng.Below(4)]; }
        default: return s.def;                             // the prices of hints, and so on
    }
}
inline void RollSettings(Values& v, uint64_t seed) {
    if (!v[Id::Mystery]) return;
    for (unsigned i = 0; i < kSettingCount; ++i) if (IsRolled(i)) v.v[i] = RollSetting(static_cast<Id>(i), seed);
}

}  // namespace Rando
