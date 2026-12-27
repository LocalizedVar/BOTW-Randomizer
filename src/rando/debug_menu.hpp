#pragma once
// The debug menu: the route through this run, find any item and warp to it, set Link's
// position, jump to map pins, put items and abilities straight into the inventory.
// Opened with D-Pad Up + A while playing.
//
// No game access here, like menu.hpp: debug_host.hpp feeds it the controller
// and Link's position and carries out its warps and orders; tests drives the
// same code on a PC.
//
// WHERE A WARP CAN GO. Moving Link only works inside the map he is on. Shrines
// and Divine Beasts are maps of their own, so an item in a shrine first takes
// him to the shrine's entrance, and from inside to the chest itself.
#include <cmath>
#include <cstdint>
#include "places.hpp"
#include "route.hpp"
#include "spoiler.hpp"
#include "ui_lists.hpp"

namespace Rando::Ui {

struct DebugWorld {                 // the moment the menu opens
    const Run* run;
    const Spoiler::Names* names;
    Str<32> map;                    // the game's name for the map Link is on
    float pos[3];
    float pins[64][3];
    unsigned pinCount;
    unsigned cleared;               // Divine Beasts, one bit each
    bool have[kItemCount];          // of what there is only one of (OnlyOne): Link has it
    uint8_t taken[Places::kCount / 8 + 1];      // the places he has been to, a bit each
    uint64_t steps;                 // of the route, a bit for each Route::Goal: done. Items he has count, too
};

// Nobody needs a second one of these.
inline constexpr bool OnlyOne(unsigned item) {
    if (IsAbility(item) || IsSoul(item) || IsBoost(item) || item == kParagliderItem) return true;
    for (unsigned b = 0; b < kBeastCount; ++b) if (item == kSpecials[3 + b]) return true;
    return false;
}
// What the player wants in his inventory: each of these, so many times.
struct Order { const char* name[kAbilityCount]; unsigned names, times; };

// The overworld's map for a position, as the game names them: kilometer squares,
// A to J from west to east, 1 to 8 from north to south.
inline Str<24> MapSquare(float x, float z) {
    auto cell = [](float v, int count) { const int n = static_cast<int>(v / 1000.0f); return v < 0 ? 0 : n >= count ? count - 1 : n; };
    Str<24> s;
    return s.Add("MainField/").Ch(static_cast<char>('A' + cell(x + 5000.0f, 10))).Ch('-').Num(cell(z + 4000.0f, 8) + 1);
}

class DebugMenu : public Lists {
public:
    void Open(const DebugWorld& w) {
        m_W = w;
        if (m_W.pinCount > kMaxPins) m_W.pinCount = kMaxPins;
        ResetInput();
        m_Typing = Typing::None;
        m_Gates = Entrances::Build(m_W.run->values, m_W.run->seed);
        BuildItems();
        BuildRoute();
        SortPins();
        BuildGifts();
        m_Level = 0;
        if (!m_Opened) { m_Opened = true; UsePosition(); }
    }

    // False once it closes.
    bool Tick(const Pad& now, const float (&pos)[3]) {
        NextFrame();
        for (int i = 0; i < 3; ++i) m_W.pos[i] = pos[i];
        const Pad p = Edges(now, m_Typing != Typing::None);
        if (m_Typing != Typing::None) {
            const KeyResult k = TickKeys(p);
            if (k == KeyResult::Done) FinishTyping();
            if (k == KeyResult::Cancel) m_Typing = Typing::None;
            return true;
        }
        if (p.l || p.r) {
            m_Tab = (m_Tab + (p.r ? 1u : kTabs - 1u)) % kTabs;
            m_NoteLeft = 0; Play(Sfx::Page);
            return true;
        }
        if (p.b) {
            Play(Sfx::Cancel);
            if (m_Tab == kFind && m_Level) { m_Level = 0; return true; }
            if (m_Tab == kGive && m_GiftSearch.n) { m_GiftSearch.Clear(); m_GiftCur = m_GiftTop = 0; FilterGifts(); return true; }
            return false;
        }
        if (m_Tab == kRoute) return RoutePage(p);
        if (m_Tab == kFind) return m_Level ? PlacePage(p) : ItemPage(p);
        return m_Tab == kPosition ? PositionPage(p) : m_Tab == kPins ? PinPage(p) : GivePage(p);
    }

    const Route::Steps& RouteForTest() const { return m_Route; }
    int RouteCursorForTest() const { return m_StepCur; }
    unsigned PlaceCountForTest() const { return m_PlaceCount; }
    unsigned ItemCountForTest() const { return m_ItemCount; }
    unsigned GiftCountForTest() const { return m_GiftCount; }
    const char* GiftForTest(unsigned i) const { return m_Gift[m_Gifts[i]].actor; }
    const char* GiftNameForTest(unsigned i) const { return m_Gift[m_Gifts[i]].name.s; }

    // The warp the player just asked for, once.
    bool TakeWarp(float (&to)[3]) {
        if (!m_Warp) return false;
        m_Warp = false;
        for (int i = 0; i < 3; ++i) to[i] = m_WarpTo[i];
        return true;
    }

    // What the player just asked for, once. Given() has to answer it.
    bool TakeOrder(Order& to) {
        if (!m_Ask) return false;
        m_Ask = false;
        to = m_Order;
        return true;
    }
    // So many things of the order were given; `why`: what stopped it there. `have`: as in DebugWorld, now.
    void Given(unsigned count, const char* why, const bool (&have)[kItemCount]) {
        for (unsigned i = 0; i < kItemCount; ++i) m_W.have[i] = have[i];
        if (!m_Waiting) return;                 // asked for before the menu was closed and opened again
        m_Waiting = false;
        Str<64> t;
        if (count >= m_Order.names * m_Order.times) { Note(t.Add("Got ").Add(m_OrderText.s).s); return; }
        if (count) t.Add("Got ").Num(count).Add(". ");
        Note(t.Add(why).s, true);
    }

