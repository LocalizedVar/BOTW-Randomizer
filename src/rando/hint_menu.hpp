#pragma once
// The Hints page: pick an item, a shrine or a Divine Beast and pay to learn
// where it is, or a region to learn whether to go there at all. Once Ganon is
// defeated it has two more tabs, about the run that is over. In the game L + D-Pad Down opens it.
//
// No game access here: hint_host.hpp feeds it the controller and the number of
// seeds and places its stars on the map; tests drives it on a PC.
#include <cstdint>
#include <initializer_list>
#include "hints.hpp"
#include "route.hpp"
#include "summary.hpp"
#include "ui_lists.hpp"

namespace Rando::Ui {

struct HintWorld {                  // the moment the page opens
    Run* run;
    const Spoiler::Names* names;
    int balance;                    // what the player can spend
    unsigned cleared;               // Divine Beasts, one bit each
    uint64_t steps;                 // of the route, a bit for each Route::Goal: done. Items in `done` needn't be in it
    bool over, title;               // Ganon is defeated; and this is the title screen: nothing else can be asked
    uint8_t done[HintBook::kTargets / 8];   // found or finished already
};

class HintMenu : public Lists {
public:
    void Open(const HintWorld& w) {
        m_W = w;
        ResetInput();
        m_Typing = m_Confirm = false;
        m_Level = 0;
        m_Gates = Entrances::Build(m_W.run->values, m_W.run->seed);
        if (m_For != w.run->id || m_ForSeed != w.run->seed) {
            m_For = w.run->id; m_ForSeed = w.run->seed;
            m_Tab = 0; m_Search.Clear();
            for (unsigned t = 0; t < kTabs; ++t) m_Cur[t] = m_Top[t] = 0;
        }
        m_Tabs = 0;
        const Values& v = m_W.run->values;
        for (unsigned t = 0; t < kTabs; ++t)
            if (t >= kSummary ? m_W.over : !m_W.title && (Hints::On(v) || (t == kRegions && Hints::HasPage(v)))) m_Tabs |= 1u << t;
        if (m_W.title) m_Tab = kSummary;
        while (!(m_Tabs >> m_Tab & 1)) m_Tab = (m_Tab + 1) % kTabs;
        if (m_W.over) m_Found = Summary::Found(*m_W.run);
        m_Regions = KeyRegions(m_W.run->values, m_W.run->seed);
        FindNeeded();
        for (unsigned n = 0; n < Entrances::kGateCount; ++n) m_Name[n] = GateName(n);
        Fill();
    }

    // False once it closes.
    bool Tick(const Pad& now) {
        NextFrame();
        const Pad p = Edges(now, m_Typing);
        if (m_Typing) {
            const KeyResult k = TickKeys(p);
            if (k == KeyResult::Typing) return true;
            m_Typing = false;
            if (k == KeyResult::Done) {
                m_Search.Clear().Add(Typed());
                m_Cur[kShrines] = m_Top[kShrines] = 0;
                Fill();
                Play(Sfx::Decide);
            }
            return true;
        }
        if (m_Confirm) {
            if (p.a) { m_Confirm = false; Pay(); }
            else if (p.b) { m_Confirm = false; Play(Sfx::Cancel); }
            return true;
        }
        if ((p.l || p.r) && (m_Tabs & (m_Tabs - 1))) {
            do m_Tab = (m_Tab + (p.r ? 1u : kTabs - 1u)) % kTabs; while (!(m_Tabs >> m_Tab & 1));
            m_Level = 0; m_NoteLeft = 0;
            Fill();
            Play(Sfx::Page);
            return true;
        }
        if (p.b) {
            Play(Sfx::Cancel);
            if (!m_Level) return false;
            m_Level = 0;
            return true;
        }
        if (m_Level) { Offers(p); return true; }
        int &cur = m_Cur[m_Tab], &top = m_Top[m_Tab];
        MoveCursor(p, cur, top, static_cast<int>(m_Count));
        if ((p.left || p.right) && m_Count > kVisible) {      // a page at a time
            const int last = static_cast<int>(m_Count) - 1, to = cur + (p.right ? kVisible : -kVisible);
            cur = to < 0 ? 0 : to > last ? last : to;
            top = cur < kVisible / 2 ? 0 : cur - kVisible / 2;
            Play(Sfx::Cursor);
        }
        if (m_Tab == kShrines && p.y) { m_Typing = true; OpenKeys("Find a shrine", m_Search.s, 16, false); return true; }
        if (m_Tab == kShrines && p.x && m_Search.n) { m_Search.Clear(); Fill(); Play(Sfx::Cancel); return true; }
        if (p.a && m_Count && Asks()) { m_Level = 1; m_Offer = 0; Play(Sfx::Decide); }
        return true;
    }

