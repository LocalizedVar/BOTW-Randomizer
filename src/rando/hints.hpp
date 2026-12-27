#pragma once
// What can be hinted at, what it costs, and the answers.
//
// Hints are about things there is only one of: the items in kItems, every shrine
// and every Divine Beast. Each has up to two hints: the region, and the exact
// spot. Of a region there is one hint: whether Link needs anything there
// (route.hpp). The answers follow shuffled entrances: "where a shrine is" always
// means the entrance that leads to it now.
//
// TO ADD AN ITEM: append it to kItems (never reorder: saves count by position).
// TO ADD A CURRENCY: append a choice to hint_currency (settings.hpp), and its name
// and actor below. Anything that stacks in the inventory works.
//
// No game access here: hint_menu.hpp shows this, hint_host.hpp runs it in the
// game, tests/hint_test.cpp checks it.
#include <cstdint>
#include "chest_places.hpp"
#include "entrances.hpp"
#include "run_state.hpp"

namespace Rando::Hints {

inline constexpr unsigned kFirstBeast = kMonkCount, kFirstItem = 128, kFirstRegion = 192;
inline constexpr bool IsRegion(unsigned target) { return target >= kFirstRegion; }

struct Item { uint16_t item; bool region; };     // region: has a region hint
inline constexpr Item kItems[] = {
    {kParagliderItem, false},                    // always on the Great Plateau
    {kSpecials[3], true}, {kSpecials[4], true}, {kSpecials[5], true}, {kSpecials[6], true},   // Revali, Mipha, Daruk, Urbosa
    // Link's abilities. Climbing and Talking are always on the Great Plateau.
    {AbilityItem(Ability::Climb), false}, {AbilityItem(Ability::Talk), false}, {AbilityItem(Ability::Jump), true},
    {AbilityItem(Ability::Sprint), true}, {AbilityItem(Ability::Crouch), true}, {AbilityItem(Ability::Whistle), true},
    {AbilityItem(Ability::Parry), true}, {AbilityItem(Ability::Flurry), true}, {AbilityItem(Ability::Throw), true},
    {AbilityItem(Ability::Bow), true}, {AbilityItem(Ability::Travel), true},
    {AbilityItem(Ability::Ride), true}, {AbilityItem(Ability::Swim), true}, {AbilityItem(Ability::Bullet), true}, {AbilityItem(Ability::Charge), true},
    // Eating is on the Great Plateau, too.
    {AbilityItem(Ability::Shield), true}, {AbilityItem(Ability::Weapon), true}, {AbilityItem(Ability::Eat), false},
    {AbilityItem(Ability::Armor), true}, {AbilityItem(Ability::Cook), true},
    {kMasterSword, true},
};
inline constexpr unsigned kItemHints = sizeof(kItems) / sizeof(kItems[0]);
static_assert(kFirstItem + kItemHints <= HintBook::kTargets);
static_assert(Entrances::kGateCount <= kFirstItem);

// The page can say something: hints to buy, or at least in which regions what Link needs can be.
inline bool HasPage(const Values& v) { return v[Id::HintCurrency] != Val::HintsOff || v[Id::NeededRegions] != Val::RegionsAll; }
inline bool On(const Values& v) { return v[Id::HintCurrency] != Val::HintsOff; }
inline constexpr const char* CurrencyName(int currency, bool one) {
    switch (currency) {
        case Val::HintsSeeds: return one ? "Korok Seed" : "Korok Seeds";
        case Val::HintsStars: return one ? "Star Fragment" : "Star Fragments";
        case Val::HintsShards: return one ? "Gossip Shard" : "Gossip Shards";
        default: return "";
    }
}

// The actor to count and take away.
inline constexpr const char* CurrencyItem(int currency) {
    switch (currency) {
        case Val::HintsSeeds: return kItemNames[kSeedItem];
        case Val::HintsStars: return "Item_Ore_J";
        case Val::HintsShards: return kItemNames[kHintItem];
        default: return nullptr;
    }
}

enum class Kind : uint8_t { Region, Exact };

inline int Price(const Values& v, unsigned target, Kind k) {
    const bool exact = k == Kind::Exact;
    if (IsRegion(target)) return v[Id::HintRegionCheck];
    if (target >= kFirstItem) return v[exact ? Id::HintItemExact : Id::HintItemRegion];
    if (target >= kFirstBeast) return v[exact ? Id::HintBeastExact : Id::HintBeastRegion];
    return v[exact ? Id::HintShrineExact : Id::HintShrineRegion];
}
inline bool Sold(unsigned target, Kind k) {
    if (IsRegion(target)) return k == Kind::Region;
    return k == Kind::Exact || target < kFirstItem || kItems[target - kFirstItem].region;
}
// The exact spot gives the region away, too.
inline bool Known(const HintBook& b, unsigned target, Kind k) {
    if (IsRegion(target)) return k == Kind::Region && (b.checked >> (target - kFirstRegion) & 1);
    return HintBook::Has(b.exact, target) || (k == Kind::Region && HintBook::Has(b.region, target));
}
inline void Buy(HintBook& b, unsigned target, Kind k, int price) {
    if (IsRegion(target)) b.checked |= 1u << (target - kFirstRegion);
    else HintBook::Set(k == Kind::Exact ? b.exact : b.region, target);
    b.spent += static_cast<uint32_t>(price > 0 ? price : 0);
}

// Only what the settings hide is worth a hint.
inline bool Hidden(const Run& r, unsigned item) {
    if (const uint16_t it = kItems[item].item; IsAbility(it)) {
        const Ability a = static_cast<Ability>(it - kFirstAbility);
        return IsAbilityIn(r.values[Id::LinkAbilities], a, r.logic) && !IsStartAbility(r.values, a, r.logic);
    }
    if (kItems[item].item == kMasterSword) return r.values[Id::MasterSword] == Val::SwordChest;
    return kItems[item].item == kParagliderItem ? r.placement.paragliderChest >= 0 : (r.values[Id::Progression] & Val::FromBeasts) != 0;
}

// Where an item is: a chest or one of placement.hpp's spots.
struct Where {
    enum Type : uint8_t { Nowhere, Chest, ShrineChest, Monk, Statue, Champion, BeastHeart, BeastChest, Korok, Quest } type;
    uint16_t index;             // Chest types: row of ChestPlaces::kRows; Statue, Champion, BeastHeart, Korok, Quest: counted from 0
    int8_t inside;              // the shrine or beast it is in, as entrances.hpp counts; -1: none
};
inline const char* From(Where::Type type) {
    static constexpr const char* kFrom[] = {"Old Man", "Chest", "Chest", "Monk", "Goddess Statue", "Champion", "Heart Container", "Chest", "Korok", "Side Quest"};
    return kFrom[type];
}
inline Where FindItem(const Run& r, unsigned item) {
    const uint16_t want = kItems[item].item;
    const Placement& p = r.placement;
    auto in = [](int n) { return static_cast<int8_t>(n); };
    for (unsigned s = 0; s < kSpotCount; ++s) {
        if ((p.spot[s] < kItemCount ? p.spot[s] : SpotVanilla(s)) != want) continue;
        if (s < kFirstStatue) return {Where::Monk, static_cast<uint16_t>(s), in(static_cast<int>(s))};
        if (s < kFirstChampion) return {Where::Statue, static_cast<uint16_t>(s - kFirstStatue), -1};
        if (s < kFirstHeart) return {Where::Champion, static_cast<uint16_t>(s - kFirstChampion), in(static_cast<int>(kMonkCount + s - kFirstChampion))};
        if (IsQuest(s)) return {Where::Quest, static_cast<uint16_t>(s - kFirstQuest), -1};
        if (IsDlcSpot(s)) break;                             // never one of these items (FreeChampionAbilities)
        if (s < kFirstKorok) return {Where::BeastHeart, static_cast<uint16_t>(s - kFirstHeart), in(static_cast<int>(kMonkCount + s - kFirstHeart))};
        return {Where::Korok, static_cast<uint16_t>(s - kFirstKorok), -1};
    }
    for (unsigned i = 0; i < ChestPlaces::kRowCount; ++i) {
        const ChestPlaces::Row& row = ChestPlaces::kRows[i];
        if (p.item[row.chest] != want) continue;
        const uint16_t f = kChests[row.chest].flags;
        const uint16_t at = static_cast<uint16_t>(i);
        if (!(f & (kShrine | kBeast))) return {Where::Chest, at, -1};
        return {f & kShrine ? Where::ShrineChest : Where::BeastChest, at, in(Entrances::FromMapName(ChestPlaces::kPlaceLabels[row.place]))};
    }
    return {Where::Nowhere, 0, -1};
}

struct Spot { uint8_t region; float at[3]; };
// Outside an entrance, where fast travel puts Link.
inline Spot GateSpot(unsigned gate) {
    if (Entrances::IsBeast(gate)) {
        const EntranceTable::Gate& g = EntranceTable::kBeastGates[gate - kMonkCount];
        return {g.region, {g.x, g.y, g.z}};
    }
    const ChestPlaces::Shrine& s = ChestPlaces::kShrines[gate];
    return {s.region, {s.x, s.y, s.z}};
}

struct Answer {
    Where where;                // items only
    int gate;                   // the entrance to take, -1: none
    bool star;                  // `spot` says where on the map
    Spot spot;
};
// `cleared`: Divine Beasts, one bit each (Entrances::Map).
inline Answer Ask(const Run& r, const Entrances::Map& gates, unsigned cleared, unsigned target) {
    Answer a{{Where::Nowhere, 0, -1}, -1, false, {}};
    int inside = static_cast<int>(target);
    if (target >= kFirstItem) {
        a.where = FindItem(r, target - kFirstItem);
        inside = a.where.inside;
        if (a.where.type == Where::Chest) {
            const ChestPlaces::Row& c = ChestPlaces::kRows[a.where.index];
            a.spot = {static_cast<uint8_t>(c.region), {static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)}};
            a.star = true;
        } else if (a.where.type == Where::Korok) {
            const KorokTable::Korok& k = KorokTable::kKoroks[a.where.index];
            a.spot = {static_cast<uint8_t>(k.region), {static_cast<float>(k.x), static_cast<float>(k.y), static_cast<float>(k.z)}};
            a.star = true;
        }
    }
    if (inside >= 0) {
        a.gate = static_cast<int>(gates.Out(static_cast<unsigned>(inside), cleared));
        a.spot = GateSpot(static_cast<unsigned>(a.gate));
        a.star = true;
    }
    return a;
}

}  // namespace Rando::Hints