    void Draw(Canvas& c) {
        const float open = m_Age < 8 ? static_cast<float>(m_Age) / 8.0f : 1.0f;
        c.RectV(0, 0, 1280, 720, {0.01f, 0.03f, 0.04f, 0.74f * open}, {0.0f, 0.0f, 0.0f, 0.84f * open});
        static const char* const kNames[kTabs] = {"Route", "Find Items", "Position", "Map Pins", "Give Items"};
        Header(c, "Debug Menu", "SHEIKAH SLATE", kNames, kTabs, m_Tab);
        if (m_Tab == kRoute) DrawRoute(c);
        else if (m_Tab == kFind) { if (m_Level) DrawPlaces(c); else DrawItems(c); }
        else if (m_Tab == kPosition) DrawPosition(c);
        else if (m_Tab == kPins) DrawPins(c);
        else DrawGifts(c);
        DrawFooter(c);
        if (m_Typing != Typing::None) DrawKeys(c);
    }

private:
    enum : unsigned { kRoute, kFind, kPosition, kPins, kGive, kTabs };
    enum class Typing : uint8_t { None, Search, GiftSearch, Number };
    enum { kGo = 3, kUseCurrent, kGoBack, kPositionRows };
    static constexpr unsigned kMaxPins = 64;
    // Items: kItemNames, then the things that never lie in a chest.
    static constexpr unsigned kAllItems = kItemCount + Loose::kThingCount;
    static_assert(ChestPlaces::kRowCount == kChestCount);
    // Groups of Give Items.
    enum Group : uint8_t { kAbilities, kSpecial, kWeapons, kBows, kShields, kArmor, kStuff, kGroups };
    static constexpr const char* kGroupNames[kGroups] = {"Link's Abilities", "Special Items", "Weapons",           "Bows and Arrows",
                                                         "Shields",          "Armor",         "Food and Materials"};
    static constexpr unsigned kMaxGifts = kAllItems + GearTable::kRowCount + 8, kMany = 10;

    // ---- the world --------------------------------------------------------

    static const Loose::Spot& Lying(unsigned place) { return place < Places::kFirstWild ? Loose::kSpots[place - Places::kFirstLoose] : Loose::kPatches[place - Places::kFirstWild]; }
    const Placement& Items() const { return m_W.run->placement; }
    unsigned ItemAt(unsigned place) const {
        const Placement& p = Items();
        const Values& v = m_W.run->values;
        if (place < kChestCount) {
            const unsigned c = ChestPlaces::kRows[place].chest;
            return InWorld(kChests[c], v) ? p.item[c] : kNoItem;
        }
        if (place < Places::kOldMan) {
            const unsigned s = place - kChestCount;
            if (!SpotInWorld(s, v)) return kNoItem;
            return p.spot[s] < kItemCount ? p.spot[s] : SpotVanilla(s);
        }
        if (place == Places::kOldMan) return p.paragliderChest < 0 ? kParagliderItem : p.oldMan;
        return m_ThingItem[Loose::Now(m_W.run->values, m_W.run->seed, Lying(place))];
    }
    // The same thing in a chest and on the ground is one item in the list.
    void MatchThings() {
        for (unsigned t = 0; t < Loose::kThingCount; ++t) {
            const char* n = Loose::ThingName(t);
            unsigned i = 0;
            while (i < kItemCount && !Eq(kItemNames[i], n)) ++i;
            for (unsigned g = 0; i == kItemCount && g < t; ++g) if (Eq(Loose::ThingName(g), n)) i = m_ThingItem[g];
            m_ThingItem[t] = static_cast<uint16_t>(i == kItemCount ? kItemCount + t : i);
        }
    }
    Str<48> ItemName(unsigned item) const {
        return Plain([&](Spoiler::Text& t) {
            if (item < kItemCount) Spoiler::Item(t, *m_W.names, item); else Spoiler::Thing(t, *m_W.names, item - kItemCount);
        });
    }
    Str<48> ShrineName(unsigned shrine) const {
        return Plain([&](Spoiler::Text& t) { Spoiler::Shrine(t, *m_W.names, shrine); });
    }
    Str<64> PlaceName(unsigned place) const {
        Str<64> s;
        if (place < kChestCount)
            return s.Add(Plain([&](Spoiler::Text& t) { Spoiler::Place(t, *m_W.names, ChestPlaces::kRows[place]); }).s)
                    .Add(kChests[ChestPlaces::kRows[place].chest].flags & kMaster ? ", Master Mode" : "");
        if (place == Places::kOldMan) return s.Add("The Old Man's reward");
        if (place >= Places::kFirstLoose)
            return s.Add(Plain([&](Spoiler::Text& t) { Spoiler::LoosePlace(t, *m_W.names, Lying(place)); }).s)
                .Add(place < Places::kFirstWild ? ", loose" : ", growing");
        const unsigned i = place - kChestCount;
        if (MonkShrine(i) >= 0) return s.Add("Monk, ").Add(ShrineName(static_cast<unsigned>(MonkShrine(i))).s);
        if (IsQuest(i)) return s.Add("Quest: ").Add(QuestTable::kQuests[i - kFirstQuest].title);
        if (i < kFirstChampion) return s.Add("Goddess Statue, trade ").Num(i - kFirstStatue + 1);
        if (i < kFirstHeart) return s.Add(kChampionNames[i - kFirstChampion]).Add("'s gift");
        if (i >= kFirstKorok)
            return s.Add("Korok near ").Add(Plain([&](Spoiler::Text& t) { Spoiler::Landmark(t, *m_W.names, KorokTable::kKoroks[i - kFirstKorok].place); }).s);
        return s.Add("Heart of ").Add(Spoiler::BeastName(i - kFirstHeart));
    }

    static bool IsInside(const char* map) {
        return StartsWith(map, "Dungeon") || StartsWith(map, "Remains") || StartsWith(map, "FinalTrial") || StartsWith(map, "AocField");
    }

    // The number of a DLC shrine by its map's name, -1: another map.
    static int DlcShrine(const char* map) {
        for (unsigned n = kMonkCount; n < kShrineCount; ++n) if (Eq(map, Entrances::Numbered("Dungeon", n).s)) return static_cast<int>(n);
        return -1;
    }

