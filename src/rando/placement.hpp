#pragma once
// Seed + settings -> (with generate.hpp, which adds Link's abilities) what is in every chest, and what the Old Man, the shrine
// monks, the Goddess Statues, the Champions, the Divine Beasts and the Koroks give.
// No game access here, so the PC tests (tests) run the same code.
//
// datagen/shuffle.py mirrors this to print a spoiler; keep them in step, and
// bump kLogicVersion (version.hpp) when the result for a seed changes.
//
// Each decision draws from its own random stream, seeded from the seed and a
// name. Turning one option on or off doesn't reshuffle the others.
#include <cstdint>
#include "chest_table.hpp"
#include "korok_table.hpp"
#include "own_items.hpp"
#include "quest_table.hpp"
#include "settings.hpp"
#include "version.hpp"

namespace Rando {

inline constexpr uint16_t kNoItem = 0xFFFF;

// ---- rewards that aren't in chests ----------------------------------------

// A spot is one such reward. The order is fixed; saves use SpotKey.
//   0-119    the monk of shrine Dungeon000 .. Dungeon119
//   120-149  the 1st to 30th trade of four orbs, at any Goddess Statue
//   150-153  Revali, Mipha, Daruk, Urbosa
//   154-157  the heart containers of Vah Medoh, Ruta, Rudania, Naboris
//   158-1057 the hidden Koroks, as in KorokTable::kKoroks
//   1058-1061 the monks of the DLC who give a Spirit Orb: the four shrines of the One-Hit
//            Obliterator. The other twelve give the Champions' emblems, which the
//            Champions' Ballad counts: they stay as they are.
//   1062-     the side quests of QuestTable::kQuests, whoever hands out the reward, and at the
//            end the four songs of the Champions' Ballad (kFirstBallad), which are the DLC's
inline constexpr unsigned kMonkCount = 120, kStatueCount = 30, kBeastCount = 4;
inline constexpr unsigned kFirstStatue = kMonkCount, kFirstChampion = kFirstStatue + kStatueCount;
inline constexpr unsigned kFirstHeart = kFirstChampion + kBeastCount, kFirstKorok = kFirstHeart + kBeastCount;
inline constexpr uint8_t kDlcMonks[] = {120, 122, 123, 135};
inline constexpr unsigned kDlcMonkCount = sizeof(kDlcMonks), kFirstDlcMonk = kFirstKorok + KorokTable::kKorokCount;
inline constexpr unsigned kFirstQuest = kFirstDlcMonk + kDlcMonkCount, kFirstBallad = kFirstQuest + QuestTable::kSideQuestCount;
inline constexpr unsigned kSpotCount = kFirstQuest + QuestTable::kQuestCount;
inline constexpr unsigned kShrineCount = 136;                                 // every DungeonNNN, the DLC's from kMonkCount on
inline constexpr bool IsQuest(unsigned spot) { return spot >= kFirstQuest; }
inline constexpr bool IsDlcMonk(unsigned spot) { return spot >= kFirstDlcMonk && spot < kFirstQuest; }
inline constexpr bool IsDlcSpot(unsigned spot) { return IsDlcMonk(spot) || spot >= kFirstBallad; }
inline constexpr bool IsKorok(unsigned spot) { return spot >= kFirstKorok && spot < kFirstDlcMonk; }
// The shrine of a monk, -1: another spot. And back, -1: a monk we leave alone.
inline constexpr int MonkShrine(unsigned spot) {
    return spot < kMonkCount ? static_cast<int>(spot) : IsDlcMonk(spot) ? kDlcMonks[spot - kFirstDlcMonk] : -1;
}
inline constexpr int MonkSpot(unsigned shrine) {
    if (shrine < kMonkCount) return static_cast<int>(shrine);
    for (unsigned i = 0; i < kDlcMonkCount; ++i) if (kDlcMonks[i] == shrine) return static_cast<int>(kFirstDlcMonk + i);
    return -1;
}
// Korok seeds in the pool. They only buy hints; with 900 there would be little else to find.
// (441 up to logic 13, as many as Hestu can use.)
inline constexpr unsigned kSeedCount = 300;
inline constexpr unsigned kStatueHearts = 20;     // of the 30 trades; the rest are stamina vessels

inline constexpr uint16_t kOrbItem = kSpecials[0], kHeartItem = kSpecials[1], kStaminaItem = kSpecials[2], kSeedItem = kSpecials[7];

inline constexpr uint16_t ItemNamed(const char* name) {
    for (unsigned i = 0; i < kItemCount; ++i) {
        const char *a = kItemNames[i], *b = name;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == *b) return static_cast<uint16_t>(i);
    }
    return 0xFFFF;
}
struct QuestItems { uint16_t item[QuestTable::kQuestCount]; };
inline constexpr QuestItems kQuestItems = [] {
    QuestItems q{};
    for (unsigned i = 0; i < QuestTable::kQuestCount; ++i) q.item[i] = ItemNamed(QuestTable::kQuests[i].vanilla);
    return q;
}();
static_assert([] { for (uint16_t i : kQuestItems.item) if (i >= kItemCount) return false; return true; }(), "gen_chest_table.py must know what the quests give");

