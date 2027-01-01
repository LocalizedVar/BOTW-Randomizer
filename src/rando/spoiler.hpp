#pragma once
// The spoiler log: a whole run as one text file, for people and for tools.
//
// FORMAT 1. A part starts with [NAME], then one line with the names of its columns, then one line per entry, columns separated by '|' with spaces
// around them; the part ends with an empty line. A cell can be empty, and a part with nothing to tell is left out. Tools: go by the names of parts
// and columns, ignore what you don't know (later versions append both), and trim every cell. UTF-8, no '|' in names. Reader: shuffle.py read_log().
//
// Names are the game's own, read from the player's RomFS when the file is written. Without them the game's internal names are used.
// No game access here: title_menu.hpp does the reading and writing, and tests/spoiler_test.cpp runs the same code on a PC.
#include <cstdint>
#include "chest_places.hpp"
#include "effects.hpp"
#include "entrances.hpp"
#include "hints.hpp"
#include "loose_items.hpp"
#include "route.hpp"
#include "run_state.hpp"
#include "shops.hpp"
#include "stats.hpp"
#include "ui_widgets.hpp"

namespace Rando::Spoiler {

using Ui::impl::View;

inline constexpr const char* kPacks[][2] = {
    {"Pack/Bootup_USen.pack", "Message/Msg_USen.product.ssarc"},
    {"Pack/Bootup_EUen.pack", "Message/Msg_EUen.product.ssarc"},
};
inline constexpr uint32_t kPackMax = 5u << 19;            // 2.5 MB; the 1.9.0 file is 1.9 MB
inline constexpr uint32_t kMessageMax = 7u << 20;         // unpacked: 6.3 MB
inline constexpr uint32_t kFormat = 1;

struct Names {
    View place[ChestPlaces::kPlaceCount];                 // UTF-16 text, or empty
    View tower[ChestPlaces::kBeastRegion];
    View item[kItemCount];
    View drop[EnemyTable::kDropCount];
    View near[EnemyTable::kPlaceCount];
    View enemy[Enemies::kSpeciesCount][4];
    View gear[Loose::kGearCount];
    View lying[Loose::kPlaceCount];
    View stats[Stats::kRowCount];
    View food[Effects::kFoodCount], piece[Effects::kPieceCount];
    View seller[Shops::kSellerCount], shop[Shops::kPlaceCount], ware[Shops::kWareCount], sold[Shops::kGoodCount];
    bool ok;
};

// The text of `label` in an MSBT file (UTF-16, up to the end of its slot).
inline View Message(const View& f, const char* label) {
    const View none{f.p, 0};
    if (!f.Tag(0, "MsgS")) return none;
    View lbl = none, txt = none;
    uint64_t p = 0x20;
    for (unsigned i = 0, n = f.U16(0x0e); i < n && f.Has(p, 16); ++i) {
        const uint32_t size = f.U32(p + 4);
        if (f.Tag(p, "LBL1")) lbl = f.Sub(p + 16, size);
        if (f.Tag(p, "TXT2")) txt = f.Sub(p + 16, size);
        p = (p + 16 + size + 15) & ~uint64_t{15};
    }
    const uint32_t buckets = lbl.U32(0), count = txt.U32(0);
    if (!buckets || !count) return none;
    uint32_t h = 0;
    for (const char* c = label; *c; ++c) h = h * 0x492 + static_cast<uint8_t>(*c);
    const uint64_t b = 4 + 8 * static_cast<uint64_t>(h % buckets);
    uint64_t q = lbl.U32(b + 4);
    const unsigned len = Len(label);
    for (uint32_t k = lbl.U32(b); k && lbl.Has(q, 1); --k) {
        const unsigned n = lbl.U8(q);
        bool same = n == len;
        for (unsigned i = 0; same && i < n; ++i) same = lbl.U8(q + 1 + i) == static_cast<uint8_t>(label[i]);
        if (!same) { q += 5 + n; continue; }
        const uint32_t i = lbl.U32(q + 1 + n);
        if (i >= count) return none;
        const uint64_t from = txt.U32(4 + 4 * static_cast<uint64_t>(i));
        const uint64_t to = i + 1 < count ? txt.U32(8 + 4 * static_cast<uint64_t>(i)) : txt.n;
        return to > from ? txt.Sub(from, to - from) : none;
    }
    return none;
}

// `scratch` must stay untouched for as long as `out` is used.
inline bool LoadNames(Names& out, const View& pack, const char* archive, uint8_t* scratch, uint32_t cap) {
    out = Names{};
    const View packed = Ui::impl::SarcFile(pack, archive);
    const uint32_t n = packed.n ? Ui::impl::Yaz0(packed.p, packed.n, scratch, cap) : 0;
    if (!n) return false;
    const View msg = Ui::impl::Archive(scratch, n);
    const View places = Ui::impl::SarcFile(msg, "StaticMsg/LocationMarker.msbt");
    const View shrines = Ui::impl::SarcFile(msg, "StaticMsg/Dungeon.msbt");       // those of the DLC
    for (unsigned i = 0; i < ChestPlaces::kPlaceCount; ++i) {
        out.place[i] = Message(places, ChestPlaces::kPlaceLabels[i]);
        if (!out.place[i].n) out.place[i] = Message(shrines, ChestPlaces::kPlaceLabels[i]);
    }
    for (unsigned i = 0; i < EnemyTable::kPlaceCount; ++i) {
        out.near[i] = Message(places, EnemyTable::kPlaceLabels[i]);
        if (!out.near[i].n) out.near[i] = Message(shrines, EnemyTable::kPlaceLabels[i]);
    }
    for (unsigned i = 0; i < Shops::kPlaceCount; ++i) out.shop[i] = Message(places, Shops::kPlaceLabels[i]);
    for (unsigned i = 0; i < Loose::kPlaceCount; ++i) out.lying[i] = Message(places, Loose::kPlaceLabels[i]);
    for (unsigned i = 0; i < ChestPlaces::kBeastRegion; ++i) {
        Str<16> t; t.Add("Tower").Ch(i < 9 ? '0' : '1').Ch(static_cast<char>('0' + (i + 1) % 10));
        out.tower[i] = Message(places, t.s);
    }
    // Item names are spread over ActorType/*.msbt by kind: try them all.
    const uint32_t sfat = msg.U16(4), data = msg.U32(0x0c), files = msg.U16(sfat + 6);
    const uint64_t sfnt = sfat + 12 + 16 * static_cast<uint64_t>(files) + 8;
    for (uint32_t f = 0; f < files; ++f) {
        const uint64_t e = sfat + 12 + 16 * static_cast<uint64_t>(f);
        const uint64_t name = sfnt + 4 * static_cast<uint64_t>(msg.U32(e + 4) & 0xffffff);
        bool actor = true;
        for (unsigned i = 0; actor && "ActorType/"[i]; ++i) actor = msg.U8(name + i) == static_cast<uint8_t>("ActorType/"[i]);
        const uint32_t from = msg.U32(e + 8), to = msg.U32(e + 12);
        if (!actor || to <= from) continue;
        const View file = msg.Sub(static_cast<uint64_t>(data) + from, to - from);
        auto find = [&](View& v, const char* actor) {
            if (v.n) return;
            Str<64> label; label.Add(actor).Add("_Name");
            v = Message(file, label.s);
        };
        for (unsigned i = 0; i < kItemCount; ++i) find(out.item[i], kItemNames[i]);
        for (unsigned i = 0; i < EnemyTable::kDropCount; ++i) find(out.drop[i], EnemyTable::kDrops[i].name);
        for (unsigned i = 0; i < Loose::kGearCount; ++i) find(out.gear[i], Loose::kGear[i].name);
        for (unsigned i = 0; i < Stats::kRowCount; ++i) find(out.stats[i], Stats::kRows[i].name);
        for (unsigned i = 0; i < Effects::kFoodCount; ++i) find(out.food[i], Effects::kFoods[i].name);
        for (unsigned i = 0; i < Effects::kPieceCount; ++i) find(out.piece[i], Effects::kPieces[i].name);
        for (unsigned i = 0; i < Shops::kSellerCount; ++i) find(out.seller[i], Shops::kSellers[i].actor);
        for (unsigned i = 0; i < Shops::kWareCount; ++i) find(out.ware[i], Shops::kWares[i].item);
        for (unsigned i = 0; i < Shops::kGoodCount; ++i) if (Shops::FindWare(Shops::kGoods[i].was) < 0) find(out.sold[i], Shops::kGoods[i].item);
        for (unsigned i = 0; i < Enemies::kSpeciesCount; ++i)
            for (unsigned r = 0; r < 4; ++r) find(out.enemy[i][r], Enemies::kSpecies[i].name[r]);
    }
    out.ok = true;
    return true;
}

// ---- writing --------------------------------------------------------------

class Text {
public:
    Text(char* out, uint32_t cap) : m_Out(out), m_Cap(cap) {}
    uint32_t Size() const { return m_Full ? 0 : m_N; }