    enum class Way : uint8_t { Direct, Entrance, LeaveFirst, EnterBeast, Arrived, DlcShrine, None };
    // Where a warp to `place` leads from the current map. `to` is set for Direct, Entrance and DlcShrine,
    // `gate` (numbered as in entrances.hpp) for Entrance and EnterBeast.
    Way WayTo(unsigned place, float (&to)[3], unsigned& gate) const {
        const bool inside = IsInside(m_W.map.s);
        int shrine = -1;                // or a Divine Beast
        if (place < kChestCount) {
            const ChestPlaces::Row& r = ChestPlaces::kRows[place];
            const uint16_t flags = kChests[r.chest].flags;
            const char* label = ChestPlaces::kPlaceLabels[r.place];
            const bool elsewhere = (flags & (kShrine | kBeast | kTrial)) != 0;
            if (elsewhere ? Eq(m_W.map.s, flags & kTrial ? "AocField" : label) : !inside) {
                to[0] = r.x; to[1] = r.y + 2.0f; to[2] = r.z;         // on top of the chest
                return Way::Direct;
            }
            if (inside) return Way::LeaveFirst;
            if (const int n = DlcShrine(label); n >= 0) return Outside(static_cast<unsigned>(n), to);
            shrine = Entrances::FromMapName(label);
        } else if (place < Places::kOldMan && MonkShrine(place - kChestCount) >= 0) {
            shrine = MonkShrine(place - kChestCount);
            if (Eq(m_W.map.s, Entrances::Numbered("Dungeon", static_cast<unsigned>(shrine)).s)) return Way::Arrived;
            if (inside) return Way::LeaveFirst;
            if (shrine >= static_cast<int>(kMonkCount)) return Outside(static_cast<unsigned>(shrine), to);
        } else if (place < Places::kOldMan && place >= kChestCount && IsKorok(place - kChestCount)) {
            if (inside) return Way::LeaveFirst;
            const KorokTable::Korok& k = KorokTable::kKoroks[place - kChestCount - kFirstKorok];
            to[0] = k.x; to[1] = k.y + 1.0f; to[2] = k.z;
            return Way::Direct;
        } else if (place >= Places::kFirstLoose) {
            if (inside) return Way::LeaveFirst;
            const Loose::Spot& s = Lying(place);
            to[0] = s.x; to[1] = s.y + 1.0f; to[2] = s.z;
            return Way::Direct;
        }
        return shrine < 0 ? Way::None : IntoShrine(shrine, to, gate);
    }
    // The entrance that leads to a shrine or Divine Beast, for someone who is in the open.
    Way IntoShrine(int shrine, float (&to)[3], unsigned& gate) const {
        gate = m_Gates.Out(static_cast<unsigned>(shrine), m_W.cleared);
        if (Entrances::IsBeast(gate)) return Way::EnterBeast;
        const ChestPlaces::Shrine& s = ChestPlaces::kShrines[gate];
        to[0] = s.x; to[1] = s.y + 0.5f; to[2] = s.z;
        return Way::Entrance;
    }
    // A shrine of the DLC is never behind another one's entrance.
    static Way Outside(unsigned shrine, float (&to)[3]) {
        const ChestPlaces::Shrine& s = ChestPlaces::kShrines[shrine];
        to[0] = s.x; to[1] = s.y + 0.5f; to[2] = s.z;
        return Way::DlcShrine;
    }
    float Distance(const float (&to)[3]) const {
        const float x = to[0] - m_W.pos[0], y = to[1] - m_W.pos[1], z = to[2] - m_W.pos[2];
        return std::sqrt(x * x + y * y + z * z);
    }

    bool Taken(unsigned place) const { return (m_W.taken[place / 8] >> place % 8 & 1) != 0; }

    // ---- the route --------------------------------------------------------

    void BuildRoute() {
        Route::Build(*m_W.run, m_Route, m_W.steps);
        for (unsigned i = 0; i < m_Route.count; ++i) {
            const unsigned goal = m_Route.list[i].goal;
            bool done = (m_W.steps >> goal & 1) != 0;
            for (unsigned k = 0; k < kItemCount && !done; ++k) done = m_W.have[k] && Route::ItemOf(goal) == k;
            m_StepDone[i] = done;
        }
        unsigned next = 0;                                     // opens on what comes next
        while (next + 1 < m_Route.count && m_StepDone[next]) ++next;
        m_StepCur = static_cast<int>(next);
        m_StepTop = m_StepCur < kVisible ? 0 : m_StepCur - kVisible / 2;
    }
    // The place of a step as this menu counts them, -1: it isn't one.
    static int PlaceOf(const Route::Step& s) {
        using W = Hints::Where;
        if (Route::PlaceOf(s)) return -1;
        const Hints::Where& w = Route::Inside(s).where;
        switch (w.type) {
            case W::Chest: case W::ShrineChest: case W::BeastChest: return w.index;
            case W::Monk: return w.inside < static_cast<int>(kMonkCount) ? static_cast<int>(kChestCount) + w.inside : -1;
            case W::Korok: return static_cast<int>(kChestCount + kFirstKorok + w.index);
            case W::Statue: return static_cast<int>(kChestCount + kFirstStatue + w.index);
            case W::Quest: return static_cast<int>(kChestCount + kFirstQuest + w.index);
            case W::Champion: return static_cast<int>(kChestCount + kFirstChampion) + w.inside - static_cast<int>(kMonkCount);
            case W::BeastHeart: return static_cast<int>(kChestCount + kFirstHeart) + w.inside - static_cast<int>(kMonkCount);
            default: return -1;
        }
    }
    Way WayToStep(const Route::Step& s, float (&to)[3], unsigned& gate) const {
        if (const int place = PlaceOf(s); place >= 0) return WayTo(static_cast<unsigned>(place), to, gate);
        const Hints::Answer a = Route::Inside(s);
        if (IsInside(m_W.map.s)) return a.where.inside >= 0 && Eq(m_W.map.s, EntranceTable::kBeastMaps[a.where.inside - kMonkCount]) ? Way::Arrived : Way::LeaveFirst;
        if (a.where.inside >= 0) return IntoShrine(a.where.inside, to, gate);
        if (!a.star) return Way::None;
        for (int i = 0; i < 3; ++i) to[i] = a.spot.at[i] + (i == 1 ? 1.0f : 0.0f);
        return Way::Direct;
    }

    // ---- lists ------------------------------------------------------------

    void BuildItems() {
        MatchThings();
        for (unsigned i = 0; i < kAllItems; ++i) m_Total[i] = m_Taken[i] = 0;
        for (unsigned p = 0; p < Places::kCount; ++p) {
            const unsigned it = ItemAt(p);
            m_At[p] = static_cast<uint16_t>(it);
            if (it < kAllItems) { ++m_Total[it]; m_Taken[it] = static_cast<uint16_t>(m_Taken[it] + Taken(p)); }
        }
        for (unsigned i = 0; i < kAllItems; ++i) m_Name[i] = ItemName(i);
        Filter();
    }
    void Filter() {
        m_ItemCount = 0;
        for (unsigned i = 0; i < kAllItems; ++i)
            if (m_Total[i] && Contains(m_Name[i].s, m_Search.s)) m_Items[m_ItemCount++] = static_cast<uint16_t>(i);
        Sort(m_Items, m_ItemCount, [&](uint16_t a, uint16_t b) {
            const int d = CompareNames(m_Name[a].s, m_Name[b].s);
            return d ? d < 0 : a < b;
        });
        if (m_ItemCur >= static_cast<int>(m_ItemCount)) m_ItemCur = m_ItemTop = 0;
        if (m_ItemTop > m_ItemCur) m_ItemTop = m_ItemCur;
    }
    void BuildPlaces(unsigned item) {
        m_Item = item; m_PlaceCount = 0; m_PlaceCur = m_PlaceTop = 0;
        for (unsigned p = 0; p < Places::kCount; ++p) {
            if (m_At[p] != item) continue;
            Found& f = m_Found[m_PlaceCount++];
            float to[3]; unsigned gate;
            f.place = static_cast<uint16_t>(p);
            f.way = WayTo(p, to, gate);
            f.far = f.way == Way::Direct || f.way == Way::Entrance || f.way == Way::DlcShrine ? Distance(to) : f.way == Way::Arrived ? 0.0f : 1e9f;
        }
        Sort(m_Found, m_PlaceCount, [&](const Found& a, const Found& b) {     // what is still there comes first
            if (Taken(a.place) != Taken(b.place)) return Taken(b.place);
            return a.far != b.far ? a.far < b.far : a.place < b.place;
        });
    }
    void SortPins() {
        for (unsigned i = 0; i < m_W.pinCount; ++i) m_Pin[i] = static_cast<uint8_t>(i);
        Sort(m_Pin, m_W.pinCount, [&](uint8_t a, uint8_t b) {
            const float x = Distance(m_W.pins[a]), y = Distance(m_W.pins[b]);
            return x != y ? x < y : a < b;
        });
        m_PinCur = m_PinTop = 0;
    }