inline constexpr uint16_t SpotVanilla(unsigned spot) {
    if (IsQuest(spot)) return kQuestItems.item[spot - kFirstQuest];
    if (IsKorok(spot)) return kSeedItem;
    if (MonkShrine(spot) >= 0) return kOrbItem;
    if (spot < kFirstChampion) return spot - kFirstStatue < kStatueHearts ? kHeartItem : kStaminaItem;
    return spot < kFirstHeart ? kSpecials[3 + spot - kFirstChampion] : kHeartItem;
}
// "monk/12", "korok/<map object id>", "quest/<hash of its key>": how a save names a spot.
inline Str<24> SpotKey(unsigned spot) {
    Str<24> s;
    if (MonkShrine(spot) >= 0) return s.Add("monk/").Num(MonkShrine(spot));
    if (spot < kFirstChampion) return s.Add("statue/").Num(spot - kFirstStatue);
    if (spot < kFirstHeart) return s.Add("champion/").Num(spot - kFirstChampion);
    if (IsQuest(spot)) return s.Add("quest/").Num(Fnv32(QuestTable::kQuests[spot - kFirstQuest].key));
    if (spot >= kFirstKorok) return s.Add("korok/").Num(KorokTable::kKoroks[spot - kFirstKorok].hash);
    return s.Add("heart/").Num(spot - kFirstHeart);
}

// Rewards that are a number or an ability. Each exists exactly as often as in
// the original game, whatever the settings; only of the seeds there are fewer. The last four make a
// Champion's ability stronger and are only there with the DLC.
inline constexpr bool IsBoost(unsigned item) {
    for (uint16_t b : kBoosts) if (b == item) return true;
    return false;
}
inline constexpr bool IsSpecial(unsigned item) {
    for (uint16_t s : kSpecials) if (s == item) return true;
    return IsBoost(item);
}
// These have no object that could lie in a chest (chests.hpp).
inline constexpr bool NeedsStandIn(unsigned item) { return IsSpecial(item) || IsOwn(item); }
// Specials never go where they could be lost for good: chests that burn or
// break, and Divine Beasts, which can't be entered again.
inline constexpr bool ChestTakesSpecials(const Entry& c) { return !(c.flags & (kFixed | kBreakable | kBeast | kMaster | kTrial)); }

// ---- the DLC --------------------------------------------------------------

// Its chests, monks and items only count with the setting "dlc", which is off for a
// player who doesn't have it. The chests of Master Mode and of the Trial of the Sword trade
// among themselves (ShuffleGroup): whether Link ever gets to them is not up to the run.
//
// Nothing that has to be found is ever in a DLC place (PlaceAbilities, FreeChampionAbilities), so a
// run can still be won if the DLC is gone one day.
inline bool HasDlc(const Values& v) { return v[Id::Dlc] != 0; }
inline bool InWorld(const Entry& c, const Values& v) { return !(c.flags & kDlc) || HasDlc(v); }
inline bool InPool(const Entry& c, const Values& v) { return !(c.flags & (kMaster | kTrial)) && InWorld(c, v); }
inline bool SpotInWorld(unsigned spot, const Values& v) { return !IsDlcSpot(spot) || HasDlc(v); }
inline bool IsDlcItem(unsigned item) {
    for (uint16_t i : kDlcItems) if (i == item) return true;
    return false;
}