    // Where to put a star on the map, once per request.
    bool TakeStar(float (&to)[3]) {
        if (!m_Star) return false;
        m_Star = false;
        for (int i = 0; i < 3; ++i) to[i] = m_StarAt[i];
        return true;
    }
    int BalanceForTest() const { return m_W.balance; }
    unsigned CountForTest() const { return m_Count; }
    Str<64> RegionForTest(unsigned t) const { return RegionText(t); }
    Str<64> ExactForTest(unsigned t) const { Str<64> line; Str<200> more; ExactText(t, Ask(t), line, more); return line; }
    bool NeededForTest(unsigned t) const { return Has(m_Needed, t); }
    bool MemoriesForTest() const { return m_Memories; }
    unsigned TargetForTest() const { return m_Count ? Target() : HintBook::kTargets; }

    void Draw(Canvas& c) {
        const float open = m_Age >= 8 ? 1.0f : static_cast<float>(m_Age) / 8.0f;
        c.RectV(0, 0, 1280, 720, {0.01f, 0.03f, 0.04f, 0.74f * open}, {0.0f, 0.0f, 0.0f, 0.84f * open});
        static const char* const kNames[kTabs] = {"Special Items", "Shrines", "Divine Beasts", "Regions", "Summary", "Settings"};
        const char* tabs[kTabs];
        unsigned n = 0, at = 0;
        for (unsigned t = 0; t < kTabs; ++t) if (m_Tabs >> t & 1) { if (t == m_Tab) at = n; tabs[n++] = kNames[t]; }
        Header(c, m_Tab < kSummary ? "Hints" : "Run Complete", "SHEIKAH SLATE", tabs, n, at);
        static const char* const kHelp[kTabs] = {"Things there is only one of. Where did they end up?",
                                                 "Which entrance leads to the shrine you are looking for?",
                                                 "Which entrance leads to each Divine Beast?",
                                                 "Is there anything you still need? Hyrule Castle, where Ganon is, doesn't count.",
                                                 "Calamity Ganon is defeated.",
                                                 "What this run was played with."};
        SectionTitle(c, OnlyRegions() && m_Tab == kRegions ? "Key items can only be in some regions, and on the Great Plateau." : kHelp[m_Tab]);
        if (m_Tab == kSummary) DrawSummary(c);
        else if (m_Tab == kSettingsTab) DrawSettings(c);
        else { DrawBalance(c); DrawList(c); DrawSide(c); }
        DrawFooter(c);
        if (m_Confirm) DrawConfirm(c);
        if (m_Typing) DrawKeys(c);
    }

private:
    enum : unsigned { kItems, kShrines, kBeasts, kRegions, kSummary, kSettingsTab, kTabs };
    static constexpr int kLinesShown = 18;
    using Kind = Hints::Kind;
    using Where = Hints::Where;