    // ---- gifts ------------------------------------------------------------

    struct Gift { const char* actor; Str<48> name; uint16_t item; Group group; };     // item: in kItemNames, or kNoItem

    // Not in version 1.0.0: armor from Armor_168 on, and the weapons of the DLC, 080 and 081.
    static bool IsLaterGear(const char* actor) {
        const bool armor = StartsWith(actor, "Armor_1");
        if (!armor && !StartsWith(actor, "Weapon_")) return false;
        while (*actor && !(*actor >= '0' && *actor <= '9')) ++actor;
        const int n = actor[0] && actor[1] && actor[2] ? (actor[0] - '0') * 100 + (actor[1] - '0') * 10 + actor[2] - '0' : 0;
        return armor ? n >= 168 : n == 80 || n == 81;
    }
    void AddGift(Group group, const char* actor, unsigned item, const char* name) {
        if (m_GiftAll == kMaxGifts || (item < kItemCount ? IsUnknownItem(item) : g_FirstVersion && IsLaterGear(actor))) return;
        Gift& g = m_Gift[m_GiftAll++];
        g.actor = actor; g.name.Clear().Add(name); g.item = static_cast<uint16_t>(item); g.group = group;
    }
    // After BuildItems, which names everything. Left out: small keys and what only a quest may give (Thunder
    // Helm, maracas), horse gear, bundles of arrows (the inventory only knows single ones).
    void BuildGifts() {
        // Copies for scenes and tests, which lack the tag CanGetPouch: the inventory won't take them. Then two
        // more Master Swords, and the Snow Boots that are only lent to him.
        static constexpr const char* kNotReal[] = {"Weapon_Sword_056", "Weapon_Sword_071", "Weapon_Sword_072", "Weapon_Sword_500", "Weapon_Sword_501",
                                                   "Weapon_Spear_080", "Weapon_Bow_080", "Weapon_Sword_080", "Weapon_Sword_081", "Armor_140_Lower"};
        static constexpr const char* kArrowNames[][2] = {{"NormalArrow", "Arrow"}, {"FireArrow", "Fire Arrow"}, {"IceArrow", "Ice Arrow"},
                                                         {"ElectricArrow", "Shock Arrow"}, {"BombArrow_A", "Bomb Arrow"}, {"AncientArrow", "Ancient Arrow"}};
        static constexpr uint16_t kSpecialOrder[] = {kParagliderItem, kOrbItem,       kHeartItem,     kStaminaItem, kSeedItem,    kHintItem,
                                                     kFirstSlot,      kFirstSlot + 1, kFirstSlot + 2, kSpecials[3], kSpecials[4], kSpecials[5],
                                                     kSpecials[6],    kBoosts[0],     kBoosts[1],     kBoosts[2],   kBoosts[3],   kFirstSoul,
                                                     kFirstSoul + 1,  kFirstSoul + 2, kFirstSoul + 3};
        const Run& run = *m_W.run;
        const Spoiler::Names& names = *m_W.names;
        m_GiftAll = 0; m_Ask = m_Waiting = false;
        for (unsigned a = 0; a < kAbilityCount; ++a)           // the others he can do anyway
            if (IsAbilityIn(run.values[Id::LinkAbilities], static_cast<Ability>(a), run.logic))
                AddGift(kAbilities, kItemNames[kFirstAbility + a], kFirstAbility + a, m_Name[kFirstAbility + a].s);
        for (uint16_t i : kSpecialOrder)
            if (i != kHintItem || run.values[Id::HintCurrency] == Val::HintsShards) AddGift(kSpecial, kItemNames[i], i, m_Name[i].s);
        for (unsigned i = 0; i < kItemCount; ++i) if (StartsWith(kItemNames[i], "PutRupee_")) AddGift(kSpecial, kItemNames[i], i, m_Name[i].s);
        const unsigned sorted = m_GiftAll;                     // up to here in this order
        AddGift(kWeapons, "Weapon_Sword_502", ItemNamed("Weapon_Sword_502"), m_Name[ItemNamed("Weapon_Sword_502")].s);
        for (const auto& a : kArrowNames) AddGift(kBows, a[0], kNoItem, a[1]);
        for (unsigned r = 0; r < GearTable::kRowCount; ++r) {
            const GearTable::Row& row = GearTable::kRows[r];
            bool real = !row.level && (names.ok ? names.stats[r].n > 0 : !StartsWith(row.name, "Armor_Default"));
            for (const char* n : kNotReal) real &= !Eq(row.name, n);
            if (!real || Eq(row.name + Len(row.name) - 2, "_B")) continue;                     // _B: a hood, worn down
            const Group group = row.kind <= GearTable::Spear    ? kWeapons
                                : row.kind == GearTable::Bow    ? kBows
                                : row.kind == GearTable::Shield ? kShields
                                                                : kArmor;
            AddGift(group, row.name, kNoItem, Plain([&](Spoiler::Text& t) { if (names.stats[r].n) t.Game(names.stats[r]); else t.Add(row.name); }).s);
        }
        for (unsigned i = 0; i < kItemCount; ++i) if (StartsWith(kItemNames[i], "Item_")) AddGift(kStuff, kItemNames[i], i, m_Name[i].s);
        for (unsigned t = 0; t < Loose::kThingCount; ++t)
            if (m_ThingItem[t] == kItemCount + t && StartsWith(Loose::ThingName(t), "Item_"))
                AddGift(kStuff, Loose::ThingName(t), kNoItem, m_Name[kItemCount + t].s);
        for (unsigned i = 0; i < m_GiftAll; ++i) m_GiftOrder[i] = static_cast<uint16_t>(i);
        Sort(m_GiftOrder + sorted, m_GiftAll - sorted, [&](uint16_t a, uint16_t b) {
            if (m_Gift[a].group != m_Gift[b].group) return m_Gift[a].group < m_Gift[b].group;
            const int d = CompareNames(m_Gift[a].name.s, m_Gift[b].name.s);
            return d ? d < 0 : a < b;
        });
        FilterGifts();
    }
    void FilterGifts() {                // a search looks through all groups
        m_GiftCount = 0;
        for (unsigned i = 0; i < m_GiftAll; ++i) {
            const Gift& g = m_Gift[m_GiftOrder[i]];
            if (m_GiftSearch.n ? Contains(g.name.s, m_GiftSearch.s) : g.group == m_Group) m_Gifts[m_GiftCount++] = m_GiftOrder[i];
        }
        if (m_GiftCur >= static_cast<int>(m_GiftCount)) m_GiftCur = m_GiftTop = 0;
    }
    bool Owned(const Gift& g) const { return g.item < kItemCount && OnlyOne(g.item) && m_W.have[g.item]; }
    static bool Stacks(const Gift& g) {
        return g.group == kStuff || (g.group == kBows && !StartsWith(g.actor, "Weapon_")) || (g.group == kSpecial && !OnlyOne(g.item));
    }

