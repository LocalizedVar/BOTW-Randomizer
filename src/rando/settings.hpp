#pragma once
// Every randomizer and quality-of-life setting, as data.
//
// TO ADD A SETTING: add an Id, add one row to kSettings (same order), and read
// it with Active(Id::Yours) in the feature. The menu, descriptions, section
// keywords, presets and saves all pick it up from the row.
//
// Rules that keep old saves and presets working:
//   - `key` identifies the setting in files. Never rename or reuse one.
//   - Append new choices; never reorder existing ones.
//   - `vanilla` is the value that means "the game's own behaviour". A save or
//     preset made before the setting existed gets this, never the new default,
//     so updating the mod can't change a run already in progress.
//   - Settings that were merged or renamed are translated by SettingsReader.
#include <cstdint>
#include <initializer_list>
#include "text_util.hpp"

namespace Rando {

enum class Section : uint8_t { Randomization, Enemies, Logic, Hints, Challenge, Story, Tracker, Debug, Count, Hidden = Count };

// wordId feeds the section's keywords: never change or reuse one. 7 was Win Conditions.
struct SectionInfo { const char* title; const char* help; uint8_t wordId; };
inline constexpr SectionInfo kSections[] = {
    {"Randomization", "What gets shuffled.", 0},
    {"Enemies", "Who you meet, what they carry and what they drop.", 4},
    {"Progression & Logic", "Where key items are, and what it takes to win.", 1},
    {"Hints", "L and Down on the D-Pad open the Hints page while playing.", 6},
    {"Challenges", "Harder ways to play.", 5},
    {"Quality of Life", "How fast the story parts go by.", 2},
    {"On-Screen Tracker", "A panel in the top right corner while you play.", 8},
    {"Debug", "Helpers for testing and practice.", 3},
};
inline constexpr unsigned kSectionCount = static_cast<unsigned>(Section::Count);
static_assert(sizeof(kSections) / sizeof(kSections[0]) == kSectionCount);

enum class Id : uint8_t {
    Chests, Progression, World, Shops, FoodEffects, ArmorEffects, ShrineEntrances, BeastEntrances, Dlc,
    EnemySpawns, EnemyWeapons, EnemyDrops,
    OldMan, MasterSword, LinkAbilities, AbilityStart, WinConditions, RunLength, NeededRegions,
    HintCurrency, HintItemRegion, HintItemExact, HintShrineRegion, HintShrineExact, HintBeastRegion, HintBeastExact, HintRegionCheck,
    Hearts, InventorySlots, Permadeath, RandomStats, StatsDeviation, StatsCustom, Mystery,
    Cutscenes, InstantText, TextAdvance,
    Timer, BeastTracker, PlateauTracker, GanonTracker,
    PositionHud, MarkerWarp,
    LooseItems, WildItems, BeastGates, SlotItems, AllWeapons, AllEnemies,   // not in the menu: see Derive
    Count
};
inline constexpr unsigned kSettingCount = static_cast<unsigned>(Id::Count);

// Values, by name, for the code that reads them.
namespace Val {
enum { ChestsVanilla, ChestsShuffled, ChestsRandom };
enum { WorldVanilla, WorldSameKind, WorldAnything };
enum { LooseVanilla, LooseSameKind, LooseAnything };
enum { WildVanilla, WildSameKind, WildMaterials, WildAnything };
enum { EnemiesVanilla, EnemiesShuffledTame, EnemiesShuffledExtreme, EnemiesRandomTame, EnemiesRandomWild };
enum { OldManVanilla, OldManShrine, OldManPlateau, OldManAll };
enum { HintsOff, HintsSeeds, HintsStars, HintsShards };
enum { HeartsThree, HeartsOne };
enum { ShopsVanilla, ShopsRandom };
enum { SwordVanilla, SwordChest };
enum { SlotsUsual, SlotsOne };
enum { StartSimple, StartExtreme };
enum { DeviationMax, DeviationCustom };
enum { LengthShort, LengthNormal, LengthLong };
enum { RegionsAll, RegionsEight, RegionsFive, RegionsThree };
enum { CutOff, CutOn, CutExperimental };
// Settings with flags: one bit per choice, any number of them at once.
enum { FromShrines = 1, FromStatues = 2, FromBeasts = 4, FromKoroks = 8, FromQuests = 16, FromAll = 31 };
enum { WinBeasts = 1, WinChampions = 2, WinMemories = 4, WinSword = 8, WinAll = 15 };
enum { AbilitiesAll = 0xFFFFF & ~4 };          // bits as in enum Ability (own_items.hpp); 4 is Jump, part of Climb
}  // namespace Val

struct Choice { const char* name; const char* help; };

struct SettingInfo {
    Section section;
    const char* key;
    const char* name;
    const char* help;
    const Choice* choices;      // null: a number
    int32_t min, max, step;     // choices: 0 .. count - 1, step 1; flags: max has every bit there is
    int32_t def, vanilla;
    const char* unit;           // numbers only
    Id needs;                   // only matters while `needs` isn't at its vanilla
    bool hasNeeds;              //   value; greyed out otherwise
    bool flags = false;         // choices[n] is bit n: append only, a bit is never reused
    uint8_t retired = 0;        // so many of the last choices only work in older saves: not offered any more
};

inline constexpr Choice kChestChoices[] = {
    {"Vanilla", "The usual contents."},
    {"Shuffled", "Chests trade their contents."},
    {"Random", "Every chest rolls its own item."},
};
inline constexpr Choice kProgressionChoices[] = {          // placement.hpp: RewardGroup
    {"Shrines", "The monks."},
    {"Goddess Statues", "Every trade of four Spirit Orbs."},
    {"Divine Beasts", "The Champions and the Heart Containers."},
    {"Koroks", "The hidden ones. Slot Up items take the place of Hestu."},
    {"Side Quests", "Their rewards, and the songs of the Champions' Ballad."},
};
inline constexpr Choice kWorldChoices[] = {
    {"Vanilla", "The usual items."},
    {"Same Kind", "Weapons become other weapons, food becomes other food."},
    {"Anything", "Weapons, bows, shields, arrows, ores, food and monster parts."},
};
inline constexpr Choice kShopChoices[] = {
    {"Vanilla", "The usual goods at the usual prices."},
    {"Random", "New goods at new prices. The Flamebreaker set, the Gerudo clothes and the ancient gear stay."},
};
inline constexpr Choice kFoodChoices[] = {
    {"Vanilla", "The usual effects."},
    {"Shuffled", "Each gets another one's. Dishes and elixirs follow. What helps against cold, heat and fire stays."},
};
inline constexpr Choice kArmorChoices[] = {
    {"Vanilla", "The usual effects."},
    {"Shuffled", "Each piece gets another one's, for all its levels. What helps against cold, heat and fire stays, and so does the extra of a set."},
};
inline constexpr Choice kShrineEntranceChoices[] = {
    {"Vanilla", "Every shrine is behind its own entrance."},
    {"Shuffled", "An entrance may lead to any other shrine. The four on the Great Plateau trade among themselves."},
};
inline constexpr Choice kBeastEntranceChoices[] = {
    {"Vanilla", "Every Divine Beast is behind its own entrance."},
    {"Shuffled", "Mixed in with the shrines."},
};
inline constexpr Choice kDlcChoices[] = {
    {"Off", "The DLC stays as it is, and its items don't show up elsewhere."},
    {"On", "Its chests, armor, shrines and enemies are randomized, too. Nothing you need is ever in one of its places."},
};
inline constexpr Choice kEnemyChoices[] = {
    {"Vanilla", "The usual enemies."},
    {"Shuffled Tame", "Enemies trade places with others that are about as dangerous."},
    {"Shuffled Extreme", "All enemies trade places."},
    {"Random Tame", "Every enemy becomes another that is about as dangerous."},
    {"Random Wild", "Every enemy becomes any other."},
};
inline constexpr Choice kEnemyWeaponChoices[] = {
    {"Vanilla", "The usual weapons."},
    {"Random", "Others of the same type: a sword for a sword, a bow for a bow."},
};
inline constexpr Choice kEnemyDropChoices[] = {
    {"Vanilla", "The usual drops."},
    {"Random", "Any ore, food or monster part."},
};
inline constexpr Choice kOldManChoices[] = {
    {"Vanilla", "Gives you the Paraglider."},
    {"Random Shrine Chest", "The Paraglider is in a shrine chest on the Great Plateau."},
    {"Random Plateau Chest", "The Paraglider is in a chest out on the Great Plateau."},
    {"Random All", "The Paraglider is in any chest on the Great Plateau."},
};
inline constexpr Choice kSwordChoices[] = {
    {"Vanilla", "In its pedestal in Korok Forest. Pulling it out takes 13 hearts."},
    {"Random Chest", "In a chest somewhere in Hyrule."},
};
inline constexpr Choice kAbilityChoices[] = {          // what he can't do before he has found the item
    {"Climb & Jump", "Without it: no climbing walls, cliffs and trees, no jumping."},
    {"Talk", "Without it: everyone speaks gibberish."},
    {nullptr, nullptr},
    {"Sprint", "Without it: B doesn't make Link run."},
    {"Crouch", "Without it: no sneaking."},
    {"Whistle", "Without it: horses don't come when called."},
    {"Parry", "Without it: a shield blocks, but doesn't throw attacks back."},
    {"Flurry Rush", "Without it: a perfect dodge is only a dodge."},
    {"Throw", "Without it: weapons and things Link carries can't be thrown."},
    {"Bow", "Without it: no bow can be drawn."},
    {"Fast Travel", "Without it: the map shows shrines and towers, but doesn't take Link there."},
    {"Ride", "Without it: no horses or other mounts, and Sidon won't carry Link."},
    {"Swim", "Without it: deep water pulls Link under."},
    {"Bullet Time", "Without it: time doesn't slow down for a bow in mid-air."},
    {"Charged Attack", "Without it: holding Y doesn't charge an attack."},
    {"Use Shields", "Without it: no guarding, parrying or shield surfing."},
    {"Use Weapons", "Without it: Y doesn't draw a weapon or attack."},
    {"Eat", "Without it: no eating and no elixirs."},
    {"Wear Armor", "Without it: no armor can be put on."},
    {"Cook", "Without it: cooking pots don't work. Roasting on a fire does."},
};
inline constexpr Choice kStartChoices[] = {
    {"Simple", "Link starts with Climbing & Jumping."},
    {"Extreme", "Link starts with Sprinting and Crouching, and nothing else. The way out of the first cave takes a clip. "
                "Climbing & Jumping is on the Great Plateau, where he can walk to it."},
};
inline constexpr Choice kWinChoices[] = {
    {"Divine Beasts", "Clear all four."},
    {"Champion Abilities", "Have Revali's Gale, Mipha's Grace, Daruk's Protection and Urbosa's Fury."},
    {"Memories", "Recover all 13."},
    {"Master Sword", "Have it."},
};
inline constexpr Choice kLengthChoices[] = {
    {"Short", "Two Divine Beasts, two Champion Abilities or six Memories are enough, and Link's Abilities are quick to get to."},
    {"Normal", "The usual way."},
    {"Long", "Most of Link's Abilities take others that have to be found first."},
};
inline constexpr Choice kRegionChoices[] = {               // how many: KeyRegions in generate.hpp
    {"Everywhere", "All of Hyrule."},
    {"8 Regions", "Eight regions, and the Great Plateau."},
    {"5 Regions", "Five regions, and the Great Plateau."},
    {"3 Regions", "Three regions, and the Great Plateau."},
};
inline constexpr Choice kHintCurrencyChoices[] = {
    {"No Hints", "There are no hints to buy."},
    {"Korok Seeds", "Hints cost Korok Seeds."},
    {"Star Fragments", "Hints cost Star Fragments. There are few of them, so keep the prices low."},
    {"Gossip Shards", "Hints cost Gossip Shards, an item of their own. Some of the ores, food and monster parts in chests and rewards become shards."},
};
inline constexpr Choice kHeartChoices[] = {
    {"Three Hearts", "The usual start."},
    {"One Heart", "A single heart."},
};
inline constexpr Choice kSlotChoices[] = {
    {"Usual", "Room for 8 weapons, 5 bows and 4 shields."},
    {"One of Each", "Room for one weapon, one bow and one shield."},
};
inline constexpr Choice kPermadeathChoices[] = {
    {"Off", "Dying takes you back to your last save."},
    {"On", "A Game Over ends the run, and none of its saves can be played again. Fairies and Mipha's Grace still save you."},
};
inline constexpr Choice kStatsChoices[] = {
    {"Off", "The usual stats."},
    {"On", "New attack, guard, defence and durability, for enemies too."},
};
inline constexpr Choice kDeviationChoices[] = {
    {"Max", "From 1 to 999. 9 in 10 end up at 20 or less."},
    {"Custom", "Up to as much more or less as you set below. 3 in 4 get worse."},
};
inline constexpr Choice kMysteryChoices[] = {
    {"Off", "You choose the settings."},
    {"On", "The seed chooses, and doesn't tell. Only DLC Content, Permadeath, Quality of Life and what is on the screen are up to you."},
};
inline constexpr Choice kCutsceneChoices[] = {
    {"Off", "Cutscenes play as usual."},
    {"On", "Skips every cutscene the game lets you skip."},
    {"On (Experimental)", "Also attempts to skip cutscenes that normally can't be skipped."},
};
inline constexpr Choice kInstantChoices[] = {
    {"Off", "Text is written out as usual."},
    {"On", "Text is there at once."},
};
inline constexpr Choice kAdvanceChoices[] = {
    {"Off", "Text boxes wait for you."},
    {"On", "Chats move on by themselves, unless there is a choice to make."},
};
inline constexpr Choice kOffOn[] = {{"Off", ""}, {"On", ""}};
inline constexpr Choice kWildChoices[] = {{"Vanilla", ""}, {"Same Kind", ""}, {"Ores and Food", ""}, {"Anything", ""}};

inline constexpr SettingInfo kSettings[] = {
    {Section::Randomization, "chests", "Chest Contents",
     "What is in chests.",
     kChestChoices, 0, 2, 1, Val::ChestsShuffled, Val::ChestsVanilla, "", Id::Chests, false},
    {Section::Randomization, "reward_sources", "Progression Rewards",
     "Who gives you random items instead of the usual rewards.",
     kProgressionChoices, 0, Val::FromAll, 1, Val::FromAll, 0, "", Id::Chests, false, true},
    {Section::Randomization, "world", "World Randomization",
     "Items lying around and things that grow.",
     kWorldChoices, 0, 2, 1, Val::WorldAnything, Val::WorldVanilla, "", Id::Chests, false},
    {Section::Randomization, "shops", "Shops",
     "What shops and travelling merchants sell.",
     kShopChoices, 0, 1, 1, Val::ShopsRandom, Val::ShopsVanilla, "", Id::Chests, false},
    {Section::Randomization, "food_effects", "Food Effects",
     "What ingredients do once they are cooked. The game's descriptions still tell of the usual effect.",
     kFoodChoices, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Randomization, "armor_effects", "Armor Effects",
     "What armor does for Link. The icon in the inventory is right, the description isn't.",
     kArmorChoices, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Randomization, "shrine_entrances", "Shrine Entrances",
     "Which shrine is behind each shrine entrance.",
     kShrineEntranceChoices, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Randomization, "beast_entrances", "Divine Beast Entrances",
     "Whether Divine Beasts trade entrances with the shrines.",
     kBeastEntranceChoices, 0, 1, 1, 0, 0, "", Id::ShrineEntrances, true},
    {Section::Randomization, "dlc", "DLC Content",
     "Whether the Expansion Pass takes part.",
     kDlcChoices, 0, 1, 1, 1, 0, "", Id::Chests, false},

    {Section::Enemies, "enemy_spawns", "Enemy Spawns",
     "Which enemies you meet, Guardians and the Yiga Clan included.",
     kEnemyChoices, 0, 4, 1, Val::EnemiesRandomWild, Val::EnemiesVanilla, "", Id::Chests, false},
    {Section::Enemies, "enemy_weapons", "Enemy Weapons",
     "What enemies fight with.",
     kEnemyWeaponChoices, 0, 1, 1, 1, 0, "", Id::Chests, false},
    {Section::Enemies, "enemy_drops", "Enemy Drops",
     "What a killed enemy drops.",
     kEnemyDropChoices, 0, 1, 1, 1, 0, "", Id::Chests, false},

    {Section::Logic, "old_man_completion", "Old Man's Completion",
     "What the Old Man gives you for completing the Great Plateau.",
     kOldManChoices, 0, 3, 1, Val::OldManAll, Val::OldManVanilla, "", Id::Chests, false},
    {Section::Logic, "master_sword", "Master Sword",
     "Where the Master Sword is.",
     kSwordChoices, 0, 1, 1, Val::SwordVanilla, Val::SwordVanilla, "", Id::Chests, false},
    {Section::Logic, "locked_abilities", "Link's Abilities",
     "What Link has to learn again.",
     kAbilityChoices, 0, Val::AbilitiesAll, 1, 0, 0, "", Id::Chests, false, true},
    {Section::Logic, "ability_start", "Starting Abilities",
     "What Link still knows when he wakes up. For games in which he has to learn everything again.",
     kStartChoices, 0, 1, 1, Val::StartSimple, Val::StartSimple, "", Id::LinkAbilities, true},
    {Section::Logic, "win_conditions", "Win Conditions",
     "What has to be done before Ganon can be fought.",
     kWinChoices, 0, Val::WinAll, 1, 0, 0, "", Id::Chests, false, true},
    {Section::Logic, "run_length", "Run Length",
     "How much it takes to win.",
     kLengthChoices, 0, 2, 1, Val::LengthNormal, Val::LengthNormal, "", Id::Chests, false},
    {Section::Logic, "needed_regions", "Regions with Key Items",
     "Where Link's Abilities can be, and what else he has to find to win. The Hints page says which regions. Divine Beasts and memories stay where they are.",
     kRegionChoices, 0, 3, 1, Val::RegionsAll, Val::RegionsAll, "", Id::Chests, false},

    {Section::Hints, "hint_currency", "Hint Currency",
     "What you pay for hints with.",
     kHintCurrencyChoices, 0, 3, 1, Val::HintsSeeds, Val::HintsOff, "", Id::Chests, false, false, 2},
    {Section::Hints, "hint_item_region", "Item Region",
     "Price for the region a special item is in.",
     nullptr, 0, 50, 1, 1, 1, "", Id::HintCurrency, true},
    {Section::Hints, "hint_item_exact", "Item Exact Position",
     "Price for the exact spot of a special item. Puts a star on your map.",
     nullptr, 0, 50, 1, 5, 5, "", Id::HintCurrency, true},
    {Section::Hints, "hint_shrine_region", "Shrine Entrance Region",
     "Price for the region of the entrance that leads to a shrine.",
     nullptr, 0, 50, 1, 1, 1, "", Id::HintCurrency, true},
    {Section::Hints, "hint_shrine_exact", "Shrine Entrance Position",
     "Price for the exact entrance that leads to a shrine. Puts a star on your map.",
     nullptr, 0, 50, 1, 5, 5, "", Id::HintCurrency, true},
    {Section::Hints, "hint_beast_region", "Beast Entrance Region",
     "Price for the region of the entrance that leads to a Divine Beast.",
     nullptr, 0, 50, 1, 1, 1, "", Id::HintCurrency, true},
    {Section::Hints, "hint_beast_exact", "Beast Entrance Position",
     "Price for the exact entrance that leads to a Divine Beast. Puts a star on your map.",
     nullptr, 0, 50, 1, 5, 5, "", Id::HintCurrency, true},
    {Section::Hints, "hint_region_check", "Region Check",
     "Price for whether there is anything in a region that you still need to win.",
     nullptr, 0, 50, 1, 2, 2, "", Id::HintCurrency, true},

    {Section::Challenge, "starting_hearts", "Starting Hearts",
     "How many hearts Link wakes up with.",
     kHeartChoices, 0, 1, 1, Val::HeartsThree, Val::HeartsThree, "", Id::Chests, false},
    {Section::Challenge, "inventory_slots", "Inventory Slots",
     "How many weapons, bows and shields Link has room for at the start.",
     kSlotChoices, 0, 1, 1, Val::SlotsUsual, Val::SlotsUsual, "", Id::Chests, false},
    {Section::Challenge, "permadeath", "Permadeath",
     "When Link dies, the run is over.",
     kPermadeathChoices, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Challenge, "random_stats", "Randomize Stats",
     "New stats for every weapon, bow, shield and piece of armor.",
     kStatsChoices, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Challenge, "stats_deviation", "Stats Deviation",
     "How far a stat can be from what it is in the original game.",
     kDeviationChoices, 0, 1, 1, Val::DeviationCustom, Val::DeviationMax, "", Id::RandomStats, true},
    {Section::Challenge, "stats_custom", "Custom Deviation",
     "The most a stat can go up or down.",
     nullptr, 1, 998, 1, 10, 10, "", Id::StatsDeviation, true},
    {Section::Challenge, "mystery", "Mystery",
     "Settings that nobody knows until Ganon is defeated. The same seed always rolls the same ones.",
     kMysteryChoices, 0, 1, 1, 0, 0, "", Id::Chests, false},

    {Section::Story, "cutscenes", "Skip Cutscenes",
     "Whether cutscenes play.",
     kCutsceneChoices, 0, 2, 1, Val::CutOn, Val::CutOff, "", Id::Chests, false},
    {Section::Story, "instant_text", "Instant Talking",
     "How fast characters talk.",
     kInstantChoices, 0, 1, 1, 1, 0, "", Id::Chests, false},
    {Section::Story, "text_advance", "Auto-Advance Text",
     "Whether you have to press A after every text box.",
     kAdvanceChoices, 0, 1, 1, 1, 0, "", Id::Chests, false},

    {Section::Tracker, "timer", "Timer",
     "Shows how long this run has taken.",
     kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Tracker, "track_beasts", "Divine Beast Requirements",
     "Shows which of Link's Abilities each Divine Beast takes. Gives a little away with shuffled entrances. A ? is a shrine that a quest or trial opens.",
     kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Tracker, "track_plateau", "Great Plateau Requirements",
     "Shows what is still missing to leave the Great Plateau.",
     kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Tracker, "track_ganon", "Ganon Requirements",
     "Shows how far you are with the Win Conditions.",
     kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},

    {Section::Debug, "position_hud", "Position Display",
     "Shows your map coordinates in the top left corner.",
     kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},
    {Section::Debug, "marker_warp", "Debug Menu",
     "Up on the D-Pad and A open it while playing: find any item, set Link's position, or jump to a map pin.",
     kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},

    {Section::Hidden, "loose_items", "Loose Items", "", kWildChoices, 0, 2, 1, Val::LooseVanilla, Val::LooseVanilla, "", Id::Chests, false},
    {Section::Hidden, "wild_items", "Growing Things", "", kWildChoices, 0, 3, 1, Val::WildVanilla, Val::WildVanilla, "", Id::Chests, false},
    // Not a choice but progress: the Divine Beasts whose own entrance has been used, one bit each (entrance_hooks.hpp).
    {Section::Hidden, "beast_gates", "Used Beast Entrances", "", nullptr, 0, 15, 1, 0, 0, "", Id::Chests, false},
    // Rules that came with 1.1.1. Runs from before go on without them.
    // Slots are items to find, and Hestu takes no seeds (slots.hpp).
    {Section::Hidden, "slot_items", "Slot Items", "", kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},
    // Enemies hold and the ground has every weapon there is, not only those from the original game's maps.
    {Section::Hidden, "all_weapons", "All Weapons", "", kOffOn, 0, 1, 1, 0, 0, "", Id::Chests, false},
    // Since 1.2.0: every kind of enemy, everywhere (enemies.hpp). 2, since 1.4.0: but for the Tests of Strength.
    {Section::Hidden, "all_enemies", "All Enemies", "", nullptr, 0, 2, 1, 0, 0, "", Id::Chests, false},
};
static_assert(sizeof(kSettings) / sizeof(kSettings[0]) == kSettingCount, "one row per Id, in order");

inline constexpr const SettingInfo& Info(Id id) { return kSettings[static_cast<unsigned>(id)]; }

// The last choice the menu offers.
inline constexpr int32_t Top(const SettingInfo& s) { return s.max - s.retired; }

struct Values {
    int32_t v[kSettingCount];
    int32_t& operator[](Id id) { return v[static_cast<unsigned>(id)]; }
    int32_t operator[](Id id) const { return v[static_cast<unsigned>(id)]; }
};

inline constexpr Values DefaultValues() {
    Values r{};
    for (unsigned i = 0; i < kSettingCount; ++i) r.v[i] = kSettings[i].def;
    return r;
}
inline constexpr Values VanillaValues() {
    Values r{};
    for (unsigned i = 0; i < kSettingCount; ++i) r.v[i] = kSettings[i].vanilla;
    return r;
}

inline int32_t ClampValue(unsigned i, int32_t x) {
    const SettingInfo& s = kSettings[i];
    if (s.flags) return x < 0 ? 0 : x & s.max;
    return x < s.min ? s.min : x > s.max ? s.max : x;
}

// The choices of a setting with flags, in order: which bit is row n? -1: there is no such row.
inline int FlagAt(const SettingInfo& s, int n) {
    for (int bit = 0; s.max >> bit; ++bit) if ((s.max >> bit & 1) && n-- == 0) return bit;
    return -1;
}
inline int CountFlags(int32_t v) { int n = 0; for (; v > 0; v >>= 1) n += v & 1; return n; }

// "Shuffled", "5"; of a setting with flags "Off", the only one's name, "3 of 19" or "All".
inline Str<24> ValueText(unsigned i, int32_t v) {
    const SettingInfo& s = kSettings[i];
    Str<24> t;
    if (!s.flags) return s.choices ? t.Add(s.choices[v].name) : t.Num(v).Add(s.unit);
    const int n = CountFlags(v);
    if (!n) return t.Add("Off");
    if (v == s.max) return t.Add("All");
    if (n == 1) { for (int bit = 0; v >> bit; ++bit) if (v >> bit & 1) t.Add(s.choices[bit].name); return t; }
    return t.Num(n).Add(" of ").Num(CountFlags(s.max));
}
// "Memories, Master Sword"
template <class S>
inline S& FlagNames(S& t, const SettingInfo& s, int32_t v) {
    bool any = false;
    for (int bit = 0; s.max >> bit; ++bit) {
        if (!(v & s.max & 1 << bit)) continue;
        if (any) t.Add(", ");
        t.Add(s.choices[bit].name);
        any = true;
    }
    return t;
}

// Is the DLC there, all of it? dlc.hpp asks the game before a run is made or loaded.
#if CONSOLE_BUILD
inline bool g_DlcInstalled = false;
#else
inline bool g_DlcInstalled = true;
#endif

// Is this version 1.0.0 of the game? It is without a few chests and pieces of armor that came later
// (ChestTable::kLater, kLaterItems), and there is no DLC for it. rando.hpp sets it once at the start.
inline bool g_FirstVersion = false;

// It takes more than its `needs` not being at the vanilla value: everything there has to be picked.
inline constexpr bool NeedsAll(unsigned i) { return i == static_cast<unsigned>(Id::AbilityStart); }
// Does the setting do anything right now?
inline bool IsRelevant(const Values& vals, unsigned i) {
    if (i == static_cast<unsigned>(Id::Dlc)) return g_DlcInstalled;
    if (NeedsAll(i)) return vals[kSettings[i].needs] == Info(kSettings[i].needs).max;
    for (; kSettings[i].hasNeeds; i = static_cast<unsigned>(kSettings[i].needs))
        if (vals[kSettings[i].needs] == Info(kSettings[i].needs).vanilla) return false;
    return true;
}
// The setting that keeps an irrelevant one from doing anything.
inline Id Blocker(const Values& vals, unsigned i) {
    Id by = kSettings[i].needs;
    for (; kSettings[i].hasNeeds; i = static_cast<unsigned>(kSettings[i].needs))
        if (vals[kSettings[i].needs] == Info(kSettings[i].needs).vanilla) by = kSettings[i].needs;
    return by;
}
// Does the setting `mystery` roll this one? (mystery.hpp)
inline constexpr bool IsRolled(unsigned i) {
    const Section s = kSettings[i].section;
    return s != Section::Story && s != Section::Tracker && s != Section::Debug && s != Section::Hidden && i != static_cast<unsigned>(Id::Dlc) &&
           i != static_cast<unsigned>(Id::Permadeath) && i != static_cast<unsigned>(Id::Mystery);
}
// Is it for the player to choose?
inline bool IsOpen(const Values& vals, unsigned i) { return IsRelevant(vals, i) && !(vals[Id::Mystery] && IsRolled(i)); }
// The value that counts: an irrelevant setting can't change the game, so it
// must not change the keywords either. Nor may they give away what was rolled.
inline int32_t Effective(const Values& vals, unsigned i) {
    return IsOpen(vals, i) ? vals.v[i] : kSettings[i].vanilla;
}

inline int FindSetting(uint32_t keyHash) {
    for (unsigned i = 0; i < kSettingCount; ++i)
        if (Fnv32(kSettings[i].key) == keyHash) return static_cast<int>(i);
    return -1;
}

// Up to 0.8.1 items lying around and growing things were two settings, and saves
// from then can hold any pair of them. The game code still reads those two; a
// new run gets them from World.
inline void Derive(Values& v) {
    v[Id::LooseItems] = v[Id::World];
    v[Id::WildItems] = v[Id::World] == Val::WorldAnything ? Val::WildAnything : v[Id::World];
    v[Id::BeastGates] = 0;
    // With everything where it was, there is nowhere to find them: Hestu does what he always did.
    v[Id::SlotItems] = v[Id::Chests] != Val::ChestsVanilla || (v[Id::Progression] & Val::FromKoroks);
    v[Id::AllWeapons] = 1;
    v[Id::AllEnemies] = 2;
}
// Choices that are not offered any more, in a preset or a new run: what a new player gets.
inline void Retire(Values& v) {
    for (unsigned i = 0; i < kSettingCount; ++i) if (kSettings[i].retired && v.v[i] > Top(kSettings[i])) v.v[i] = kSettings[i].def;
}

// Collects the settings of a file, and translates those that no longer exist.
class SettingsReader {
public:
    SettingsReader() { for (int32_t& o : m_Old) o = -1; }
    void Put(uint32_t keyHash, int32_t value) {
        const int s = FindSetting(keyHash);
        if (s >= 0) { m_Values.v[s] = ClampValue(static_cast<unsigned>(s), value); m_Has[s] = true; return; }
        for (unsigned i = 0; i < kOldCount; ++i) if (Fnv32(kOldKeys[i]) == keyHash) m_Old[i] = value;
    }
    Values Done() {
        Values& v = m_Values;
        if (!Has(Id::Progression))
            for (unsigned i : {unsigned{Rewards}, unsigned{Monks}, unsigned{Statues}, unsigned{Champions}, unsigned{BeastHearts}, unsigned{Koroks}})
                if (m_Old[i] > 0) v[Id::Progression] = Val::FromAll;
        if (!Has(Id::World)) {
            const int loose = v[Id::LooseItems], wild = v[Id::WildItems];
            v[Id::World] = loose > Val::LooseSameKind || wild > Val::WildSameKind ? Val::WorldAnything :
                           loose || wild ? Val::WorldSameKind : Val::WorldVanilla;
        }
        if (!Has(Id::EnemySpawns) && m_Old[Enemies] > 0) v[Id::EnemySpawns] = m_Old[Enemies] == 1 ? Val::EnemiesRandomTame : Val::EnemiesRandomWild;
        if (!Has(Id::OldMan) && m_Old[Paraglider] >= 0)
            v[Id::OldMan] = m_Old[Paraglider] == 0 ? Val::OldManAll : m_Old[Paraglider] == 1 ? Val::OldManShrine : Val::OldManVanilla;
        if (v[Id::Cutscenes] == Val::CutOn && m_Old[SkipForbidden] > 0) v[Id::Cutscenes] = Val::CutExperimental;
        if (!Has(Id::LinkAbilities) && m_Old[Abilities] > 0) v[Id::LinkAbilities] = 0x7FFF & Val::AbilitiesAll;      // those up to 0.16.0
        if (!Has(Id::WinConditions)) for (unsigned i = 0; i < 4; ++i) if (m_Old[WinBeast + i] > 0) v[Id::WinConditions] |= 1 << i;
        if (!Has(Id::InstantText) && m_Old[TextSpeed] > 0) v[Id::InstantText] = 1;
        return v;
    }

private:
    enum {
        Monks,
        Statues,
        Champions,
        BeastHearts,
        Koroks,
        Enemies,
        Paraglider,
        SkipForbidden,
        TextSpeed,
        Abilities,
        WinBeast,
        WinChampion,
        WinMemory,
        WinMaster,
        Rewards,
        kOldCount
    };
    static constexpr const char* kOldKeys[kOldCount] = {"monks",      "statues",       "champions",      "beast_hearts", "koroks",
                                                        "enemies",    "paraglider",    "skip_forbidden", "text_speed",   "link_abilities",
                                                        "win_beasts", "win_champions", "win_memories",   "win_sword",    "progression"};
    bool Has(Id id) const { return m_Has[static_cast<unsigned>(id)]; }
    Values m_Values = VanillaValues();
    bool m_Has[kSettingCount] = {};
    int32_t m_Old[kOldCount];
};

// ---- seeds ----------------------------------------------------------------

inline constexpr unsigned kSeedTextMax = 16;

// All digits: that number. Anything else: a hash, ignoring case, so "Zelda"
// and "zelda" are the same seed.
inline uint64_t SeedFromText(const char* t) {
    uint64_t n = 0; bool digits = t[0] != '\0';
    for (const char* p = t; *p; ++p) {
        if (*p < '0' || *p > '9') { digits = false; break; }
        n = n * 10 + static_cast<uint64_t>(*p - '0');
    }
    if (digits) return n;
    uint64_t h = kFnv64Init;
    for (const char* p = t; *p; ++p) h = Fnv64Byte(h, static_cast<uint8_t>(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p));
    return Mix64(h);
}

// The value in force for the save being played (run_state.hpp sets it).
inline Values& ActiveValues() { static Values s = VanillaValues(); return s; }
inline int Active(Id id) { return ActiveValues()[id]; }

}  // namespace Rando