    const Values& Vals() const { return m_W.run->values; }
    HintBook& Book() const { return m_W.run->hints; }
    unsigned Target() const { return m_List[m_Cur[m_Tab]]; }
    bool Done(unsigned t) const { return HintBook::Has(m_W.done, t); }
    bool OnlyRegions() const { return !Hints::On(m_W.run->values); }         // nothing to buy: only where things can be
    bool Asks() const { return m_Tab < kSummary && !OnlyRegions(); }         // does a row open its hints?
    bool Limited() const { return m_Regions != kAllRegions; }
    bool Has(uint32_t regions, unsigned target) const { return regions >> (target - Hints::kFirstRegion) & 1; }
    void FindNeeded() {
        uint64_t done = m_W.steps;
        for (unsigned g = 0; g < Route::kGoals; ++g)
            for (unsigned i = 0; i < Hints::kItemHints; ++i)
                if (Hints::kItems[i].item == Route::ItemOf(g) && Done(Hints::kFirstItem + i)) done |= Route::One(g);
        Route::Build(*m_W.run, m_Route, done);
        m_Needed = Route::RegionsLeft(m_Route, done);
        m_Memories = Route::MemoriesLeft(m_Route, done);
    }
    Hints::Answer Ask(unsigned t) const { return Hints::Ask(*m_W.run, m_Gates, m_W.cleared, t); }

    // ---- names ------------------------------------------------------------

    Str<48> GateName(unsigned n) const {
        return Plain([&](Spoiler::Text& t) { Spoiler::ShrineOrBeast(t, *m_W.names, n); });
    }
    Str<48> Name(unsigned target) const {
        if (Hints::IsRegion(target)) return RegionName(target - Hints::kFirstRegion);
        if (target < Entrances::kGateCount) return m_Name[target];
        return Plain([&](Spoiler::Text& t) { Spoiler::Item(t, *m_W.names, Hints::kItems[target - Hints::kFirstItem].item); });
    }
    Str<48> RegionName(unsigned r) const { return Plain([&](Spoiler::Text& t) { Spoiler::Region(t, *m_W.names, r); }); }
    static const char* ChampionName(unsigned i) {
        return kChampionNames[i];
    }
    // What the region hint tells: "In a shrine, Great Plateau". For anything inside a
    // shrine or beast it is the region of the entrance that leads there.
    Str<64> RegionText(unsigned target) const {
        const Hints::Answer a = Ask(target);
        Str<64> s;
        if (target >= Hints::kFirstItem) switch (a.where.type) {
            case Where::Nowhere: return s.Add("Not in this world");
            case Where::Statue: return s.Add("With the Goddess Statues");
            case Where::ShrineChest: case Where::Monk: s.Add("In a shrine, "); break;
            case Where::BeastChest: case Where::BeastHeart: s.Add("In a Divine Beast, "); break;
            case Where::Champion: s.Add("With a Champion, "); break;
            case Where::Quest: return s.Add("From a side quest");
            case Where::Chest: case Where::Korok: break;
        }
        return s.Add(RegionName(a.spot.region).s);
    }
    // The exact hint: a line in bold, and what to do with it.
    void ExactText(unsigned target, const Hints::Answer& a, Str<64>& line, Str<200>& more) const {
        line.Clear(); more.Clear();
        const int inside = target < Hints::kFirstItem ? static_cast<int>(target) : a.where.inside;
        const bool moved = inside >= 0 && a.gate != inside;
        if (moved) {            // the entrance first: it is where to go, and where the star is
            line.Add("Enter ").Add(m_Name[a.gate].s);
            more.Add("Its entrance leads to ").Add(m_Name[inside].s).Add(". ");
        }
        if (target < Hints::kFirstItem) {
            if (!moved) { line.Add(m_Name[target].s); more.Add("It is behind its own entrance. "); }
        } else switch (a.where.type) {
            case Where::Nowhere: line.Add("Not in this world"); return;
            case Where::Chest:
                line.Add(Plain([&](Spoiler::Text& t) { Spoiler::Place(t, *m_W.names, ChestPlaces::kRows[a.where.index]); }).s);
                more.Add("In a chest. "); break;
            case Where::Korok:
                line.Add("Near ").Add(Plain([&](Spoiler::Text& t) { Spoiler::Landmark(t, *m_W.names, KorokTable::kKoroks[a.where.index].place); }).s);
                more.Add("A hidden Korok has it. "); break;
            case Where::Quest:
                line.Add(QuestTable::kQuests[a.where.index].title);
                more.Add("It is the reward of this side quest."); return;
            case Where::Statue:
                line.Add("Any Goddess Statue");
                more.Add("It is trade number ").Num(a.where.index + 1).Add(" for four Spirit Orbs, counting every statue together."); return;
            case Where::ShrineChest: case Where::BeastChest: case Where::Monk: case Where::BeastHeart: case Where::Champion:
                if (!moved) line.Add("In ").Add(m_Name[inside].s);
                if (a.where.type == Where::Champion) more.Add(ChampionName(a.where.index)).Add(" gives it to you once it is cleared. ");
                else if (a.where.type == Where::Monk) more.Add("The monk at the end has it. ");
                else if (a.where.type == Where::BeastHeart) more.Add("It appears once the Blight is beaten. ");
                else more.Add(moved ? "It is in a chest there. " : "In a chest. ");
                break;
        }
        if (a.star) more.Add("Look for the star on your map.");
    }