    // ---- pages ------------------------------------------------------------

    bool GivePage(const Pad& p) {
        MoveCursor(p, m_GiftCur, m_GiftTop, static_cast<int>(m_GiftCount));
        if ((p.left || p.right) && !m_GiftSearch.n) {
            m_Group = static_cast<uint8_t>((m_Group + (p.right ? 1 : kGroups - 1)) % kGroups);
            m_GiftCur = m_GiftTop = 0;
            FilterGifts(); Play(Sfx::Page);
            return true;
        }
        if (p.y) { m_Typing = Typing::GiftSearch; OpenKeys("Find an item", m_GiftSearch.s, 16, false); return true; }
        if ((!p.a && !p.x) || !m_GiftCount || m_Waiting) return true;
        const Gift& g = m_Gift[m_Gifts[m_GiftCur]];
        m_Order.names = 0; m_Order.times = 1;
        m_OrderText.Clear().Add(g.name.s);
        if (p.x && g.group == kAbilities) {
            for (unsigned i = 0; i < m_GiftAll; ++i)
                if (m_Gift[i].group == kAbilities && !Owned(m_Gift[i])) m_Order.name[m_Order.names++] = m_Gift[i].actor;
            if (!m_Order.names) { Refuse("You already have all of them"); return true; }
            m_OrderText.Clear().Add("all of Link's abilities");
        } else {
            if (p.x && !Stacks(g)) return true;
            if (Owned(g)) { Refuse("You already have it"); return true; }
            m_Order.name[m_Order.names++] = g.actor;
            if (p.x) { m_Order.times = kMany; m_OrderText.Add(" x").Num(kMany); }
        }
        m_Ask = m_Waiting = true;
        Play(Sfx::Decide);
        return true;
    }

    void AskWarp(const float (&to)[3]) {
        m_Back = true; m_BackMap = m_W.map;
        for (int i = 0; i < 3; ++i) { m_BackPos[i] = m_W.pos[i]; m_WarpTo[i] = to[i]; }
        m_Warp = true;
        Play(Sfx::Decide);
    }

    void TurnPage(const Pad& p, int& cur, int& top, int rows) {
        if (!p.left && !p.right) return;
        const int to = cur + (p.right ? kVisible : -kVisible);
        cur = to < 0 || !rows ? 0 : to >= rows ? rows - 1 : to;
        top = cur - kVisible / 2 < 0 ? 0 : cur - kVisible / 2;
        Play(Sfx::Cursor);
    }
    bool RoutePage(const Pad& p) {
        MoveCursor(p, m_StepCur, m_StepTop, static_cast<int>(m_Route.count));
        TurnPage(p, m_StepCur, m_StepTop, static_cast<int>(m_Route.count));
        if (!p.a || !m_Route.count) return true;
        float to[3] = {};
        unsigned gate;
        return WarpBy(WayToStep(m_Route.list[m_StepCur], to, gate), to);
    }

    bool ItemPage(const Pad& p) {
        MoveCursor(p, m_ItemCur, m_ItemTop, static_cast<int>(m_ItemCount));
        TurnPage(p, m_ItemCur, m_ItemTop, static_cast<int>(m_ItemCount));
        if (p.y) { m_Typing = Typing::Search; OpenKeys("Find an item", m_Search.s, 16, false); return true; }
        if (p.x && m_Search.n) { m_Search.Clear(); Filter(); Play(Sfx::Cancel); return true; }
        if (p.a && m_ItemCount) { BuildPlaces(m_Items[m_ItemCur]); m_Level = 1; Play(Sfx::Decide); }
        return true;
    }
    bool PlacePage(const Pad& p) {
        MoveCursor(p, m_PlaceCur, m_PlaceTop, static_cast<int>(m_PlaceCount));
        if (!p.a || !m_PlaceCount) return true;
        float to[3] = {}; unsigned gate;
        return WarpBy(WayTo(m_Found[m_PlaceCur].place, to, gate), to);
    }
    bool WarpBy(Way way, const float (&to)[3]) {               // false: the menu closes
        switch (way) {
            case Way::Direct: case Way::Entrance: case Way::DlcShrine: AskWarp(to); return false;
            case Way::LeaveFirst: Refuse("Leave this place first"); break;
            case Way::EnterBeast: Refuse("Only its own entrance leads there"); break;
            case Way::Arrived: Refuse("You are already there"); break;
            case Way::None: Refuse("There is no spot to warp to"); break;
        }
        return true;
    }

    void UsePosition() { for (int i = 0; i < 3; ++i) m_Edit[i] = Clamp(i, m_W.pos[i]); }
    static float Clamp(int axis, float v) {
        const float lo = axis == 1 ? -500.0f : axis == 0 ? -5000.0f : -4000.0f, hi = axis == 1 ? 3000.0f : -lo;
        if (!(v >= lo)) return lo;       // also NaN
        return v > hi ? hi : v;
    }
    bool PositionPage(const Pad& p) {
        MoveCursor(p, m_PosCur, m_PosTop, kPositionRows);
        if (m_PosCur < 3) {
            if (p.left || p.right) {     // faster the longer it is held
                const unsigned held = m_Held[p.right ? 3 : 2];
                const float step = held > 150 ? 100.0f : held > 60 ? 10.0f : 1.0f;
                m_Edit[m_PosCur] = Clamp(m_PosCur, m_Edit[m_PosCur] + (p.right ? step : -step));
                Play(Sfx::Cursor);
            }
            if (p.a) {
                static const char* const kTitle[3] = {"X  (west - east)", "Y  (height)", "Z  (north - south)"};
                m_Typing = Typing::Number;
                OpenKeys(kTitle[m_PosCur], "", 8, false, 0);
            }
            return true;
        }
        if (!p.a) return true;
        if (m_PosCur == kUseCurrent) { UsePosition(); Note("Copied Link's position"); Play(Sfx::Decide); return true; }
        if (m_PosCur == kGo) { AskWarp(m_Edit); return false; }
        if (!CanGoBack()) { Refuse(m_Back ? "The last spot is on another map" : "You haven't warped yet"); return true; }
        const float to[3] = {m_BackPos[0], m_BackPos[1] + 0.5f, m_BackPos[2]};
        AskWarp(to);
        return false;
    }
    bool CanGoBack() const {        // field names change with the map square, so only "inside where" counts
        return m_Back && (IsInside(m_W.map.s) || IsInside(m_BackMap.s) ? Eq(m_W.map.s, m_BackMap.s) : true);
    }