struct Placement {
    uint16_t item[kChestCount];   // index into kItemNames, per kChests row
    int paragliderChest;          // index into kChests, -1 = the Old Man has it
    uint16_t oldMan;              // index into kItemNames, kNoItem = vanilla
    uint16_t spot[kSpotCount];    // index into kItemNames, kNoItem = vanilla
};

inline SplitMix64 Stream(uint64_t seed, const char* name) { return SplitMix64{Mix64(seed ^ Fnv64(name))}; }

// Can go straight into the inventory (an event reward). Chest-only pickups
// such as arrow bundles and rupees crash the inventory screen.
inline bool IsInventoryItem(unsigned item) {
    if (item >= kItemCount) return false;
    const char* n = kItemNames[item];
    return IsSpecial(item) || IsOwn(item) || StartsWith(n, "Weapon_") || StartsWith(n, "Armor_") || StartsWith(n, "Item_");
}
inline bool IsGear(unsigned item) {
    return item < kItemCount && (StartsWith(kItemNames[item], "Weapon_") || StartsWith(kItemNames[item], "Armor_"));
}
// Weapons are left out: with a full inventory the game would throw them away.
// A Divine Beast's container is a real object that turns into the item when
// you take it, which is only known to work for materials and specials.
inline bool SpotTakes(unsigned spot, unsigned item) {
    if (IsSpecial(item) || IsOwn(item)) return true;
    return StartsWith(kItemNames[item], "Item_") || ((spot < kFirstHeart || spot >= kFirstKorok) && StartsWith(kItemNames[item], "Armor_"));
}

// The Divine Beasts are a win condition and rewards are random: each Champion gives
// their soul. Their abilities are out there like every other special item.
inline bool GivesSouls(const Values& v) { return (v[Id::WinConditions] & Val::WinBeasts) && v[Id::Progression] != Val::RewardVanilla; }

// ---- room for weapons, bows and shields ------------------------------------

// Slots to find, more than Link needs: what is too much, he can't use (slots.hpp).
struct SlotKind { int usual, most; };           // room at the start, and at the end
inline constexpr SlotKind kSlotKinds[kSlotCount] = {{8, 19}, {5, 13}, {4, 20}};
inline int SlotStart(const Values& v, unsigned kind) { return v[Id::InventorySlots] == Val::SlotsOne ? 1 : kSlotKinds[kind].usual; }
inline int SlotsUseful(const Values& v, unsigned kind) { return kSlotKinds[kind].most - SlotStart(v, kind); }
inline int SlotsToFind(const Values& v, unsigned kind) { return SlotsUseful(v, kind) * 7 / 5; }      // 40% more
inline constexpr unsigned kMostSlots = 80;

inline void VanillaPlacement(Placement& out) {
    for (unsigned i = 0; i < kChestCount; ++i) out.item[i] = kChests[i].item;
    for (uint16_t& s : out.spot) s = kNoItem;
    out.paragliderChest = -1;
    out.oldMan = kNoItem;
}

// Chests Shuffled: chests and progression events trade items, and the Old Man
// gives what the Paraglider pushed out of its chest. Random: everyone rolls.
// Chests Vanilla with random events: the events keep the usual rewards among
// themselves and roll the rest.
inline void ShuffleGroup(const Values& vals, uint64_t seed, uint16_t group, const char* stream, Placement& out) {
    if (!HasDlc(vals) || vals[Id::Chests] == Val::ChestsVanilla) return;
    const bool roll = vals[Id::Chests] == Val::ChestsRandom;
    static uint16_t s_At[kChestCount], s_Has[kChestCount];
    unsigned at = 0, has = 0;
    for (unsigned i = 0; i < kChestCount; ++i) {
        if (!(kChests[i].flags & group) || (kChests[i].flags & kFixed)) continue;
        s_At[at++] = static_cast<uint16_t>(i);
        bool seen = false;
        for (unsigned k = 0; roll && k < has && !seen; ++k) seen = s_Has[k] == kChests[i].item;
        if (!seen) s_Has[has++] = kChests[i].item;
    }
    SplitMix64 rng = Stream(seed, stream);
    for (unsigned i = at; i-- > 0;) {
        const unsigned j = rng.Below(roll ? has : i + 1);
        out.item[s_At[i]] = s_Has[j];
        if (!roll) s_Has[j] = s_Has[i];
    }
}