    // ---- lists ------------------------------------------------------------

    void Fill() {
        m_Count = 0;
        if (m_Tab == kItems) {
            for (unsigned i = 0; i < Hints::kItemHints; ++i) if (Hints::Hidden(*m_W.run, i)) m_List[m_Count++] = static_cast<uint8_t>(Hints::kFirstItem + i);
        } else if (m_Tab == kSummary) {                    // no list to go through
        } else if (m_Tab == kSettingsTab) {
            for (unsigned i = 0; i < kSettingCount; ++i) if (kSettings[i].section != Section::Hidden) m_List[m_Count++] = static_cast<uint8_t>(i);
        } else if (m_Tab == kRegions) {
            for (unsigned r = 0; r < kMapRegions; ++r) if (r != kPlateauRegion) m_List[m_Count++] = static_cast<uint8_t>(Hints::kFirstRegion + r);
        } else if (m_Tab == kBeasts) {
            for (unsigned b = 0; b < kBeastCount; ++b) m_List[m_Count++] = static_cast<uint8_t>(Hints::kFirstBeast + b);
        } else {
            for (unsigned n = 0; n < kMonkCount; ++n) if (Contains(m_Name[n].s, m_Search.s)) m_List[m_Count++] = static_cast<uint8_t>(n);
            Sort(m_List, m_Count, [&](uint8_t a, uint8_t b) {
                const int d = CompareNames(m_Name[a].s, m_Name[b].s);
                return d ? d < 0 : a < b;
            });
        }
        if (m_Cur[m_Tab] >= static_cast<int>(m_Count)) m_Cur[m_Tab] = m_Top[m_Tab] = 0;
    }

    // The offers for a target, in the order they are shown.
    unsigned OffersOf(unsigned target, Kind (&k)[2]) const {
        unsigned n = 0;
        for (Kind kind : {Kind::Region, Kind::Exact}) if (Hints::Sold(target, kind)) k[n++] = kind;
        return n;
    }

    // ---- buying -----------------------------------------------------------

    void Offers(const Pad& p) {
        Kind k[2];
        const unsigned t = Target(), n = OnlyRegions() ? 0 : OffersOf(t, k);
        if (!n) return;
        if (m_Offer >= n) m_Offer = 0;
        if ((p.up || p.down) && n > 1) { m_Offer ^= 1; Play(Sfx::Cursor); }
        if (!p.a) return;
        m_Kind = k[m_Offer];
        if (Hints::Known(Book(), t, m_Kind)) {
            if (m_Kind == Kind::Exact && Ask(t).star) { AskStar(); Play(Sfx::Decide); }
            else { Note("You already know this"); Play(Sfx::Cursor); }
            return;
        }
        if (Done(t)) { Refuse(t < Hints::kFirstItem ? "You have already finished it" : "You already have it"); return; }
        const int price = Hints::Price(Vals(), t, m_Kind);
        if (price > m_W.balance) {
            Str<64> s; s.Add("You need ").Add(Amount(price).s);
            Refuse(s.s);
            return;
        }
        if (price > 0) { m_Confirm = true; Play(Sfx::Decide); } else Pay();
    }
    void Pay() {
        const unsigned t = Target();
        const int price = Hints::Price(Vals(), t, m_Kind);
        if (price > m_W.balance || Hints::Known(Book(), t, m_Kind)) { Play(Sfx::Error); return; }
        Hints::Buy(Book(), t, m_Kind, price);
        m_W.balance -= price;
        if (m_Kind == Kind::Exact && Ask(t).star) AskStar();
        Play(Sfx::Start);
    }
    void AskStar() {
        const Hints::Answer a = Ask(Target());
        for (int i = 0; i < 3; ++i) m_StarAt[i] = a.spot.at[i];
        m_Star = true;
    }
    Str<48> Amount(int n) const { Str<48> s; return s.Num(n).Ch(' ').Add(Hints::CurrencyName(Vals()[Id::HintCurrency], n == 1)); }

