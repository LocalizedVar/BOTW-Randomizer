// Hints (rando/hints.hpp, rando/hint_menu.hpp) on a PC.
//   hint_test <Font_US.sbfarc or "-"> <Bootup_USen.pack or "-"> [render]
#define _CRT_SECURE_NO_WARNINGS
#include <string>
#include "test_ui.hpp"
#include "rando/own_item_hooks.hpp"
#include "rando/hint_menu.hpp"
#include "rando/notice.hpp"
#include "rando/win.hpp"

static HintMenu g_Menu;
static Run g_Run, g_Copy;
static Spoiler::Names g_Names;
static HintWorld g_World;

static void Shot(const char* name) {
    g_Canvas.Begin(&g_Fonts);
    g_Menu.Draw(g_Canvas);
    if (g_Canvas.Count() / 6 > g_MaxQuads) g_MaxQuads = g_Canvas.Count() / 6;
    CHECK(g_Canvas.dropped == 0);
    if (g_Render && name) {
        Background();
        DrawAll();
        Write(name);
    }
}
static bool Press(int b, int n = 1) {
    bool open = true;
    for (int i = 0; i < n; ++i)
        for (int down = 1; down >= 0; --down) {
            Pad p{};
            p.*kButtons[b] = down != 0;
            if (!g_Menu.Tick(p)) open = false;
        }
    return open;
}
static void Open(int balance, unsigned cleared = 0, bool over = false, bool title = false) {
    g_World.over = over;
    g_World.title = title;
    g_World.run = &g_Run;
    g_World.names = &g_Names;
    g_World.balance = balance;
    g_World.cleared = cleared;
    g_Menu.Open(g_World);
    for (int i = 0; i < 20; ++i) CHECK(g_Menu.Tick(Pad{}));
}
static void Fresh(const Values& v, const char* seed, uint32_t id = 1) {
    BuildRun(g_Run, v, seed, id);
    memset(g_World.done, 0, sizeof g_World.done);
}

// With everything locked, Link starts with one or two of them.
static bool Given(const Values& v, uint16_t item) {
    if (v[Id::LinkAbilities] != Val::AbilitiesAll) return false;
    if (v[Id::AbilityStart] == Val::StartSimple) return item == AbilityItem(Ability::Climb);
    return item == AbilityItem(Ability::Sprint) || item == AbilityItem(Ability::Crouch);
}

// Every answer of a run against what is really there.
static unsigned g_Type[10];
static void Answers(const Values& v, const char* seed) {
    BuildRun(g_Run, v, seed);
    for (unsigned cleared = 0; cleared < 16; ++cleared) {
        const Entrances::Map m = Entrances::Build(g_Run.values, g_Run.seed);
        for (unsigned t = 0; t < Entrances::kGateCount; ++t) {
            const Hints::Answer a = Hints::Ask(g_Run, m, cleared, t);
            CHECK(a.star && a.gate >= 0 && a.gate < (int)Entrances::kGateCount && a.spot.region < ChestPlaces::kBeastRegion);
            const bool gone = Entrances::IsBeast(t) && (cleared >> (t - kMonkCount) & 1);
            if (!gone) CHECK(m.In(a.gate, cleared) == t);                                               // going in there does lead to it
            if (!gone && Entrances::IsBeast(a.gate)) CHECK(!(cleared >> (a.gate - kMonkCount) & 1));    // and it is still there
            if (!Entrances::Shuffled(v)) CHECK(a.gate == (int)t);
        }
        for (unsigned i = 0; i < Hints::kItemHints; ++i) {
            const Hints::Answer a = Hints::Ask(g_Run, m, cleared, Hints::kFirstItem + i);
            const uint16_t want = Hints::kItems[i].item;
            unsigned places = 0;
            for (uint16_t it : g_Run.placement.item) places += it == want;
            for (unsigned s = 0; s < kSpotCount; ++s) places += (g_Run.placement.spot[s] < kItemCount ? g_Run.placement.spot[s] : SpotVanilla(s)) == want;
            CHECK(places == ((want == kParagliderItem && g_Run.placement.paragliderChest < 0) ||
                                     (IsAbility(want) && (!(v[Id::LinkAbilities] >> (want - kFirstAbility) & 1) || Given(v, want))) ||
                                     (want == kMasterSword && v[Id::MasterSword] != Val::SwordChest)
                                 ? 0u
                                 : 1u));    // one of a kind
            CHECK((a.where.type == Hints::Where::Nowhere) == !places);
            if (Hints::Hidden(g_Run, i)) CHECK(places == 1);
            if (!cleared) ++g_Type[a.where.type];
            if (a.where.type == Hints::Where::Chest || a.where.type == Hints::Where::ShrineChest)
                CHECK(g_Run.placement.item[ChestPlaces::kRows[a.where.index].chest] == want);
            if (a.where.type == Hints::Where::Statue || a.where.type == Hints::Where::Quest) CHECK(!a.star && a.gate < 0);
            else if (places) CHECK(a.star);
            if (a.where.inside >= 0) CHECK((int)m.Out(a.where.inside, cleared) == a.gate);
            if ((want == kParagliderItem || want == AbilityItem(Ability::Climb) || want == AbilityItem(Ability::Talk) || want == AbilityItem(Ability::Eat)) &&
                places)
                CHECK(a.spot.region == 6);    // the Great Plateau
        }
    }
}