    bool PinPage(const Pad& p) {
        MoveCursor(p, m_PinCur, m_PinTop, static_cast<int>(m_W.pinCount));
        if (!p.a || !m_W.pinCount) return true;
        if (IsInside(m_W.map.s)) { Refuse("Leave this place first"); return true; }
        const float* pin = m_W.pins[m_Pin[m_PinCur]];
        const float to[3] = {pin[0], pin[1] + 1.0f, pin[2]};
        AskWarp(to);
        return false;
    }

    void FinishTyping() {
        const char* const typed = Typed();
        if (m_Typing == Typing::Search) {
            m_Search.Clear().Add(typed);
            m_ItemCur = m_ItemTop = 0;
            Filter();
        } else if (m_Typing == Typing::GiftSearch) {
            m_GiftSearch.Clear().Add(m_Field.s);
            m_GiftCur = m_GiftTop = 0;
            FilterGifts();
        } else {
            float v;
            if (!Number(m_Field.s, v)) { Refuse("Type a number, like -1032.5"); return; }
            m_Edit[m_PosCur] = Clamp(m_PosCur, v);
        }
        m_Typing = Typing::None;
        Play(Sfx::Decide);
    }
    static bool Number(const char* s, float& out) {
        const bool minus = *s == '-';
        if (minus) ++s;
        float v = 0, unit = 0;
        bool any = false;
        for (; *s; ++s) {
            if (*s == '.' && unit == 0) { unit = 1; continue; }
            if (*s < '0' || *s > '9') return false;
            any = true;
            if (unit == 0) v = v * 10 + static_cast<float>(*s - '0');
            else { unit *= 0.1f; v += unit * static_cast<float>(*s - '0'); }
        }
        out = minus ? -v : v;
        return any;
    }

    // ---- drawing ----------------------------------------------------------

    static Str<16> Far(float m) { Str<16> s; if (m < 1e8f) s.Num(static_cast<int64_t>(m + 0.5f)).Add(" m"); else s.Ch('-'); return s; }

    void DrawRoute(Canvas& c) {
        const Font& f = c.fonts->body;
        SectionTitle(c, "One way through this world, up to Calamity Ganon. This spoils your seed.");
        if (!m_Route.count) return;
        unsigned done = 0;
        for (unsigned i = 0; i < m_Route.count; ++i) done += m_StepDone[i];
        Str<48> t;
        c.Text(f, 640, 179, 25, t.Num(done).Add(" of ").Num(m_Route.count).Add(" steps done").s, Pal::kGold, Align::Center);
        for (int i = m_StepTop; i < static_cast<int>(m_Route.count) && i < m_StepTop + kVisible; ++i) {
            Str<64> name;
            name.Num(i + 1).Add(".  ").Add(Route::Name(*m_W.run, m_Route.list[i]).s);
            const Hints::Answer& a = m_Route.list[i].at;
            ListRow(c, i - m_StepTop, i == m_StepCur, name.s, m_StepDone[i] ? "Done" : a.star ? RegionName(a.spot.region).s : "", !m_StepDone[i]);
        }
        ScrollBar(c, 704, static_cast<int>(m_Route.count), m_StepTop);

        const Route::Step& s = m_Route.list[m_StepCur];
        const Hints::Answer a = Route::Inside(s);
        const int place = PlaceOf(s);
        float y = Side(c, Route::Name(*m_W.run, s).s);
        Str<96> where;
        if (Route::PlaceOf(s)) where.Add(Route::PlaceOf(s));
        else if (place >= 0 && s.goal < Route::kRunes) where.Add(PlaceName(static_cast<unsigned>(place)).s);
        else if (place >= 0 && a.where.type != Hints::Where::Monk) where.Add(PlaceName(static_cast<unsigned>(place)).s);
        else if (a.where.inside >= 0) where.Add(InsideName(static_cast<unsigned>(a.where.inside)).s);
        y = Fact(c, y, Route::From(s), where.s);
        if (a.gate >= 0 && a.gate != a.where.inside) y = Fact(c, y, "Way in", InsideName(static_cast<unsigned>(a.gate)).s);
        if (a.star) y = Fact(c, y, "Region", RegionName(a.spot.region).s);
        const Str<400> takes = Route::Takes(*m_W.run, s);
        c.Text(f, 764, y, 20, "Takes", Pal::kDim);
        y = c.Wrapped(f, 764, y + 21, 23, 422, 27, takes.n ? takes.s : "Nothing special", Pal::kText) + 8;
        if (m_StepDone[m_StepCur]) c.Text(f, 764, y, 23, "Done", Pal::kGold);
        else if (place >= 0 && Taken(static_cast<unsigned>(place))) c.Text(f, 764, y, 23, "Already searched", Pal::kWarn);
    }
    Str<48> RegionName(unsigned region) const {
        return Plain([&](Spoiler::Text& t) { Spoiler::Region(t, *m_W.names, region); });
    }
    Str<48> InsideName(unsigned n) const { return Entrances::IsBeast(n) ? Str<48>().Add(Spoiler::BeastName(n - kMonkCount)) : ShrineName(n); }