    // ---- drawing ----------------------------------------------------------

    void DrawBalance(Canvas& c) {
        if (OnlyRegions()) return;
        Str<80> s; s.Add("You have ").Add(Amount(m_W.balance).s);
        c.Text(c.fonts->body, 1208, 181, 25, s.s, Pal::kGold, Align::Right);
        if (m_Tab == kShrines && m_Search.n) {
            Str<64> t; t.Add("Search:  ").Add(m_Search.s);
            c.Text(c.fonts->body, 72, 181, 25, t.s, Pal::kGold);
        }
    }
    void DrawList(Canvas& c) {
        if (!m_Count) {
            c.Text(c.fonts->body, 380, kTop + 20, 27, m_Tab == kItems ? "No special items are hidden in this run" : "Nothing by that name", Pal::kDim,
                   Align::Center);
            return;
        }
        const int cur = m_Cur[m_Tab], top = m_Top[m_Tab];
        for (int i = top; i < static_cast<int>(m_Count) && i < top + kVisible; ++i) {
            const unsigned t = m_List[i];
            if (Hints::IsRegion(t)) {
                const bool known = Hints::Known(Book(), t, Kind::Region), out = !Has(m_Regions, t);
                ListRow(c, i - top, i == cur, Name(t).s, known ? Has(m_Needed, t) ? "Something Needed" : m_Memories ? "Memories at Most" : "Nothing Needed" : out ? "No Key Items" : "",
                        known ? Has(m_Needed, t) : !out);
                continue;
            }
            const char* state = Done(t) ? (t < Hints::kFirstItem ? "Finished" : "Found") : Hints::Known(Book(), t, Kind::Exact) ? "Position Known" :
                                Hints::Known(Book(), t, Kind::Region) ? "Region Known" : "";
            ListRow(c, i - top, i == cur, Name(t).s, state, !Done(t));
        }
        ScrollBar(c, 704, static_cast<int>(m_Count), top);
    }
    // ---- the run that is over ----------------------------------------------