inline void Distribute(const Values& vals, uint64_t seed, Placement& out) {
    VanillaPlacement(out);
    const int mode = vals[Id::Chests], old = vals[Id::OldMan];
    const bool roll = mode != Val::ChestsShuffled;

    // The Paraglider's chest first: nothing that must exist may land in it.
    if (old != Val::OldManVanilla) {
        auto fits = [&](const Entry& c) {
            if (!(c.flags & kParaglider) || (c.flags & kFixed)) return false;
            return old == Val::OldManAll || ((c.flags & kShrine) != 0) == (old == Val::OldManShrine);
        };
        unsigned eligible = 0;
        for (const Entry& c : kChests) eligible += fits(c);
        unsigned pick = Stream(seed, "paraglider").Below(eligible);
        for (unsigned i = 0; i < kChestCount && out.paragliderChest < 0; ++i)
            if (fits(kChests[i]) && pick-- == 0) out.paragliderChest = static_cast<int>(i);
    }

    // Places are numbered: chests, then spots.
    static uint16_t s_Place[kChestCount + kSpotCount], s_Bag[kChestCount + kSpotCount], s_Special[kSpotCount + kMostSlots];
    static bool s_Done[kChestCount + kSpotCount];
    auto put = [&](unsigned place, uint16_t item) {
        if (place < kChestCount) out.item[place] = item; else out.spot[place - kChestCount] = item;
        s_Done[place] = true;
    };
    for (bool& d : s_Done) d = false;

    SplitMix64 fill = Stream(seed, "fillers");
    auto filler = [&]() -> uint16_t {            // an ore, food or monster part
        unsigned total = 0, i = 0;
        for (const Filler& f : kFillers) total += f.weight;
        unsigned r = fill.Below(total);
        while (r >= kFillers[i].weight) r -= kFillers[i++].weight;
        return kFillers[i].item;
    };

    unsigned places = 0, n = 0, specials = 0;
    for (unsigned i = 0; i < kChestCount; ++i) {
        if ((kChests[i].flags & kFixed) || !InPool(kChests[i], vals)) continue;
        if (mode != Val::ChestsVanilla) s_Place[places++] = static_cast<uint16_t>(i);
        const uint16_t it = kChests[i].item;
        if (roll) {                              // every distinct item once
            bool seen = false;
            for (unsigned k = 0; k < n && !seen; ++k) seen = s_Bag[k] == it;
            if (seen) continue;
        }
        s_Bag[n++] = it;
    }
    const unsigned chests = places;
    if (vals[Id::Progression] != Val::RewardVanilla) {
        for (unsigned s = 0; s < kSpotCount; ++s) {
            if (!SpotInWorld(s, vals)) continue;
            if (GivesSouls(vals) && s >= kFirstChampion && s < kFirstHeart) out.spot[s] = static_cast<uint16_t>(kFirstSoul + s - kFirstChampion);
            else s_Place[places++] = static_cast<uint16_t>(kChestCount + s);
            const uint16_t was = SpotVanilla(s);
            if (IsSpecial(was)) {
                if (!IsKorok(s) || s < kFirstKorok + kSeedCount) s_Special[specials++] = was;
                continue;
            }
            bool seen = false;                   // a side quest's: one more thing in the bag
            for (unsigned k = 0; roll && k < n && !seen; ++k) seen = s_Bag[k] == was;
            if (!seen) s_Bag[n++] = was;
        }
        for (unsigned k = 0; k < kSlotCount; ++k)
            for (int i = SlotsToFind(vals, k); i > 0; --i) s_Special[specials++] = static_cast<uint16_t>(kFirstSlot + k);
        // Fewer seeds than Koroks, and no money for a quest: that can leave the bag short of items.
        if (!roll) while (n < places - specials) s_Bag[n++] = filler();
    }
    if (places) {
        SplitMix64 rng = Stream(seed, "chests/main");
        auto shuffle = [&](uint16_t* v, unsigned count) {
            for (unsigned i = count; i-- > 1;) {
                const unsigned j = rng.Below(i + 1);
                const uint16_t t = v[i]; v[i] = v[j]; v[j] = t;
            }
        };
        // 1. The specials, over every place that may hold one.
        if (specials) {
            shuffle(s_Special, specials);
            unsigned open = 0;
            static uint16_t s_Open[kChestCount + kSpotCount];
            for (unsigned i = 0; i < places; ++i) {
                const unsigned at = s_Place[i];
                if (at >= kChestCount || (ChestTakesSpecials(kChests[at]) && static_cast<int>(at) != out.paragliderChest)) s_Open[open++] = s_Place[i];
            }
            shuffle(s_Open, open);
            for (unsigned i = 0; i < specials; ++i) put(s_Open[i], s_Special[i]);
        }
        // 2. The other rewards, which don't take everything. 3. The chests.
        if (!roll) shuffle(s_Bag, n);
        unsigned used = 0;
        for (unsigned i = chests; i < places + chests; ++i) {
            const unsigned at = s_Place[i < places ? i : i - places];
            if (s_Done[at]) continue;
            const bool spot = at >= kChestCount;
            if (roll && spot && IsKorok(at - kChestCount)) { put(at, filler()); continue; }
            if (roll) {
                unsigned k = rng.Below(n);
                while (spot && !SpotTakes(at - kChestCount, s_Bag[k])) k = rng.Below(n);
                put(at, s_Bag[k]);
                continue;
            }
            unsigned k = used;
            while (spot && k < n && !SpotTakes(at - kChestCount, s_Bag[k])) ++k;
            if (k >= n) { put(at, filler()); continue; }
            const uint16_t t = s_Bag[k]; s_Bag[k] = s_Bag[used]; s_Bag[used++] = t;
            put(at, t);
        }
    }
    if (out.paragliderChest < 0) return;

    // The Paraglider: exactly one. What it displaced goes to the Old Man. If that
    // can't go straight in the inventory (arrows, rupees; over half the seeds),
    // it first trades places with something from another chest.
    if (mode == Val::ChestsShuffled && !IsInventoryItem(out.item[out.paragliderChest])) {
        auto fits = [&](unsigned i) {
            return !(kChests[i].flags & kFixed) && InPool(kChests[i], vals) && IsInventoryItem(out.item[i]) && !IsSpecial(out.item[i]) && !NeedsStandIn(out.item[i]);
        };
        unsigned count = 0;
        for (unsigned i = 0; i < kChestCount; ++i) count += fits(i);
        unsigned pick = count ? Stream(seed, "old_man/trade").Below(count) : 0;
        for (unsigned i = 0; count && i < kChestCount; ++i) {
            if (!fits(i) || pick-- != 0) continue;
            const uint16_t t = out.item[i];
            out.item[i] = out.item[out.paragliderChest];
            out.item[out.paragliderChest] = t;
            break;
        }
    }
    // Chests that aren't shuffled: a random gift, unless the item is safe to give.
    const uint16_t displaced = out.item[out.paragliderChest];
    out.item[out.paragliderChest] = kParagliderItem;
    if (mode != Val::ChestsRandom && IsInventoryItem(displaced)) {
        out.oldMan = displaced;
        return;
    }
    auto gift = [&](unsigned i) { return IsInventoryItem(i) && !NeedsStandIn(i) && (HasDlc(vals) || !IsDlcItem(i)); };
    unsigned gifts = 0;
    for (unsigned i = 0; i < kItemCount; ++i) gifts += gift(i);
    unsigned g = Stream(seed, "old_man").Below(gifts);
    for (unsigned i = 0; i < kItemCount; ++i)
        if (gift(i) && g-- == 0) { out.oldMan = static_cast<uint16_t>(i); break; }
}