    Text& Ch(char c) {
        if (m_N < m_Cap) m_Out[m_N++] = c; else m_Full = true;
        if (c == '\n') m_Col = 0; else if ((static_cast<uint8_t>(c) & 0xC0) != 0x80) ++m_Col;
        return *this;
    }
    Text& Add(const char* s) { while (s && *s) Ch(*s++); return *this; }
    Text& Num(int64_t v) { Str<24> s; s.Num(v); return Add(s.s); }
    Text& Line() { return Ch('\r').Ch('\n'); }
    Text& To(unsigned col) { do Ch(' '); while (m_Col < col); return *this; }
    Text& Bar(unsigned col) { return To(col).Ch('|').Ch(' '); }          // the next column begins
    Text& Part(const char* name) { return Line().Ch('[').Add(name).Ch(']').Line(); }
    // UTF-16 game text as UTF-8, without its control codes.
    Text& Game(const View& v) {
        for (uint32_t i = 0; i + 1 < v.n; i += 2) {
            uint32_t c = v.U16(i);
            if (!c) break;
            if (c == 0x0e) { i += 6 + v.U16(i + 6); continue; }     // tag: group, type, size, data
            if (c == 0x0f) { i += 4; continue; }                    // end tag: group, type
            if (c < 0x20 || (c >= 0xd800 && c < 0xf900)) continue;  // controls, surrogates, icons
            if (c == 0x2019) c = '\'';
            if (c == '|') continue;
            if (c < 0x80) { Ch(static_cast<char>(c)); continue; }
            if (c < 0x800) Ch(static_cast<char>(0xc0 | (c >> 6)));
            else { Ch(static_cast<char>(0xe0 | (c >> 12))); Ch(static_cast<char>(0x80 | ((c >> 6) & 63))); }
            Ch(static_cast<char>(0x80 | (c & 63)));
        }
        return *this;
    }

private:
    char* m_Out;
    uint32_t m_Cap, m_N = 0;
    unsigned m_Col = 0;
    bool m_Full = false;
};

inline void Item(Text& t, const Names& names, unsigned item) {
    // Items the game's text files have no name for, or one with its color in it.
    static constexpr const char* kOwn[][2] = {
        {"PlayerStole2", "Paraglider"}, {"Obj_AncientArrow_A_01", "Ancient Arrow"}, {"Obj_BombArrow_A_01", "Bomb Arrow"},
        {"Obj_DungeonClearSeal", "Spirit Orb"}, {"Obj_HeartUtuwa_A_01", "Heart Container"}, {"Obj_StaminaUtuwa_A_01", "Stamina Vessel"},
        {"Obj_HeroSoul_Rito", "Revali's Gale"}, {"Obj_HeroSoul_Zora", "Mipha's Grace"}, {"Obj_HeroSoul_Goron", "Daruk's Protection"},
        {"Obj_HeroSoul_Gerudo", "Urbosa's Fury"}, {"Obj_DLC_HeroSoul_Rito", "Revali's Gale +"}, {"Obj_DLC_HeroSoul_Zora", "Mipha's Grace +"},
        {"Obj_DLC_HeroSoul_Goron", "Daruk's Protection +"}, {"Obj_DLC_HeroSoul_Gerudo", "Urbosa's Fury +"},
    };
    if (item >= kItemCount) { t.Add("(nothing)"); return; }
    if (IsOwn(item)) { t.Add(OwnName(item).s); return; }
    for (const auto& o : kOwn) if (Eq(kItemNames[item], o[0])) { t.Add(o[1]); return; }
    if (names.item[item].n) t.Game(names.item[item]); else t.Add(kItemNames[item]);
}
// Anything loose_items.hpp can name.
inline void Thing(Text& t, const Names& names, unsigned thing) {
    const char* actor = Loose::ThingName(thing);
    const View& v = thing < Loose::kGearCount ? names.gear[thing] : names.drop[thing - Loose::kGearCount];
    if (Eq(actor, "Obj_ArrowNormal_A_01")) t.Add("Arrow");
    else if (v.n) t.Game(v);
    else t.Add(actor);
}
inline void Landmark(Text& t, const Names& names, unsigned place) {      // index in Loose::kPlaceLabels
    if (names.lying[place].n) t.Game(names.lying[place]); else t.Add(Loose::kPlaceLabels[place]);
}
inline void LoosePlace(Text& t, const Names& names, const Loose::Spot& s) {
    t.Add("Near ");
    Landmark(t, names, s.place);
}
inline void EnemyName(Text& t, const Names& names, const Enemies::Species& s, unsigned rank) {
    static constexpr const char* kOwn[][2] = {              // the game only names what the Compendium lists
        {"Enemy_Moriblin_Senior_Volcano", "Black Moblin"}, {"Enemy_Bokoblin_Bone_Junior_AllDay", "Stalkoblin"},
        {"Enemy_Giant_Bone_AllDay", "Stalnox"}, {"Enemy_Assassin_Shooter_Junior", "Yiga Archer"},
        {"Enemy_Keese_AllDay", "Keese"}, {"Enemy_Keese_Fire_AllDay", "Fire Keese"},
        {"Enemy_Keese_Ice_AllDay", "Ice Keese"}, {"Enemy_Keese_Electric_AllDay", "Electric Keese"},
    };
    for (const auto& o : kOwn) if (Eq(s.name[rank], o[0])) { t.Add(o[1]); return; }
    const View& v = names.enemy[&s - Enemies::kSpecies][rank];
    const View& base = names.enemy[&s - Enemies::kSpecies][0];
    if (v.n) t.Game(v);
    else if (base.n) t.Add(rank == 1 ? "Medium " : "Big ").Game(base);      // Chuchus
    else t.Add(s.name[rank] + Len("Enemy_"));
}
inline void Region(Text& t, const Names& names, unsigned region) {
    if (region >= ChestPlaces::kBeastRegion) { t.Add("Divine Beasts"); return; }
    View v = names.tower[region];
    if (!v.n) { t.Add("Region ").Num(region + 1); return; }
    uint32_t end = 0;                                       // "Hateno Tower" -> "Hateno"
    for (uint32_t i = 0; i + 1 < v.n && v.U16(i); i += 2) if (v.U16(i) == ' ') end = i;
    if (end) v.n = end;
    t.Game(v);
}
inline void Place(Text& t, const Names& names, const ChestPlaces::Row& r) {
    t.Add(kChests[r.chest].flags & (kShrine | kBeast | kTrial) ? "In " : "Near ");
    if (names.place[r.place].n) t.Game(names.place[r.place]); else t.Add(ChestPlaces::kPlaceLabels[r.place]);
}
inline void Shrine(Text& t, const Names& names, unsigned shrine) {         // up to kShrineCount
    const unsigned place = ChestPlaces::kShrines[shrine].place;
    if (names.place[place].n) t.Game(names.place[place]); else t.Add(ChestPlaces::kPlaceLabels[place]);
}
inline const char* BeastName(unsigned beast) {
    static constexpr const char* kBeasts[kBeastCount] = {"Vah Medoh", "Vah Ruta", "Vah Rudania", "Vah Naboris"};
    return kBeasts[beast];
}
inline void ShrineOrBeast(Text& t, const Names& names, unsigned n) {      // numbered as in entrances.hpp
    if (Entrances::IsBeast(n)) t.Add("Divine Beast ").Add(BeastName(n - kMonkCount)); else Shrine(t, names, n);
}
// ---- the parts ------------------------------------------------------------

// "<region> | <place> | " and "| x | y | z", as most parts have them. X, Y (height) and Z are those of the Position Display; inside
// shrines and Divine Beasts they are counted from the middle of that place.
inline void At(Text& t, unsigned col, int x, int y, int z) { t.Bar(col).Num(x).Bar(col + 8).Num(y).Bar(col + 16).Num(z); }

inline void WriteRun(Text& t, const Run& run) {
    const Version v = Unpack(run.version);
    t.Part("RUN").Add("Name").Bar(22).Add("Value").Line();
    t.Add("Format").Bar(22).Num(kFormat).Line();
    t.Add("Seed").Bar(22).Add(run.seedText).Line();
    t.Add("Race Code").Bar(22).Add(RaceCode(run.values, run.seed, run.logic).s).Line();
    t.Add("Randomizer Version").Bar(22).Num(v.major).Ch('.').Num(v.minor).Ch('.').Num(v.patch).Line();
    t.Add("Logic Version").Bar(22).Num(run.logic).Line();
}
inline void WriteSettings(Text& t, const Run& run) {
    t.Part("KEYWORDS").Add("Section").Bar(22).Add("Words").Line();
    for (unsigned s = 0; s < kSectionCount; ++s) t.Add(kSections[s].title).Bar(22).Add(SectionKeywords(run.values, s).s).Line();
    t.Part("SETTINGS").Add("Section").Bar(22).Add("Setting").Bar(50).Add("Value").Bar(74).Add("In Use").Bar(84).Add("Key").Line();
    for (unsigned s = 0; s < kSectionCount; ++s)
        for (unsigned i = 0; i < kSettingCount; ++i) {
            const SettingInfo& k = kSettings[i];
            if (static_cast<unsigned>(k.section) != s) continue;
            const int val = ClampValue(i, run.values.v[i]);
            t.Add(kSections[s].title).Bar(22).Add(k.name).Bar(50);
            if (k.flags && val) FlagNames(t, k, val); else t.Add(ValueText(i, val).s);
            t.Bar(74).Add(IsRelevant(run.values, i) ? "yes" : "no").Bar(84).Add(k.key).Line();
        }
}

// "<from> | <place> | <way in> | <region>" of an answer. `from`: null for what it is by itself.
inline void WhereTo(Text& t, const Names& names, const Hints::Answer& a, unsigned col, const char* from = nullptr) {
    using W = Hints::Where;
    t.Add(from ? from : Hints::From(a.where.type)).Bar(col);
    if (a.where.type == W::Chest) Place(t, names, ChestPlaces::kRows[a.where.index]);
    else if (a.where.type == W::Korok) { t.Add("Near "); Landmark(t, names, KorokTable::kKoroks[a.where.index].place); }
    else if (a.where.type == W::Statue) t.Add("Trade ").Num(a.where.index + 1);
    else if (a.where.type == W::Quest) t.Add(QuestTable::kQuests[a.where.index].title);
    else if (a.where.type == W::Nowhere) t.Add("Temple of Time");
    else ShrineOrBeast(t, names, static_cast<unsigned>(a.where.inside));
    t.Bar(col + 32);
    if (a.gate >= 0) ShrineOrBeast(t, names, static_cast<unsigned>(a.gate));
    t.Bar(col + 64);
    if (a.star) Region(t, names, a.spot.region);
}

// From waking up to Calamity Ganon. Takes: what to have for it by then, on the safe side.
inline void WriteRoute(Text& t, const Run& run, const Names& names) {
    static Route::Steps s_Steps;                           // too big for the stack of the thread that writes this
    Route::Build(run, s_Steps);
    t.Part("ROUTE").Add("Step").Bar(6).Add("Get").Bar(32).Add("From").Bar(50).Add("Place").Bar(82).Add("Way In").Bar(114).Add("Region").Bar(132).Add("Takes").Line();
    for (unsigned i = 0; i < s_Steps.count; ++i) {
        const Route::Step& s = s_Steps.list[i];
        t.Num(i + 1).Bar(6).Add(Route::Name(run, s).s).Bar(32);
        const char* const place = Route::PlaceOf(s);
        if (!place) WhereTo(t, names, Route::Inside(s), 50, Route::From(s));
        else {
            t.Add(Route::From(s)).Bar(50).Add(place).Bar(82).Bar(114);
            if (s.at.star) Region(t, names, s.at.spot.region);
        }
        t.Bar(132).Add(Route::Takes(run, s).s).Line();
    }
}

// The items hints are about, with where to go for them.
inline void WriteKeyItems(Text& t, const Run& run, const Names& names) {
    const Entrances::Map gates = Entrances::Build(run.values, run.seed);
    t.Part("KEY ITEMS").Add("Item").Bar(24).Add("From").Bar(42).Add("Place").Bar(74).Add("Way In").Bar(106).Add("Region").Line();
    for (unsigned i = 0; i < Hints::kItemHints; ++i) {
        if ((IsAbility(Hints::kItems[i].item) || Hints::kItems[i].item == kMasterSword) && !Hints::Hidden(run, i)) continue;
        const Hints::Answer a = Hints::Ask(run, gates, 0, Hints::kFirstItem + i);
        Item(t, names, Hints::kItems[i].item);
        t.Bar(24);
        WhereTo(t, names, a, 42);
        t.Line();
    }
}

// Which entrance leads where, by the entrance's region.
inline void WriteEntrances(Text& t, const Run& run, const Names& names) {
    if (!Entrances::Shuffled(run.values)) return;
    const Entrances::Map map = Entrances::Build(run.values, run.seed);
    t.Part("ENTRANCES").Add("Region").Bar(18).Add("Entrance").Bar(50).Add("Leads To").Line();
    for (unsigned region = 0; region < ChestPlaces::kBeastRegion; ++region)
        for (unsigned n = 0; n < Entrances::kGateCount; ++n) {
            if (Hints::GateSpot(n).region != region || (Entrances::IsBeast(n) && !Entrances::BeastsShuffled(run.values))) continue;
            Region(t, names, region);
            t.Bar(18); ShrineOrBeast(t, names, n);
            t.Bar(50); ShrineOrBeast(t, names, map.to[n]);
            t.Line();
        }
}

// Everything that isn't in a chest or with a Korok, from the Old Man to the Champions' Ballad: only what isn't the usual.
// The trades count all Goddess Statues together.
inline void WriteRewards(Text& t, const Run& run, const Names& names) {
    static constexpr const char* kFrom[4] = {"Shrine Monk", "Goddess Statue", "Champion", "Divine Beast"};
    bool any = run.placement.paragliderChest >= 0;
    for (unsigned s = 0; s < kSpotCount; ++s) any |= !IsKorok(s) && run.placement.spot[s] < kItemCount;
    if (!any) return;
    t.Part("REWARDS").Add("From").Bar(18).Add("Who").Bar(46).Add("Item").Bar(76).Add("Original").Bar(100).Add("Region").Line();
    if (run.placement.paragliderChest >= 0) {
        t.Add("Old Man").Bar(18).Add("Old Man").Bar(46); Item(t, names, run.placement.oldMan);
        t.Bar(76); Item(t, names, kParagliderItem); t.Bar(100); Region(t, names, 6); t.Line();
    }
    for (unsigned s = 0; s < kSpotCount; ++s) {
        const unsigned item = run.placement.spot[s];
        const int monk = MonkShrine(s);
        if (item >= kItemCount || IsKorok(s)) continue;
        if (IsQuest(s)) {
            t.Add(IsDlcSpot(s) ? "Champions' Ballad" : "Side Quest").Bar(18).Add(QuestTable::kQuests[s - kFirstQuest].title);
            t.Bar(46); Item(t, names, item);
            t.Bar(76); Item(t, names, SpotVanilla(s));
            t.Bar(100).Line();
            continue;
        }
        t.Add(kFrom[monk >= 0 ? 0 : s < kFirstChampion ? 1 : s < kFirstHeart ? 2 : 3]).Bar(18);
        if (monk >= 0) Shrine(t, names, static_cast<unsigned>(monk));
        else if (s < kFirstChampion) t.Add("Trade ").Num(s - kFirstStatue + 1);
        else t.Add(s < kFirstHeart ? kChampionNames[s - kFirstChampion] : BeastName(s - kFirstHeart));
        t.Bar(46); Item(t, names, item);
        t.Bar(76); Item(t, names, SpotVanilla(s));
        t.Bar(100);
        if (monk >= 0) Region(t, names, ChestPlaces::kShrines[monk].region);
        t.Line();
    }
}

// The chests of Master Mode are a part of their own.
inline void WriteChestPart(Text& t, const Run& run, const Names& names, const char* part, uint16_t master) {
    t.Part(part).Add("Region").Bar(18).Add("Place").Bar(52).Add("Item").Bar(82).Add("X").Bar(90).Add("Y").Bar(98).Add("Z").Bar(106).Add("Original").Line();
    for (const auto& r : ChestPlaces::kRows) {
        if (!InWorld(kChests[r.chest], run.values) || (kChests[r.chest].flags & kMaster) != master) continue;
        Region(t, names, r.region);
        t.Bar(18); Place(t, names, r);
        t.Bar(52); Item(t, names, run.placement.item[r.chest]);
        At(t, 82, r.x, r.y, r.z);
        t.Bar(106); Item(t, names, kChests[r.chest].item);
        t.Line();
    }
}

inline void WriteChests(Text& t, const Run& run, const Names& names) {
    WriteChestPart(t, run, names, "CHESTS", 0);
    if (!HasDlc(run.values)) return;
    WriteChestPart(t, run, names, "MASTER MODE CHESTS", kMaster);
}

// Bundles and single arrows have no name in the game's files.
inline void Ware(Text& t, const Names& names, unsigned ware) {
    static constexpr const char* kArrows[][2] = {{"Obj_Arrow", "Arrow"}, {"Obj_FireArrow", "Fire Arrow"}, {"Obj_IceArrow", "Ice Arrow"},
                                                 {"Obj_ElectricArrow", "Shock Arrow"}, {"Obj_BombArrow", "Bomb Arrow"}};
    const char* item = Shops::kWares[ware].item;
    for (const auto& a : kArrows) if (StartsWith(item, a[0])) {
        const bool plain = &a == &kArrows[0];
        const char size = item[Len(item) - 1];                // _01: one of them, or five of the plain ones
        const int n = plain ? StartsWith(item, "Obj_ArrowNormal") ? 1 : size == '1' ? 5 : 10 : size == '1' ? 1 : size == '2' ? 5 : 10;
        t.Add(a[1]);
        if (n > 1) t.Add("s x").Num(n);
        return;
    }
    if (names.ware[ware].n) t.Game(names.ware[ware]); else t.Add(item);
}
// Prices in rupees, Kilton's in mon.
inline void WriteShops(Text& t, const Run& run, const Names& names) {
    if (!Shops::On(run.values)) return;
    const Shops::Stock stock = Shops::Prepare(run.seed);
    t.Part("SHOPS").Add("Region").Bar(18).Add("Place").Bar(46).Add("Seller").Bar(62).Add("Item").Bar(92).Add("Price").Bar(100).Add("Original").Line();
    for (unsigned region = 0; region < 256; ++region) for (unsigned g = 0; g < Shops::kGoodCount; ++g) {
        const Shops::Good& good = Shops::kGoods[g];
        const Shops::Seller& s = Shops::kSellers[good.seller];
        if (s.region != region) continue;
        if (region < 255) {
            Region(t, names, region);
            t.Bar(18);
            if (names.shop[s.place].n) t.Game(names.shop[s.place]);
            else t.Add(Shops::kPlaceLabels[s.place]);
        } else t.Add("On the road").Bar(18);
        t.Bar(46); if (names.seller[good.seller].n) t.Game(names.seller[good.seller]); else t.Add(StartsWith(s.actor, "Npc_TripMaster") ? "Beedle" : "Vendor");
        t.Bar(62); Ware(t, names, stock.ware[g]);
        t.Bar(92).Num(Shops::Price(run.seed, Shops::kWares[stock.ware[g]], Eq(s.actor, "Npc_MamonoShop")));
        t.Bar(100);
        if (const int was = Shops::FindWare(good.was); was >= 0) Ware(t, names, static_cast<unsigned>(was));
        else if (names.sold[g].n) t.Game(names.sold[g]); else t.Add(good.item);
        t.Line();
    }
}

// Every Korok that gives something else than a Korok Seed.
inline void WriteKoroks(Text& t, const Run& run, const Names& names) {
    bool any = false;
    for (unsigned s = kFirstKorok; s < kFirstDlcMonk; ++s) any |= run.placement.spot[s] < kItemCount;
    if (!any) return;
    t.Part("KOROKS").Add("Region").Bar(18).Add("Place").Bar(52).Add("Item").Bar(82).Add("X").Bar(90).Add("Y").Bar(98).Add("Z").Line();
    for (unsigned region = 0; region < ChestPlaces::kBeastRegion; ++region)
        for (unsigned i = 0; i < KorokTable::kKorokCount; ++i) {
            const KorokTable::Korok& k = KorokTable::kKoroks[i];
            const unsigned item = run.placement.spot[kFirstKorok + i];
            if (k.region != region || item >= kItemCount) continue;
            Region(t, names, region);
            t.Bar(18).Add("Near "); Landmark(t, names, k.place);
            t.Bar(52); Item(t, names, item);
            At(t, 82, k.x, k.y, k.z);
            t.Line();
        }
}

// Every enemy that changes places or drops something else. The usual drops are not in it.
inline void WriteEnemies(Text& t, const Run& run, const Names& names) {
    if (!run.values[Id::EnemySpawns] && !run.values[Id::EnemyDrops]) return;
    t.Part("ENEMIES").Add("Region").Bar(18).Add("Place").Bar(52).Add("Enemy").Bar(82).Add("X").Bar(90).Add("Y").Bar(98).Add("Z").Bar(106).Add("Drops").Line();
    const bool all = run.values[Id::AllEnemies] != 0;
    for (unsigned region = 0; region <= ChestPlaces::kBeastRegion; ++region)
        for (const EnemyTable::Spawn& s : EnemyTable::kSpawns) {
            if (s.region != region || (Enemies::IsDlc(s) && !HasDlc(run.values)) || !Enemies::Exists(run.values, s) || (all && (s.kind & EnemyTable::kStays)))
                continue;
            Region(t, names, region);
            t.Bar(18).Add(s.kind & EnemyTable::kIsInside ? "" : "Near ");
            if (names.near[s.place].n) t.Game(names.near[s.place]); else t.Add(EnemyTable::kPlaceLabels[s.place]);
            Enemies::Who who = Enemies::Pick(run.values, run.seed, s);
            if (!who) who = {&Enemies::kSpecies[Enemies::SpeciesOf(all, s)], Enemies::Rank(all, s)};      // still the usual one
            t.Bar(52); EnemyName(t, names, *who.species, who.rank);
            At(t, 82, s.x, s.y, s.z);
            t.Bar(106);
            if (run.values[Id::EnemyDrops]) {
                unsigned d[Enemies::kMaxDrops];
                const unsigned n = Enemies::PickDrops(run.seed, s.hash, d);
                for (unsigned i = 0; i < n; ++i) {
                    if (i) t.Add(", ");
                    if (names.drop[d[i]].n) t.Game(names.drop[d[i]]); else t.Add(EnemyTable::kDrops[d[i]].name);
                }
            }
            t.Line();
        }
}

// What lies around, and what grows: of that a line is one kind of thing in one area up to 200 m wide, how many, and where one is.
template <unsigned N>
inline void WriteLying(Text& t, const Run& run, const Names& names, const Loose::Spot (&spots)[N], bool count) {
    t.Add("Region").Bar(18).Add("Place").Bar(52).Add("Item").Bar(82).Add("X").Bar(90).Add("Y").Bar(98).Add("Z").Bar(106).Add("Original");
    if (count) t.Bar(136).Add("Count");
    t.Line();
    for (unsigned region = 0; region < ChestPlaces::kBeastRegion; ++region)
        for (const Loose::Spot& s : spots) {
            if (s.region != region) continue;
            Region(t, names, region);
            t.Bar(18); LoosePlace(t, names, s);
            t.Bar(52); Thing(t, names, Loose::Now(run.values, run.seed, s));
            At(t, 82, s.x, s.y, s.z);
            t.Bar(106); Thing(t, names, s.was);
            if (count) t.Bar(136).Num(s.count);
            t.Line();
        }
}
inline void WriteLoose(Text& t, const Run& run, const Names& names) {
    if (run.values[Id::LooseItems]) WriteLying(t.Part("LOOSE ITEMS"), run, names, Loose::kSpots, false);
    if (!run.values[Id::WildItems]) return;
    WriteLying(t.Part("GROWING THINGS"), run, names, Loose::kPatches, true);
}

// Every weapon, bow, shield and piece of armor. Level: how often it was upgraded.
inline void WriteStats(Text& t, const Run& run, const Names& names) {
    if (!Stats::On(run.values)) return;
    static constexpr const char* kKinds[GearTable::kKindCount] = {"One-Handed", "Two-Handed", "Spear", "Bow", "Shield", "Armor"};
    t.Part("STATS").Add("Type").Bar(12).Add("Item").Bar(44).Add("Level");
    for (unsigned s = 0; s < Stats::kStatCount; ++s) t.Bar(52 + 13 * s).Add(Stats::kStatNames[s]);
    for (unsigned s = 0; s < Stats::kStatCount; ++s) t.Bar(104 + 17 * s).Add("Was ").Add(Stats::kStatNames[s]);
    t.Line();
    for (unsigned r = 0; r < Stats::kRowCount; ++r) {
        const GearTable::Row& row = Stats::kRows[r];
        const unsigned len = Len(row.name);
        if (names.ok && !names.stats[r].n) continue;                                             // not in the game
        if (row.kind == GearTable::Armor && (row.defence <= 0 || Eq(row.name + len - 2, "_B"))) continue;     // the same piece, worn differently
        t.Add(kKinds[row.kind]).Bar(12);
        if (names.stats[r].n) t.Game(names.stats[r]); else t.Add(row.name);
        t.Bar(44);
        if (row.kind == GearTable::Armor) t.Num(row.level);
        for (unsigned s = 0; s < Stats::kStatCount; ++s) {
            t.Bar(52 + 13 * s);
            if (Stats::Vanilla(r, s) > 0) t.Num(Stats::Roll(run.values, run.seed, run.logic, r, s));
        }
        for (unsigned s = 0; s < Stats::kStatCount; ++s) { t.Bar(104 + 17 * s); if (Stats::Vanilla(r, s) > 0) t.Num(Stats::Vanilla(r, s)); }
        t.Line();
    }
}

// What food and armor do now. Armor by its first level.
inline void WriteEffects(Text& t, const Run& run, const Names& names) {
    const Effects::Table now = Effects::Build(run.values, run.seed);
    const auto line = [&](const View& name, const char* actor, Effects::Effect is, Effects::Effect was) {
        if (names.ok && !name.n) return;                                                         // not in the game
        if (name.n) t.Game(name); else t.Add(actor);
        t.Bar(32).Add(Effects::kNames[is]).Bar(54).Add(Effects::kNames[was]).Line();
    };
    const auto part = [&](const char* title) { t.Part(title).Add("Item").Bar(32).Add("Effect").Bar(54).Add("Original").Line(); };
    if (run.values[Id::FoodEffects]) {
        part("FOOD EFFECTS");
        for (unsigned i = 0; i < Effects::kFoodCount; ++i)
            line(names.food[i], Effects::kFoods[i].name, Effects::kFoods[now.food[i]].effect, Effects::kFoods[i].effect);
    }
    if (run.values[Id::ArmorEffects]) {
        part("ARMOR EFFECTS");
        for (unsigned i = 0; i < Effects::kPieceCount; ++i)
            line(names.piece[i], Effects::kPieces[i].name, Effects::kPieces[now.piece[i]].effect, Effects::kPieces[i].effect);
    }
}

// The whole file. Returns the size, 0 if it doesn't fit.
inline uint32_t Write(const Run& run, const Names& names, char* out, uint32_t cap) {
    Text t(out, cap);
    WriteRun(t, run);
    WriteSettings(t, run);
    WriteRoute(t, run, names);
    WriteKeyItems(t, run, names);
    WriteEntrances(t, run, names);
    WriteRewards(t, run, names);
    WriteStats(t, run, names);
    WriteEffects(t, run, names);
    WriteChests(t, run, names);
    WriteKoroks(t, run, names);
    WriteShops(t, run, names);
    WriteLoose(t, run, names);
    WriteEnemies(t, run, names);
    return t.Size();
}

// "ganon - Truffle Chestnut Gohma Truffle.txt": one file per seed + settings.
inline Str<128> FileName(const Run& run) {
    Str<128> s;
    for (const char* c = run.seedText; *c; ++c) {
        const bool plain = (*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '-' || *c == ' ';
        s.Ch(plain ? *c : '_');
    }
    s.Add(" - ").Add(RaceCode(run.values, run.seed, run.logic).s).Add(".txt");
    return s;
}

}  // namespace Rando::Spoiler