    void DrawSummary(Canvas& c) {
        const Font& f = c.fonts->body;
        const Run& r = *m_W.run;
        for (unsigned i = 0; i < m_Found.count && i < 2 * kLinesShown; ++i) {
            const float x = i < kLinesShown ? 72.0f : 408.0f, y = kTop + 22.5f * static_cast<float>(i % kLinesShown);
            const Summary::Line& l = m_Found.list[i];
            c.Text(f, x + 84, y, 19, Clock(l).s, Pal::kDim, Align::Right);
            c.TextFit(f, x + 98, y, 20, 220, Summary::NameOf(r, l.goal).s, l.goal < Route::kRunes ? Pal::kText : Pal::kGold);
        }
        if (!m_Found.count) c.Text(f, 380, kTop + 20, 25, "Nobody wrote down what was found when", Pal::kDim, Align::Center);
        float y = Side(c, "Summary");
        y = Fact(c, y, "Time", ClockText(r.playedMs).s);
        Str<64> t;
        y = Fact(c, y, "Seed", r.seedText);
        y = Fact(c, y, "Race code", RaceCode(r.values, r.seed, r.logic).s);
        y = Fact(c, y, "Searched", t.Num(r.record.chests).Add(" chests, ").Num(r.record.shrines).Add(" shrines").s);
        t.Clear().Num(r.record.koroks).Add(" Koroks, ").Num(r.record.rest).Add(" other rewards");
        c.TextFit(f, 764, y - 8, 25, 422, t.s, Pal::kText);
        y += 25;
        if (r.hints.spent) y = Fact(c, y, "Spent on hints", Amount(static_cast<int>(r.hints.spent)).s);
    }
    static Str<16> Clock(const Summary::Line& l) {         // without the hundredths
        Str<16> s = Summary::TimeOf(l);
        if (l.known) { s.n -= 3; s.s[s.n] = '\0'; }
        return s;
    }
    void DrawSettings(Canvas& c) {
        const Values& v = Vals();
        const int cur = m_Cur[m_Tab], top = m_Top[m_Tab];
        const auto text = [&](unsigned i) { return ValueText(i, ClampValue(i, v.v[i])); };
        for (int i = top; i < static_cast<int>(m_Count) && i < top + kVisible; ++i)
            ListRow(c, i - top, i == cur, kSettings[m_List[i]].name, text(m_List[i]).s, IsRelevant(v, m_List[i]));
        ScrollBar(c, 704, static_cast<int>(m_Count), top);
        const unsigned i = m_List[cur];
        const SettingInfo& s = kSettings[i];
        const Font& f = c.fonts->body;
        float y = Side(c, s.name);
        y = Fact(c, y, v[Id::Mystery] && IsRolled(i) ? "The seed chose" : "Chosen", text(i).s);
        Str<400> more;
        if (s.flags) FlagNames(more, s, v.v[i]); else if (s.choices) more.Add(s.choices[ClampValue(i, v.v[i])].help);
        y = c.Wrapped(f, 764, y, 21, 422, 26, more.s, Pal::kText) + 12;
        c.Wrapped(f, 764, y, 21, 422, 26, s.help, Pal::kDim);
    }