int main(int argc, char** argv) {
    g_Render = argc > 3;
    std::vector<uint8_t> z = argc > 1 ? Load(argv[1]) : std::vector<uint8_t>(), scratch(5 << 20);
    BuildAtlas(g_Fonts, g_Atlas, z.data(), (uint32_t)z.size(), scratch.data(), (uint32_t)scratch.size());
    const std::vector<uint8_t> pack = argc > 2 ? Load(argv[2]) : std::vector<uint8_t>();
    static std::vector<uint8_t> text(Spoiler::kMessageMax);
    if (!pack.empty()) CHECK(Spoiler::LoadNames(g_Names, Ui::impl::Archive(pack.data(), (uint32_t)pack.size()), Spoiler::kPacks[0][1], text.data(), (uint32_t)text.size()));

    // Answers.
    for (int s = 0; s < 60; ++s)
        for (int mode = 0; mode < 6; ++mode) {
            Values v = DefaultValues();
            v[Id::Chests] = (int16_t)(s % 3);
            v[Id::OldMan] = (int16_t)(s % 4);
            v[Id::Progression] = (mode & 1) * Val::FromAll;
            v[Id::ShrineEntrances] = mode >= 2;
            v[Id::BeastEntrances] = mode >= 4;
            v[Id::LinkAbilities] = s / 3 % 2 ? s % 2 ? Val::AbilitiesAll : 0x5A5A9 & Val::AbilitiesAll : 0;
            v[Id::WinConditions] = s / 4 % 4;
            v[Id::AbilityStart] = s / 6 % 2;
            char seed[12];
            sprintf(seed, "%d", s * 77 + mode);
            Answers(v, seed);
        }
    printf("items were in: chest %u, shrine chest %u, monk %u, statue %u, champion %u, beast heart %u, beast chest %u, korok %u\n", g_Type[1], g_Type[2],
           g_Type[3], g_Type[4], g_Type[5], g_Type[6], g_Type[7], g_Type[8]);

    Values v = DefaultValues();
    v[Id::ShrineEntrances] = v[Id::BeastEntrances] = 1;

    // Buying: the paraglider has one hint, an ability two. Cancel costs nothing.
    float to[3];
    using Hints::Kind;
    const unsigned P = Hints::kFirstItem;
    Fresh(v, "Zelda");
    Open(7);
    CHECK(g_Menu.CountForTest() == 5 && g_Menu.TargetForTest() == P);
    Shot("hint_items");
    Press(A);
    Press(A);
    Shot("hint_confirm");
    Press(B);
    CHECK(g_Run.hints.spent == 0);
    Press(Down);
    Press(A);
    Press(A);
    CHECK(g_Run.hints.spent == 5 && g_Menu.BalanceForTest() == 2 && Hints::Known(g_Run.hints, P, Kind::Exact));
    CHECK(g_Menu.TakeStar(to) && !g_Menu.TakeStar(to));
    {
        const auto a = Hints::Ask(g_Run, Entrances::Build(v, g_Run.seed), 0, P);
        CHECK(to[0] == a.spot.at[0] && to[2] == a.spot.at[2]);
    }
    Shot("hint_paraglider");
    Press(A);
    CHECK(g_Menu.TakeStar(to) && g_Run.hints.spent == 5);    // marking again is free
    Press(B);
    Press(Down);
    Press(A);
    Press(A);
    Press(A);
    CHECK(g_Run.hints.spent == 6 && g_Menu.BalanceForTest() == 1);
    CHECK(Hints::Known(g_Run.hints, P + 1, Kind::Region) && !Hints::Known(g_Run.hints, P + 1, Kind::Exact) && !g_Menu.TakeStar(to));
    Press(A);
    CHECK(g_Run.hints.spent == 6);    // known
    Press(Down);
    Press(A);
    Shot("hint_poor");
    Press(A);
    CHECK(g_Run.hints.spent == 6);    // can't afford it
    Press(B);

    // Saved with the run, and what is owed survives.
    g_Run.hints.paid = 4;
    {
        static uint8_t buf[kRunFileMax];
        const uint32_t n = SerializeRun(g_Run, buf, sizeof buf);
        CHECK(n && DeserializeRun(buf, n, g_Copy) == LoadResult::Ok);
        CHECK(!memcmp(&g_Copy.hints, &g_Run.hints, sizeof g_Run.hints) && g_Copy.hints.Owed() == 2 && g_Copy.id == g_Run.id);
        ClearRun(g_Copy);
        CHECK(g_Copy.hints.spent == 0 && !g_Copy.hints.region[16]);
    }

    // Shrines: search, sorted, exact first so the region comes with it.
    Open(100);
    Press(R);
    CHECK(g_Menu.CountForTest() == 120);
    Shot("hint_shrines");
    if (g_Names.ok) {
        Press(Y);
        Shot("hint_search");
        Press(Plus);
    }
    Press(Down, 11);
    Press(A);
    Press(Down);
    Press(A);
    Press(A);
    {
        const unsigned t = g_Menu.TargetForTest();
        CHECK(t < 120 && Hints::Known(g_Run.hints, t, Kind::Region) && g_Menu.TakeStar(to));
    }
    Shot("hint_shrine");
    Press(B);
    Press(Down);
    Press(A);
    Press(A);
    Press(A);
    Shot("hint_region");
    Press(B);
    CHECK(g_Menu.BalanceForTest() == 94);
    // Divine Beasts; one is cleared.
    Press(R);
    CHECK(g_Menu.CountForTest() == 4);
    Press(R);
    CHECK(g_Menu.CountForTest() == 14);    // regions, without the Great Plateau
    Press(R);
    CHECK(g_Menu.CountForTest() == 5);
    Press(L, 2);
    Press(A);
    Press(Down);
    Press(A);
    Press(A);
    Shot("hint_beast");
    Press(B);
    HintBook::Set(g_World.done, 121);
    Open(100);
    Press(Down);
    {
        const uint32_t was = g_Run.hints.spent;
        Press(A);
        Press(A);
        Press(A);
        CHECK(g_Run.hints.spent == was);
    }
    Shot("hint_done");
    Press(B);
    CHECK(Press(L, 4));
    Open(5);
    CHECK(Press(L));
    CHECK(!Press(B));

    // Free hints, and a run that hides no items.
    v = DefaultValues();
    v[Id::HintItemExact] = 0;
    v[Id::OldMan] = Val::OldManVanilla;
    Fresh(v, "1", 2);
    Open(0);
    CHECK(g_Menu.CountForTest() == 4);
    Press(A);
    Press(Down);
    Shot("hint_free");
    Press(A);
    CHECK(Hints::Known(g_Run.hints, P + 1, Kind::Exact) && !g_Run.hints.spent);
    v[Id::Progression] = 0;
    Fresh(v, "1", 3);
    Open(3);
    CHECK(g_Menu.CountForTest() == 0);
    Shot("hint_none");
    Press(A);
    Press(Down);
    CHECK(!Press(B));
    CHECK(Hints::On(DefaultValues()) && !Hints::On(VanillaValues()));

    // Regions: one hint each, saved with the run. With no hints to buy the page only tells where key items can be.
    v = DefaultValues();
    v[Id::LinkAbilities] = Val::AbilitiesAll;
    v[Id::WinConditions] = Val::WinBeasts;
    v[Id::NeededRegions] = Val::RegionsThree;
    Fresh(v, "regions", 6);
    g_World.steps = 0;
    Open(3);
    Press(L);
    {
        const uint32_t can = KeyRegions(g_Run.values, g_Run.seed);
        Route::Steps steps;
        Route::Build(g_Run, steps);
        const uint32_t left = Route::RegionsLeft(steps, 0);
        unsigned bought = 0;
        g_Menu.TakeStar(to);
        for (unsigned r = 0; r < 14; ++r) {
            const unsigned t = g_Menu.TargetForTest();
            CHECK(Hints::IsRegion(t) && t - Hints::kFirstRegion != kPlateauRegion && !g_Menu.TakeStar(to));
            CHECK(g_Menu.NeededForTest(t) == ((left >> (t - Hints::kFirstRegion) & 1) != 0));
            if (r == 1 || r == 3) {
                Press(A);
                if (r == 1) Shot("hint_region_ask");
                Press(A);
                Press(A);
                CHECK(Hints::Known(g_Run.hints, t, Kind::Region) == !bought && !Hints::Known(g_Run.hints, t, Kind::Exact));
                ++bought;
                Press(B);
            }
            Press(Down);
        }
        CHECK(g_Run.hints.spent == 2 && g_Menu.BalanceForTest() == 1);      // the second one was too dear
        CHECK(CountFlags((int)can) == 4);
        g_Run.hints.checked = kAllRegions;
        Shot("hint_regions");
        static uint8_t buf[kRunFileMax];
        const uint32_t n = SerializeRun(g_Run, buf, sizeof buf);
        CHECK(n && DeserializeRun(buf, n, g_Copy) == LoadResult::Ok && g_Copy.hints.checked == kAllRegions);
        // He has all of it: nothing is left anywhere.
        g_World.steps = ~0ull;
        Open(3);
        for (unsigned r = 0; r < kMapRegions; ++r) CHECK(!g_Menu.NeededForTest(Hints::kFirstRegion + r));
        CHECK(!g_Menu.MemoriesForTest());
        g_World.steps = 0;
    }
    // Memories have no region: the page says so, until he has enough of them.
    v[Id::WinConditions] = Val::WinMemories;
    Fresh(v, "memories", 6);
    g_Run.hints.checked = kAllRegions;
    Open(3);
    Press(L);
    CHECK(g_Menu.MemoriesForTest());
    Shot("hint_regions_memories");
    g_World.steps = Route::One(Route::kMemories);
    Open(3);
    CHECK(!g_Menu.MemoriesForTest());
    g_World.steps = 0;
    v[Id::WinConditions] = Val::WinBeasts;
    v[Id::HintCurrency] = Val::HintsOff;
    CHECK(Hints::HasPage(v) && !Hints::On(v) && !Hints::HasPage(VanillaValues()));
    Fresh(v, "regions", 7);
    Open(0);
    CHECK(g_Menu.CountForTest() == 14 && Press(R) && g_Menu.CountForTest() == 14);
    Press(A, 3);
    Shot("hint_only_regions");
    CHECK(!g_Run.hints.spent && !Press(B));

    // The other currencies, and the shard's own text.
    for (int cur : {Val::HintsStars, Val::HintsShards}) {
        v = DefaultValues();
        v[Id::HintCurrency] = (int16_t)cur;
        Fresh(v, "1", 4);
        Open(12);
        Press(A);
        Press(A);
        Shot(cur == Val::HintsStars ? "hint_stars" : "hint_shards");
        Press(A);
        CHECK(g_Menu.BalanceForTest() == 7);
        CHECK(Hints::CurrencyItem(cur) && FindItem(Fnv32(Hints::CurrencyItem(cur))) >= 0 && Hints::CurrencyName(cur, true)[0]);
    }
    CHECK(!Hints::CurrencyItem(Val::HintsOff));
    for (unsigned i = kHintItem; i < kItemCount; ++i) CHECK(!strcmp(OwnItems::Data(kItemNames[i]), "Obj_KorokNuts"));
    CHECK(!strcmp(OwnItems::Data("Obj_HintStones"), "Obj_HintStones") && !OwnItems::Data(nullptr));

    // Link's abilities are special items, too. Climbing and Talking have no region hint.
    v = DefaultValues();
    v[Id::LinkAbilities] = Val::AbilitiesAll;
    for (int start : {Val::StartSimple, Val::StartExtreme}) {
        v[Id::AbilityStart] = start;
        Fresh(v, "abilities", 4);
        Open(30);
        CHECK(g_Menu.CountForTest() == Hints::kItemHints - (start == Val::StartSimple ? 3 : 4));      // nor what he starts with
    }
    v[Id::LinkAbilities] = Val::AbilitiesAll & ~(1 << (int)Ability::Cook);
    Fresh(v, "abilities", 5);
    Open(30);
    CHECK(g_Menu.CountForTest() == Hints::kItemHints - 3);    // no Jumping, no Cooking, no Master Sword
    {
        Run old = g_Run;
        old.values[Id::LinkAbilities] = Val::AbilitiesAll;
        old.logic = 7;
        CHECK(Hints::Hidden(old, 7) && !Hints::Hidden(g_Run, 7) && Hints::kItems[7].item == AbilityItem(Ability::Jump));
        // Riding, Swimming, Bullet Time and Charged Attack: only in worlds that have them.
        for (unsigned i = 16; i < 20; ++i) {
            old.logic = 8;
            CHECK(!Hints::Hidden(old, i));
            old.logic = 9;
            CHECK(Hints::Hidden(old, i) && Hints::kItems[i].item == kFirstAbility + i - 5);
        }
        old.logic = 8;
        CHECK(Hints::Hidden(old, 15));
        for (unsigned i = 20; i < 25; ++i) {
            old.logic = 9;
            CHECK(!Hints::Hidden(old, i));
            old.logic = 10;
            CHECK(Hints::Hidden(old, i) && Hints::kItems[i].item == kFirstAbility + i - 5);
        }
        old.values[Id::LinkAbilities] = 1 << 17;
        for (unsigned i = 5; i < 25; ++i) CHECK(Hints::Hidden(old, i) == (i == 22));
    }
    Shot("hint_abilities");
    Press(Down, 5);
    Press(A);
    Press(A);
    Press(A);
    CHECK(g_Run.hints.spent == 5 && Hints::Known(g_Run.hints, P + 5, Kind::Exact) && g_Menu.TakeStar(to));
    Shot("hint_climb");
    Press(B);
    Press(Down, 8);
    Press(A);
    Press(A);
    Press(A);
    CHECK(g_Run.hints.spent == 6);
    Shot("hint_bow");
    Press(B);

    // The summary: in the order found, without what he could do from the start, saved with the run, and as a text.
    {
        Values w = DefaultValues();
        w[Id::Mystery] = 1;
        w[Id::HintCurrency] = Val::HintsSeeds;
        int all = -1;
        for (int i = 0; all < 0; ++i) { Fresh(w, std::to_string(i).c_str(), 40); if (g_Run.values[Id::LinkAbilities] == Val::AbilitiesAll) all = i; }
        Record& rec = g_Run.record;
        CHECK(!Summary::Found(g_Run).count);
        Summary::Look(rec, Route::One(Route::kRunes), 5000, true);
        Summary::Look(rec, Route::One(Route::kRunes) | Route::One((unsigned)Ability::Climb) | Route::One((unsigned)Ability::Swim), 3723040, false);
        Summary::Look(rec, Route::One(Route::kGlider) | Route::One((unsigned)Ability::Swim), 60000, false);
        const Summary::Lines l = Summary::Found(g_Run);
        CHECK(l.count == 3 && !l.list[0].known && l.list[0].goal == Route::kRunes && l.list[1].goal == Route::kGlider && l.list[2].ms == 3723040);
        for (unsigned g = 0; g < Route::kGoals; ++g) Summary::Look(rec, Route::One(g), 400000 * g + 1000, false);
        CHECK(Summary::Found(g_Run).count <= 36 && Summary::Found(g_Run).count > 30);
        rec.chests = 412; rec.shrines = 77; rec.koroks = 103; rec.rest = 21;
        g_Run.playedMs = 41234567;
        g_Run.hints.spent = 31;
        static uint8_t buf[kRunFileMax];
        const uint32_t n = SerializeRun(g_Run, buf, sizeof buf);
        CHECK(n && DeserializeRun(buf, n, g_Copy) == LoadResult::Ok && !memcmp(&g_Copy.record, &rec, sizeof rec));
        static char text[Summary::kTextMax];
        const uint32_t size = Summary::Write(g_Run, text, sizeof text);
        const std::string s(text, size);
        CHECK(size && size < sizeof text / 2 && s.find("Time: 11:27:14.56") != s.npos && s.find("1:02:03.04") != s.npos && s.find("(rolled)") != s.npos);
        CHECK(!Summary::Write(g_Run, text, 200));
        const std::string first = Summary::Path(g_Run, 1).s, second = Summary::Path(g_Run, 2).s;
        CHECK(first == std::string(Summary::kFolder) + "/" + Spoiler::FileName(g_Run).s);
        CHECK(second == first.substr(0, first.size() - 4) + " (2).txt");
        if (g_Render) printf("%s", s.c_str());
        Open(0, 0, true, true);
        Shot("summary");
        CHECK(g_Menu.CountForTest() == 0 && Press(R));
        Press(Down, 13);
        Shot("summary_settings");
        CHECK(g_Menu.CountForTest() > 40 && Press(A, 3) && Press(R) && g_Menu.CountForTest() == 0 && Press(A) && !Press(B));
        Open(9, 0, true);                                  // while playing on: after the hints
        CHECK(g_Menu.CountForTest() == 0 && Press(L) && g_Menu.CountForTest() == kMapRegions - 1 && Press(R, 2) && g_Menu.CountForTest() > 40 && !Press(B));
        g_World.over = g_World.title = false;
    }
    // A short run asks for half.
    {
        Values w = VanillaValues();
        w[Id::WinConditions] = Val::WinAll;
        Win::Progress half{{2, 2, 6, 1}}, most{{4, 4, 12, 1}}, less{{2, 1, 6, 1}};
        CHECK(!Win::Met(w, half) && !Win::Met(w, most));
        w[Id::RunLength] = Val::LengthShort;
        CHECK(Win::Met(w, half) && !Win::Met(w, less) && Win::HowMany(w, 3) == 1);
        CHECK(!strcmp(Win::Describe(w, less).s + strlen(Win::Describe(w, less).s) - 3, "1/1"));
    }

    // The notices, and where Ganon can't be approached.
    {
        auto shot = [&](const char* name) {
            g_Canvas.Begin(&g_Fonts);
            for (int i = 0; i < 10; ++i) {
                g_Canvas.Begin(&g_Fonts);
                Notice::Draw(g_Canvas);
            }
            CHECK(g_Canvas.dropped == 0 && g_Canvas.Count());
            if (g_Render) {
                Background();
                DrawAll();
                Write(name);
            }
        };
        Notice::Draw(g_Canvas);
        Notice::Show(Own(AbilityItem(Ability::Flurry)).cant, "", 90);
        shot("notice_ability");
        v = VanillaValues();
        CHECK(!Win::Any(v) && Win::Met(v, {}));
        v[Id::WinConditions] = Val::WinAll;
        CHECK(Win::Any(v) && !Win::Met(v, {{4, 4, 12, 1}}) && !Win::Met(v, {{4, 4, 13, 0}}) && Win::Met(v, {{4, 4, 13, 1}}));
        CHECK(!strcmp(Win::Describe(v, {{2, 0, 12, 1}}).s, "Divine Beasts 2/4     Champion Abilities 0/4     Memories 12/13     Master Sword 1/1"));
        Notice::Show("You are not yet ready to face Ganon.", Win::Describe(v, {{2, 0, 12, 0}}).s, 600);
        shot("notice_win");
        for (int i = 0; i < 700; ++i) {
            g_Canvas.Begin(&g_Fonts);
            Notice::Draw(g_Canvas);
        }
        CHECK(!g_Canvas.Count());
        const float door[3] = {-254, 298, -1090}, pit[3] = {-240, 192, -1050}, outside[3] = {-254, 298, -1101};
        CHECK(Win::Forbidden(door) && Win::Forbidden(pit) && !Win::Forbidden(outside) && !Win::Forbidden(Win::kOutside) &&
              Win::AwayFrom(Win::kOutside) > 1000.0f * 1000.0f);
        // What the game shows: as many lines as its own messages have, and as wide.
        auto lines = [&](const char* title, const char* text) {
            char16_t out[Notice::kLongest];
            Notice::Write(out, title, text);
            int n = *out != 0;
            unsigned wide = 0;
            for (const char16_t* p = out; *p; ++p) {
                if (*p == u'\n') {
                    ++n;
                    wide = 0;
                } else CHECK(++wide <= Notice::kWide);
            }
            return n;
        };
        for (unsigned i = 0; i < kAbilityCount; ++i) CHECK(lines(Own(kFirstAbility + i).cant, "") <= 2);
        for (int m = 1; m < 16; ++m) {
            v[Id::WinConditions] = m;
            const int n = lines("You are not yet ready to face Ganon.", Win::Describe(v, {{4, 4, 12, 0}}).s);
            CHECK(n >= 2 && n <= 3);
        }
        char16_t all[Notice::kLongest];
        Notice::Write(all, "The way to Ganon is open.", Win::Describe(v, {{4, 4, 13, 1}}).s);
        CHECK(!memcmp(all, u"The way to Ganon is open.\nDivine Beasts 4/4, Champion Abilities 4/4,\nMemories 13/13, Master Sword 1/1",
                      sizeof(u"The way to Ganon is open.\nDivine Beasts 4/4, Champion Abilities 4/4,\nMemories 13/13, Master Sword 1/1")));
        CHECK(Notice::FindText("RandoSay1") == Notice::g_Say[1] && !Notice::FindText("RandoSay") && !Notice::FindText("RandoTalk1") &&
              !Notice::FindText(nullptr));
        for (const auto& c : ChestPlaces::kRows)
            if (!(kChests[c.chest].flags & (kShrine | kBeast))) {
                const float at[3] = {(float)c.x, (float)c.y, (float)c.z};
                CHECK(!Win::Forbidden(at));
            }
        for (const auto& k : KorokTable::kKoroks) {
            const float at[3] = {(float)k.x, (float)k.y, (float)k.z};
            CHECK(!Win::Forbidden(at));
        }
    }

    // The region hint says what it is in and where the way in is; the exact one names the entrance.
    for (int s = 0; s < 40; ++s) {
        Values w = DefaultValues();
        w[Id::ShrineEntrances] = 1;
        w[Id::BeastEntrances] = s & 1;
        w[Id::LinkAbilities] = Val::AbilitiesAll;
        char seed[12];
        sprintf(seed, "r%d", s);
        Fresh(w, seed, 500 + s);
        Open(0);
        const Entrances::Map m = Entrances::Build(w, g_Run.seed);
        for (unsigned i = 0; i < Hints::kItemHints; ++i) {
            const Hints::Answer a = Hints::Ask(g_Run, m, 0, P + i);
            const auto region = g_Menu.RegionForTest(P + i);
            char want[64] = "";
            Spoiler::Text t(want, 60);
            Spoiler::Region(t, g_Names, a.star ? a.spot.region : 0);
            if (a.star) CHECK(strstr(region.s, want));
            if (a.where.type == Hints::Where::ShrineChest || a.where.type == Hints::Where::Monk) CHECK(StartsWith(region.s, "In a shrine, "));
            if (a.where.inside >= 0 && a.gate != a.where.inside) CHECK(StartsWith(g_Menu.ExactForTest(P + i).s, "Enter "));
        }
    }

    // Every page of every answer has to fit the panel.
    for (int s = 0; s < 40; ++s) {
        Values w = DefaultValues();
        w[Id::ShrineEntrances] = 1;
        w[Id::BeastEntrances] = 1;
        w[Id::LinkAbilities] = Val::AbilitiesAll;
        char seed[12];
        sprintf(seed, "%d", s);
        Fresh(w, seed, 10 + s);
        memset(g_Run.hints.exact, 0xff, sizeof g_Run.hints.exact);
        Open(0, s % 16);
        for (int tab = 0; tab < 3; ++tab) {
            const unsigned n = g_Menu.CountForTest();
            for (unsigned i = 0; i < n; ++i) {
                Shot(nullptr);
                Press(Down);
            }
            Press(R);
        }
    }

    // Random buttons: never more spent than there was, and everything adds up.
    for (int round = 0; round < 60; ++round) {
        srand(round);
        Values w = DefaultValues();
        for (auto id : {Id::HintItemRegion, Id::HintItemExact, Id::HintShrineRegion, Id::HintShrineExact, Id::HintBeastRegion, Id::HintBeastExact, Id::HintRegionCheck})
            w[id] = (int16_t)(rand() % 6);
        char seed[12];
        sprintf(seed, "%d", rand());
        Fresh(w, seed, 100 + round);
        for (auto& d : g_World.done) d = (uint8_t)(rand() & rand() & rand());
        const int have = rand() % 200;
        Open(have);
        Pad p{};
        for (int i = 0; i < 1500; ++i) {
            for (auto b : kButtons)
                if (rand() % 6 == 0) p.*b = rand() % 3 == 0;
            if (!g_Menu.Tick(p)) Open(have - (int)g_Run.hints.spent, rand() % 16);
            if (g_Menu.TakeStar(to)) CHECK(fabsf(to[0]) < 5000 && fabsf(to[2]) < 4000);
            CHECK((int)g_Run.hints.spent <= have);
            if (i % 50 == 0) Shot(nullptr);
        }
        unsigned sum = 0;
        for (unsigned t = 0; t < HintBook::kTargets; ++t) {
            if (HintBook::Has(g_Run.hints.exact, t)) sum += Hints::Price(w, t, Kind::Exact);
            if (HintBook::Has(g_Run.hints.region, t)) sum += Hints::Price(w, t, Kind::Region);
        }
        for (unsigned r = 0; r < kMapRegions; ++r) if (g_Run.hints.checked >> r & 1) sum += w[Id::HintRegionCheck];
        CHECK(sum == g_Run.hints.spent);
    }
    printf("hint_test: %s (%d failed), at most %u quads\n", g_Fails ? "FAILED" : "ok", g_Fails, g_MaxQuads);
    return g_Fails != 0;
}