    void DrawItems(Canvas& c) {
        const Font& f = c.fonts->body;
        SectionTitle(c, "Everything in this world and where it is. This spoils your seed.");
        if (m_Search.n) {
            Str<64> t; t.Add("Search:  ").Add(m_Search.s);
            c.Text(f, 640, 179, 25, t.s, Pal::kGold, Align::Center);
        }
        if (!m_ItemCount) {
            c.Text(f, 380, kTop + 20, 27, "Nothing by that name", Pal::kDim, Align::Center);
            Side(c, "Find Items");
            return;
        }
        for (int i = m_ItemTop; i < static_cast<int>(m_ItemCount) && i < m_ItemTop + kVisible; ++i) {
            Str<16> n;
            if (m_Taken[m_Items[i]]) n.Num(m_Taken[m_Items[i]]).Add(" / ");
            n.Num(m_Total[m_Items[i]]);
            ListRow(c, i - m_ItemTop, i == m_ItemCur, m_Name[m_Items[i]].s, n.s, m_Taken[m_Items[i]] < m_Total[m_Items[i]]);
        }
        ScrollBar(c, 704, static_cast<int>(m_ItemCount), m_ItemTop);
        const unsigned it = m_Items[m_ItemCur];
        const float y = Side(c, m_Name[it].s);
        Str<48> t; t.Add("In ").Num(m_Total[it]).Add(m_Total[it] == 1 ? " place." : " places.");
        c.Text(f, 764, y, 25, t.s, Pal::kGold);
        t.Clear();
        if (m_Taken[it] == m_Total[it]) t.Add("You have searched all of them."); else t.Add("You have searched ").Num(m_Taken[it]).Add(" of them.");
        c.Text(f, 764, y + 32, 23, t.s, Pal::kText);
        c.Wrapped(f, 764, y + 72, 22, 422, 28, "Press A to see them, nearest first. What you have searched already comes last.", Pal::kDim);
    }

    void DrawPlaces(Canvas& c) {
        const Font& f = c.fonts->body;
        SectionTitle(c, "Every place that holds this item, nearest first.");
        c.Text(f, 640, 179, 27, m_Name[m_Item].s, Pal::kGold, Align::Center);
        for (int i = m_PlaceTop; i < static_cast<int>(m_PlaceCount) && i < m_PlaceTop + kVisible; ++i)
            ListRow(c, i - m_PlaceTop, i == m_PlaceCur, PlaceName(m_Found[i].place).s,
                    Taken(m_Found[i].place) ? "Searched" : Far(m_Found[i].far).s, m_Found[i].far < 1e8f && !Taken(m_Found[i].place));
        ScrollBar(c, 704, static_cast<int>(m_PlaceCount), m_PlaceTop);
        if (!m_PlaceCount) return;

        const unsigned place = m_Found[m_PlaceCur].place;
        float y = Side(c, PlaceName(place).s);
        unsigned was = kNoItem;
        int region = -1;
        if (place < kChestCount) {
            const ChestPlaces::Row& r = ChestPlaces::kRows[place];
            region = r.region; was = kChests[r.chest].item;
            const float at[3] = {static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.z)};
            y = Fact(c, y, "Position", Coordinates(at).s);
        } else if (place < Places::kOldMan) {
            const unsigned s = place - kChestCount;
            was = SpotVanilla(s);
            if (MonkShrine(s) >= 0) region = ChestPlaces::kShrines[MonkShrine(s)].region;
            if (IsKorok(s)) {
                const KorokTable::Korok& k = KorokTable::kKoroks[s - kFirstKorok];
                region = k.region;
                const float at[3] = {static_cast<float>(k.x), static_cast<float>(k.y), static_cast<float>(k.z)};
                y = Fact(c, y, "Position", Coordinates(at).s);
            }
        } else if (place == Places::kOldMan) {
            was = kParagliderItem;
        } else {
            const Loose::Spot& s = Lying(place);
            region = s.region; was = m_ThingItem[s.was];
            const float at[3] = {static_cast<float>(s.x), static_cast<float>(s.y), static_cast<float>(s.z)};
            y = Fact(c, y, "Position", Coordinates(at).s);
        }
        if (region >= 0) y = Fact(c, y, "Region", Plain([&](Spoiler::Text& t) { Spoiler::Region(t, *m_W.names, static_cast<unsigned>(region)); }).s);
        if (was < kAllItems) y = Fact(c, y, "In the original game", m_Name[was].s);
        float to[3]; unsigned gate = 0;
        const char* how = "";
        Str<200> way;
        switch (WayTo(place, to, gate)) {
            case Way::Direct:
                how = place < kChestCount    ? "A warp puts you on top of the chest."
                      : place < Places::kOldMan ? "A warp puts you where the Korok hides."
                      : place < Places::kFirstWild   ? "A warp puts you right where it lies."
                                             : "A warp takes you to one of them. The others are close by.";
                break;
            case Way::Entrance:
                if (m_Gates.to[gate] == gate) way.Add("A warp takes you to the shrine's entrance. ");
                else way.Add("The way in is ").Add(ShrineName(gate).s).Add("'s entrance. A warp takes you there. ");
                how = way.Add(place < kChestCount ? "Go in and open this menu again to warp to the chest." : "Finish the shrine to get it.").s;
                break;
            case Way::LeaveFirst: how = "On another map. Leave this place first."; break;
            case Way::EnterBeast:
                way.Add("The way in is ").Add(Spoiler::BeastName(gate - kMonkCount)).Add("'s entrance. ");
                how = way.Add(place < kChestCount ? "Once inside, open this menu again to warp to the chest." : "Finish the shrine to get it.").s;
                break;
            case Way::DlcShrine: how = "A shrine of the DLC. A warp takes you to where it stands, but it only appears during the Champions' Ballad."; break;
            case Way::Arrived: how = "You are in this shrine. The monk is at the end."; break;
            case Way::None: how = "Part of the story, so there is no spot to warp to."; break;
        }
        if (place >= kChestCount + kFirstStatue && place < kChestCount + kFirstChampion) how = "Any Goddess Statue, for four Spirit Orbs.";
        c.Wrapped(f, 764, y + 6, 22, 422, 28, how, Pal::kDim);
    }

    void DrawPosition(Canvas& c) {
        SectionTitle(c, "Put Link anywhere on the current map.");
        static const char* const kNames[kPositionRows] = {"X  (west - east)", "Y  (height)", "Z  (north - south)",
                                                          "Move There", "Use Current Position", "Go Back to Last Spot"};
        for (int i = 0; i < kPositionRows; ++i)
            ListRow(c, i, i == m_PosCur, kNames[i], i < 3 ? Fixed(m_Edit[i]).s : "", i != kGoBack || CanGoBack());
        static const char* const kHelp[kPositionRows] = {
            "Left and Right change it, faster the longer you hold. A types a number.", nullptr, nullptr,
            "Moves Link to the X, Y and Z on the left. Too low puts him under the ground: when in doubt, go higher.",
            "Copies where Link is now into X, Y and Z.", "Returns to where you were before the last warp."};
        float y = Side(c, "Link Is At");
        y = Fact(c, y, "Position", Coordinates(m_W.pos).s);
        y = Fact(c, y, "Map", m_W.map.n ? m_W.map.s : "Unknown");
        if (CanGoBack()) y = Fact(c, y, "Last spot", Coordinates(m_BackPos).s);
        c.Wrapped(c.fonts->body, 764, y + 6, 22, 422, 28, kHelp[m_PosCur < 3 ? 0 : m_PosCur], Pal::kDim);
    }