    void DrawSide(Canvas& c) {
        const Font& f = c.fonts->body;
        if (!m_Count) { Side(c, "Hints"); return; }
        const unsigned t = Target();
        const bool item = t >= Hints::kFirstItem;
        float y = Side(c, Name(t).s);
        Kind k[2];
        const unsigned n = OnlyRegions() ? 0 : OffersOf(t, k);
        if (Hints::IsRegion(t)) {
            const bool known = Hints::Known(Book(), t, Kind::Region);
            if (Limited()) y = Fact(c, y, "Key items", Has(m_Regions, t) ? "Can be here" : "None are here");
            if (n) y = Fact(c, y, "What you still need", !known ? "?" : Has(m_Needed, t) ? "Something is here" : m_Memories ? "Memories at most" : "Nothing is here");
            c.Wrapped(f, 764, y, 21, 422, 26, known && !Has(m_Needed, t) ? m_Memories ? "You still need memories, and those can be anywhere. For nothing else do you have to "
                      "go there." : "You can win without going there." : known ? "An item, a Divine Beast or a shrine on the way to Ganon." :
                      Limited() && !Has(m_Regions, t) ? m_Memories ? "A Divine Beast or a memory you need can still be here." : "A Divine Beast you need can still be here." : "", Pal::kDim);
        } else if (Hints::Sold(t, Kind::Region))
            y = Fact(c, y, item ? "Region" : "Region of the entrance", Hints::Known(Book(), t, Kind::Region) ? RegionText(t).s : "?");
        const char* label = item ? "Exact position" : "Entrance";
        if (Hints::IsRegion(t)) {                          // said above
        } else if (Hints::Known(Book(), t, Kind::Exact)) {
            Str<64> line; Str<200> more;
            ExactText(t, Ask(t), line, more);
            y = Fact(c, y, label, line.s);
            c.Wrapped(f, 764, y, 21, 422, 26, more.s, Pal::kDim);
        } else {
            y = Fact(c, y, label, "?");
        }
        for (unsigned i = 0; i < n; ++i) {
            const float at = kTop + 402 - kRowH * static_cast<float>(n - i);
            const bool on = m_Level && m_Offer == i, known = Hints::Known(Book(), t, k[i]);
            const int price = Hints::Price(Vals(), t, k[i]);
            Row(c, 756, at, 438, on, m_Level != 0);
            c.Text(f, 772, at + 8, 25,
                   Hints::IsRegion(t)   ? "Check This Region"
                   : k[i] == Kind::Region ? "Region"
                   : item               ? "Exact Position"
                                        : "Exact Entrance",
                   on        ? Pal::kSelect
                   : m_Level ? Pal::kText
                             : Pal::kDim);
            const Str<48> cost = Amount(price);
            const bool star = known && k[i] == Kind::Exact && Ask(t).star;
            c.Text(f, 1180, at + 10, 22, star ? "Mark Again" : known ? "Known" : price ? cost.s : "Free",
                   known ? Pal::kDim : price > m_W.balance ? Pal::kWarn : on ? Pal::kGold : Pal::kDim, Align::Right);
        }
    }
    void DrawConfirm(Canvas& c) {
        const Font& f = c.fonts->body;
        Box(c, 340, 250, 600, 210);
        Str<96> s; s.Add("Spend ").Add(Amount(Hints::Price(Vals(), Target(), m_Kind)).s).Ch('?');
        c.Text(f, 640, 278, 32, s.s, Pal::kText, Align::Center);
        const bool item = Target() >= Hints::kFirstItem;
        Str<96> what;
        what.Add(Hints::IsRegion(Target())   ? "Anything needed in"
                 : m_Kind == Kind::Region ? (item ? "Region" : "Region of the entrance")
                 : item                 ? "Exact position"
                                        : "Exact entrance")
            .Add(":  ")
            .Add(Name(Target()).s);
        c.TextFit(f, 640 - 250, 330, 24, 500, what.s, Pal::kDim);
        const H h[2] = {{Icon::A, "Buy Hint"}, {Icon::B, "Cancel"}};
        const float w = c.HintWidth(h[0].i, h[0].t) + 40 + c.HintWidth(h[1].i, h[1].t);
        c.Hint(c.Hint(640 - w * 0.5f, 398, h[0].i, h[0].t, Pal::kText) + 40, 398, h[1].i, h[1].t, Pal::kText);
    }
    void DrawFooter(Canvas& c) {
        H h[5] = {}; int n = 0;
        if (!m_Typing && !m_Confirm) {
            if (m_Count && Asks()) h[n++] = {Icon::A, "Select"};
            if (m_Tab == kShrines && !m_Level) {
                h[n++] = {Icon::Y, "Search"};
                if (m_Search.n) h[n++] = {Icon::X, "Show All"};
            }
            h[n++] = {Icon::B, m_Level ? "Back" : "Close"};
        }
        Footer(c, h, n);
    }

    HintWorld m_W{};
    unsigned m_Tab = 0, m_Level = 0, m_Offer = 0, m_Count = 0;
    int m_Cur[kTabs] = {}, m_Top[kTabs] = {};
    bool m_Typing = false, m_Confirm = false, m_Star = false;
    Kind m_Kind = Kind::Region;
    uint32_t m_For = 0;
    uint64_t m_ForSeed = 0;
    float m_StarAt[3] = {};
    Entrances::Map m_Gates = {};
    Route::Steps m_Route = {};
    Summary::Lines m_Found;
    uint32_t m_Tabs = 0;                                   // that are there, a bit each
    uint32_t m_Regions = 0, m_Needed = 0;                  // that can have what Link needs; that do, and he hasn't got it yet
    bool m_Memories = false;                               // some of those he needs are missing
    Str<24> m_Search;
    Str<48> m_Name[Entrances::kGateCount];
    uint8_t m_List[HintBook::kTargets] = {};
};

}  // namespace Rando::Ui