// Ores, food and monster parts, but none of the rare ones (weight 1: diamonds,
// dragon parts, star fragments, ...).
inline bool IsCommon(unsigned item) {
    if (item >= kItemCount || !StartsWith(kItemNames[item], "Item_")) return false;
    for (const Filler& f : kFillers) if (f.item == item) return f.weight > 1;
    return true;
}
// Any chest that `fits`, -1: none.
template <typename F> int AnyChest(SplitMix64& rng, F&& fits) {
    unsigned n = 0;
    for (unsigned i = 0; i < kChestCount; ++i) n += fits(i);
    unsigned k = n ? rng.Below(n) : 0;
    for (unsigned i = 0; n && i < kChestCount; ++i) if (fits(i) && k-- == 0) return static_cast<int>(i);
    return -1;
}
// Nobody misses one of these: common things, arrows, and money but for gold rupees.
inline bool IsPlenty(unsigned item) {
    const char* n = kItemNames[item];
    if (StartsWith(n, "PutRupee_")) return !Eq(n, "PutRupee_Gold");
    return IsCommon(item) || StartsWith(n, "Obj_ArrowBundle") || StartsWith(n, "Obj_FireArrow") || StartsWith(n, "Obj_IceArrow") ||
           StartsWith(n, "Obj_ElectricArrow") || StartsWith(n, "Obj_BombArrow");
}
// A chest whose content can make way for something that must exist: one of those, or gear that lies in
// another chest as well.
inline int CommonChest(SplitMix64& rng, const Placement& out) {
    static uint16_t s_Count[kItemCount];
    static bool s_Plenty[kItemCount], s_Known = false;
    if (!s_Known) { for (unsigned i = 0; i < kItemCount; ++i) s_Plenty[i] = IsPlenty(i); s_Known = true; }
    for (uint16_t& n : s_Count) n = 0;
    for (unsigned i = 0; i < kChestCount; ++i) if (!(kChests[i].flags & kDlc)) ++s_Count[out.item[i]];
    return AnyChest(rng, [&](unsigned i) {
        const uint16_t it = out.item[i];
        return ChestTakesSpecials(kChests[i]) && !(kChests[i].flags & kDlc) && (s_Plenty[it] || (s_Count[it] > 1 && IsGear(it)));
    });
}