    void DrawPins(Canvas& c) {
        SectionTitle(c, "Jump to a pin or stamp you placed on the map.");
        for (int i = m_PinTop; i < static_cast<int>(m_W.pinCount) && i < m_PinTop + kVisible; ++i) {
            const float* p = m_W.pins[m_Pin[i]];
            ListRow(c, i - m_PinTop, i == m_PinCur, Coordinates(p).s, Far(Distance(m_W.pins[m_Pin[i]])).s);
        }
        ScrollBar(c, 704, static_cast<int>(m_W.pinCount), m_PinTop);
        const float y = Side(c, "Map Pins");
        c.Wrapped(c.fonts->body, 764, y, 23, 422, 29,
                  m_W.pinCount ? "Nearest first. Press A to warp." : "You have no pins or stamps. Place one on the map, then open this menu again.", Pal::kDim);
    }

    void DrawGifts(Canvas& c) {
        const Font& f = c.fonts->body;
        SectionTitle(c, "Put anything straight into your inventory. Left and Right change the group.");
        Str<64> t;
        if (m_GiftSearch.n) t.Add("Search:  ").Add(m_GiftSearch.s); else t.Add("<    ").Add(kGroupNames[m_Group]).Add("    >");
        c.Text(f, 640, 179, 25, t.s, Pal::kGold, Align::Center);
        if (!m_GiftCount) {
            c.Text(f, 380, kTop + 20, 27, m_GiftSearch.n ? "Nothing by that name" : "Nothing to give", Pal::kDim, Align::Center);
            const float y = Side(c, "Give Items");
            if (!m_GiftSearch.n) c.Wrapped(f, 764, y, 23, 422, 29, "None of Link's abilities is an item in this run. He can do everything.", Pal::kDim);
            return;
        }
        for (int i = m_GiftTop; i < static_cast<int>(m_GiftCount) && i < m_GiftTop + kVisible; ++i) {
            const Gift& g = m_Gift[m_Gifts[i]];
            ListRow(c, i - m_GiftTop, i == m_GiftCur, g.name.s, Owned(g) ? "Have" : g.group == kAbilities ? "Missing" : "");
        }
        ScrollBar(c, 704, static_cast<int>(m_GiftCount), m_GiftTop);
        const Gift& g = m_Gift[m_Gifts[m_GiftCur]];
        float y = Side(c, g.name.s);
        y = Fact(c, y, "Group", kGroupNames[g.group]);
        Str<200> about;
        if (g.item < kItemCount && IsOwn(g.item)) for (const char16_t* d = Own(g.item).desc; *d; ++d) about.Ch(*d == '\n' ? ' ' : static_cast<char>(*d));
        else if (g.group == kWeapons || g.group == kShields || (g.group == kBows && !Stacks(g))) about.Add("Needs a free place in the inventory.");
        else if (g.group == kArmor) about.Add("Not upgraded yet.");
        else if (g.item == kHeartItem) about.Add("One more heart, up to 30.");
        else if (g.item == kStaminaItem) about.Add("A fifth of a stamina wheel, up to three wheels.");
        if (about.n) c.Wrapped(f, 764, y + 4, 23, 422, 29, about.s, Pal::kText);
        c.Wrapped(f, 764, kTop + 290, 22, 422, 28, "It comes without a scene. Chests and rewards stay as they are, so you can find it a second time.",
                  Pal::kDim);
    }

    void DrawFooter(Canvas& c) {
        H h[5] = {}; int n = 0;
        if (m_Typing == Typing::None) {
            if (m_Tab == kFind && !m_Level) {
                h[n++] = {Icon::A, "Places"}; h[n++] = {Icon::Y, "Search"};
                if (m_Search.n) h[n++] = {Icon::X, "Show All"};
            } else if (m_Tab == kGive) {
                if (m_GiftCount) {
                    const Gift& g = m_Gift[m_Gifts[m_GiftCur]];
                    h[n++] = {Icon::A, "Give"};
                    if (g.group == kAbilities) h[n++] = {Icon::X, "Give All"}; else if (Stacks(g)) h[n++] = {Icon::X, "Give 10"};
                }
                h[n++] = {Icon::Y, "Search"};
            } else if (m_Tab == kRoute) {
                h[n++] = {Icon::A, "Warp"}; h[n++] = {Icon::LeftRight, "Page"};
            } else if (m_Tab == kPosition) h[n++] = {Icon::A, m_PosCur < 3 ? "Type" : "Select"};
            else h[n++] = {Icon::A, "Warp"};
            h[n++] = {Icon::B, (m_Tab == kFind && m_Level) || (m_Tab == kGive && m_GiftSearch.n) ? "Back" : "Close"};
        }
        Footer(c, h, n);
    }

    struct Found { float far; uint16_t place; Way way; };
    DebugWorld m_W{};
    unsigned m_Tab = kRoute, m_Level = 0, m_ItemCount = 0, m_PlaceCount = 0, m_Item = 0;
    int m_ItemCur = 0, m_ItemTop = 0, m_PlaceCur = 0, m_PlaceTop = 0, m_PosCur = 0, m_PosTop = 0, m_PinCur = 0, m_PinTop = 0;
    bool m_Opened = false, m_Warp = false, m_Back = false;
    Typing m_Typing = Typing::None;
    Str<24> m_Search;
    Str<32> m_BackMap;
    Entrances::Map m_Gates = {};
    float m_Edit[3] = {}, m_WarpTo[3] = {}, m_BackPos[3] = {};
    Str<48> m_Name[kAllItems];
    uint16_t m_Total[kAllItems] = {}, m_Taken[kAllItems] = {}, m_Items[kAllItems] = {}, m_ThingItem[Loose::kThingCount] = {};
    uint8_t m_Pin[kMaxPins] = {};
    uint16_t m_At[Places::kCount] = {};             // ItemAt, as of the last Open
    Found m_Found[Places::kCount] = {};
    Route::Steps m_Route = {};
    bool m_StepDone[Route::kGoals] = {};
    int m_StepCur = 0, m_StepTop = 0;
    Gift m_Gift[kMaxGifts] = {};
    uint16_t m_GiftOrder[kMaxGifts] = {}, m_Gifts[kMaxGifts] = {};      // all of them sorted; those on the page
    unsigned m_GiftAll = 0, m_GiftCount = 0;
    int m_GiftCur = 0, m_GiftTop = 0;
    uint8_t m_Group = kAbilities;
    Str<24> m_GiftSearch;
    Order m_Order = {};
    Str<64> m_OrderText;
    bool m_Ask = false, m_Waiting = false;      // for the game to take the order; for its answer
};

}  // namespace Rando::Ui