// The Champions' abilities are a win condition: none may be the prize of a Goddess
// Statue. The last trades take nearly every Spirit Orb there is, and not all of those
// can be reached. Nor that of a side quest, which may take the whole story or money. It trades
// places with what a monk has.
// Win condition or not, none is ever in a place of the DLC.
inline void FreeChampionAbilities(const Values& vals, uint64_t seed, Placement& out) {
    if (vals[Id::Progression] == Val::RewardVanilla) return;
    auto ability = [](uint16_t item) { for (unsigned i = 3; i < 7; ++i) if (item == kSpecials[i]) return true; return false; };
    SplitMix64 rng = Stream(seed, "win/champions");
    auto free = [&](uint16_t& at) {
        if (!ability(at)) return;
        unsigned monk = rng.Below(kMonkCount);
        while (ability(out.spot[monk])) monk = rng.Below(kMonkCount);
        const uint16_t t = out.spot[monk]; out.spot[monk] = at; at = t;
    };
    if (vals[Id::WinConditions] & Val::WinChampions) {
        for (unsigned s = kFirstStatue; s < kFirstChampion; ++s) free(out.spot[s]);
        for (unsigned s = kFirstQuest; s < kFirstBallad; ++s) free(out.spot[s]);
    }
    for (unsigned s = kFirstDlcMonk; s < kSpotCount; ++s) if (IsDlcSpot(s)) free(out.spot[s]);
    for (unsigned i = 0; i < kChestCount; ++i) if (kChests[i].flags & kDlc) free(out.item[i]);
}

// The Master Sword in its pedestal takes 13 hearts. So that nobody has to look for Koroks to get
// them, at least kNearHearts Heart Containers are in a chest, or come from a monk, a Champion or a
// Divine Beast. Those with a Korok, a side quest, a Goddess Statue or in a place of the DLC trade
// places with seeds.
inline constexpr unsigned kNearHearts = 15;
inline bool IsNearSpot(unsigned spot) { return spot < kFirstStatue || (spot >= kFirstChampion && spot < kFirstKorok); }
inline void SpreadHearts(const Values& vals, uint64_t seed, Placement& out) {
    if (vals[Id::Progression] == Val::RewardVanilla || vals[Id::MasterSword] != Val::SwordVanilla) return;
    SplitMix64 rng = Stream(seed, "hearts");
    static uint16_t* s_Near[kChestCount + kSpotCount];
    static uint16_t* s_Far[kSpotCount + kChestCount];
    unsigned near = 0, far = 0, have = 0;
    auto look = [&](uint16_t& at, bool isNear) {
        have += isNear && at == kHeartItem;
        if (isNear ? at == kSeedItem : at == kHeartItem) (isNear ? s_Near[near++] : s_Far[far++]) = &at;
    };
    for (unsigned i = 0; i < kChestCount; ++i) look(out.item[i], !(kChests[i].flags & kDlc));
    for (unsigned s = 0; s < kSpotCount; ++s) look(out.spot[s], IsNearSpot(s));
    for (; have < kNearHearts && near && far; ++have) {
        const unsigned a = rng.Below(near), b = rng.Below(far);
        *s_Near[a] = kHeartItem; *s_Far[b] = kSeedItem;
        s_Near[a] = s_Near[--near]; s_Far[b] = s_Far[--far];
    }
}

// Progression as in the original game: the slots are in chests then.
inline void AddSlots(const Values& vals, uint64_t seed, Placement& out) {
    if (vals[Id::Progression] != Val::RewardVanilla || vals[Id::Chests] == Val::ChestsVanilla) return;
    SplitMix64 rng = Stream(seed, "slots");
    for (unsigned k = 0; k < kSlotCount; ++k)
        for (int i = SlotsToFind(vals, k); i > 0; --i) if (const int at = CommonChest(rng, out); at >= 0) out.item[at] = static_cast<uint16_t>(kFirstSlot + k);
}

// The Master Sword, if it isn't in its pedestal: in any chest that lasts, but not next to where Link wakes up.
inline void PlaceMasterSword(const Values& vals, uint64_t seed, Placement& out) {
    if (vals[Id::MasterSword] != Val::SwordChest) return;
    SplitMix64 rng = Stream(seed, "master_sword");
    const int at = AnyChest(rng, [&](unsigned i) {
        return ChestTakesSpecials(kChests[i]) && !(kChests[i].flags & (kDlc | kFirst)) && static_cast<int>(i) != out.paragliderChest && !IsAbility(out.item[i]);
    });
    const uint16_t was = out.item[at];
    out.item[at] = kMasterSword;
    if (IsPlenty(was)) return;
    if (const int to = CommonChest(rng, out); to >= 0) out.item[to] = was;
}

// Every weapon, bow and shield there is lies in at least one chest that Link can get to, unless the
// chests are as they were. The Master Sword is no part of this.
inline void AddWeapons(const Values& vals, uint64_t seed, Placement& out) {
    if (vals[Id::Chests] == Val::ChestsVanilla) return;
    static bool s_There[kItemCount];
    for (bool& t : s_There) t = false;
    for (unsigned i = 0; i < kChestCount; ++i) if (InPool(kChests[i], vals)) s_There[out.item[i]] = true;
    if (out.oldMan < kItemCount) s_There[out.oldMan] = true;
    SplitMix64 rng = Stream(seed, "weapons");
    for (unsigned w = 0; w < kItemCount; ++w) {
        if (s_There[w] || w == kMasterSword || !StartsWith(kItemNames[w], "Weapon_")) continue;
        if (const int at = CommonChest(rng, out); at >= 0) out.item[at] = static_cast<uint16_t>(w);
    }
}

inline int FindChest(uint32_t hash) {
    unsigned lo = 0, hi = kChestCount;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        if (kChests[mid].hash < hash) lo = mid + 1; else hi = mid;
    }
    return (lo < kChestCount && kChests[lo].hash == hash) ? static_cast<int>(lo) : -1;
}
// The spot of a hidden Korok, by its map object id.
inline int FindKorok(uint32_t hash) {
    unsigned lo = 0, hi = KorokTable::kKorokCount;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        if (KorokTable::kKoroks[mid].hash < hash) lo = mid + 1; else hi = mid;
    }
    return lo < KorokTable::kKorokCount && KorokTable::kKoroks[lo].hash == hash ? static_cast<int>(kFirstKorok + lo) : -1;
}
inline int FindItem(uint32_t nameHash) {
    for (unsigned i = 0; i < kItemCount; ++i) if (Fnv32(kItemNames[i]) == nameHash) return static_cast<int>(i);
    return -1;
}

}  // namespace Rando
