// The debug menu (rando/debug_menu.hpp) on a PC.
//   debug_test <Font_US.sbfarc or "-"> <Bootup_USen.pack or "-"> [render | a map: G-7, Dungeon012, RemainsWater]
#define _CRT_SECURE_NO_WARNINGS
#include <set>
#include <string>
#include "test_ui.hpp"
#include "rando/debug_menu.hpp"

static DebugMenu g_Menu;
static Run g_Run;
static Spoiler::Names g_Names;
static DebugWorld g_World;
static float g_Pos[3] = {-1000, 200, 1900};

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
            if (!g_Menu.Tick(p, g_Pos)) open = false;
        }
    return open;
}
static void Open(const char* map) {
    g_World.run = &g_Run;
    g_World.names = &g_Names;
    g_World.map.Clear().Add(map);
    for (int i = 0; i < 3; ++i) g_World.pos[i] = g_Pos[i];
    g_Menu.Open(g_World);
    for (int i = 0; i < 20; ++i) CHECK(g_Menu.Tick(Pad{}, g_Pos));
}
static void TypeText(const char* s, int r) {
    static const char* const rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-_."};
    int c = 0;
    for (; *s; ++s)
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 10; ++k)
                if (rows[i][k] == *s) {
                    Press(Down, (i - r + 5) % 5);
                    Press(Right, (k - c + 10) % 10);
                    r = i;
                    c = k;
                    Press(A);
                    i = 3;
                    break;
                }
}
static float Off(const float* a, const float* b) { return fabsf(a[0] - b[0]) + fabsf(a[1] - b[1]) + fabsf(a[2] - b[2]); }

// ---- Give Items: the game's side of it ------------------------------------
static unsigned g_Orders = 0;
static bool Answer(const char* why = "", unsigned less = 0) {    // gives what was asked for
    Order o{};
    if (!g_Menu.TakeOrder(o)) return false;
    ++g_Orders;
    CHECK(o.names >= 1 && o.names <= kAbilityCount && (o.times == 1 || o.times == 10));
    for (unsigned n = 0; n < o.names; ++n)
        for (unsigned i = 0; i < kItemCount; ++i)
            if (Eq(o.name[n], kItemNames[i]) && OnlyOne(i)) {
                CHECK(!g_World.have[i] && o.times == 1);
                if (!less) g_World.have[i] = true;
            }
    g_Menu.Given(o.names * o.times - less, why, g_World.have);
    return true;
}
static bool Listed(const char* actor) {
    for (unsigned i = 0; i < g_Menu.GiftCountForTest(); ++i)
        if (Eq(g_Menu.GiftForTest(i), actor)) return true;
    return false;
}
static void Gifts() {
    Values v = DefaultValues();
    v[Id::LinkAbilities] = (1 << kAbilityCount) - 1;
    BuildRun(g_Run, v, "Zelda");
    Open("G-7");
    Press(L);
    // Every ability that is an item in this run, in order; jumping comes with climbing.
    CHECK(g_Menu.GiftCountForTest() == kAbilityCount - 1 && Listed("Obj_Ability_Climb") && !Listed("Obj_Ability_Jump"));
    Shot("debug_give");
    CHECK(Press(A) && Answer() && g_World.have[AbilityItem(Ability::Climb)] && g_Orders == 1);
    Shot("debug_given");
    Press(A);
    CHECK(!Answer());    // he has it
    Press(Down);
    Press(A);
    Press(A);
    CHECK(Answer("There is no room for more", 1) && !Answer());    // one order at a time
    Press(X);
    CHECK(Answer());
    Press(X);
    CHECK(!Answer());
    for (unsigned a = 0; a < kAbilityCount; ++a) CHECK(g_World.have[kFirstAbility + a] == (a != static_cast<unsigned>(Ability::Jump)));
    // All that chests and rewards hold is in one of the groups, except for what is left out on purpose.
    static bool there[kItemCount];
    unsigned counts[7], all = 0;
    for (unsigned g = 0; g < 7; ++g) {
        counts[g] = g_Menu.GiftCountForTest();
        all += counts[g];
        for (unsigned i = 0; i < kItemCount; ++i) there[i] |= Listed(kItemNames[i]);
        for (unsigned i = 0; i < counts[g]; ++i)
            for (unsigned k = 0; k < i; ++k)
                CHECK(!Eq(g_Menu.GiftForTest(i), g_Menu.GiftForTest(k)) && !Eq(g_Menu.GiftNameForTest(i), g_Menu.GiftNameForTest(k)));
        if (g == 1) {
            CHECK(Listed("PlayerStole2") && Listed("Obj_Soul_Urbosa") && Listed("PutRupee_Gold"));
            Shot("debug_give_special");
            Press(X);
            CHECK(!Answer());
            Press(Down);
            Press(X);
            CHECK(Answer());
        }
        if (g == 2) {
            CHECK(Listed("Weapon_Sword_070") && Listed("Weapon_Sword_502"));
            Shot("debug_give_weapons");
            Press(X);
            CHECK(!Answer());
            Press(A);
            CHECK(Answer());
        }
        if (g == 3) {
            CHECK(Listed("NormalArrow") && Listed("AncientArrow") && Listed("Weapon_Bow_001"));
            Shot("debug_give_bows");
        }
        if (g == 5) {
            CHECK(Listed("Armor_001_Upper") && !Listed("Armor_001_Head_B"));
            if (g_Names.ok) CHECK(!Listed("Armor_Default_Head"));
            Shot("debug_give_armor");
        }
        if (g == 6) {
            Press(X);
            CHECK(Answer("There is no room for more", 4));
            Shot("debug_give_food");
        }
        Press(Right);
    }
    CHECK(g_Menu.GiftCountForTest() == counts[0]);    // around once
    for (unsigned i = 0; i < kItemCount; ++i) {
        const char* n = kItemNames[i];
        const bool out = Eq(n, "KeySmall") || Eq(n, "Obj_Maracas") || Eq(n, "Obj_HintStone") || Eq(n, "Obj_Armor_115_Head") || Eq(n, "Obj_Ability_Jump") ||
                         StartsWith(n, "GameRomHorse") || (n[0] == 'O' && strstr(n, "Arrow"));
        if (g_Names.ok && !g_Names.item[FindItem(Fnv32("Armor_176_Head"))].n && !there[i] && !g_Names.item[i].n) continue;    // 1.0.0: gear of the DLC
        if (there[i] == out) printf("  %s: %s\n", n, out ? "listed" : "missing");
        CHECK(there[i] != out);
    }
    printf("give: %u things (%u abilities, %u special, %u weapons, %u bows and arrows, %u shields, %u armor, %u food and materials)\n", all, counts[0],
           counts[1], counts[2], counts[3], counts[4], counts[5], counts[6]);
    if (g_Names.ok) {    // a search goes through all groups; B ends it
        Press(Y);
        TypeText("master", 1);
        Press(Plus);
        CHECK(Listed("Weapon_Sword_070") && g_Menu.GiftCountForTest() == 1);
        Shot("debug_give_search");
        CHECK(Press(A) && Answer());
        CHECK(Press(B));
        CHECK(g_Menu.GiftCountForTest() == counts[0]);
    }
    CHECK(!Press(B));
    // What was asked for before the menu closed isn't waited for after.
    for (bool& h : g_World.have) h = false;
    Open("G-7");
    Press(A);
    Press(B);
    Open("G-7");
    CHECK(!Answer());
    Press(A);
    CHECK(Answer());
    // Nothing locked: no abilities to give.
    v[Id::LinkAbilities] = 0;
    BuildRun(g_Run, v, "Zelda");
    Open("G-7");
    CHECK(g_Menu.GiftCountForTest() == 0);
    Press(A);
    Press(X);
    CHECK(!Answer());
    Shot("debug_give_none");
    for (bool& h : g_World.have) h = false;
    BuildRun(g_Run, DefaultValues(), "Zelda");
    Press(R);    // back to the first page, the route
}

// ---- the route ------------------------------------------------------------
static void Take(unsigned place) { g_World.taken[place / 8] |= 1 << place % 8; }
static void RouteTab() {
    Values v = DefaultValues();
    v[Id::LinkAbilities] = Val::AbilitiesAll;
    v[Id::WinConditions] = Val::WinAll;
    v[Id::ShrineEntrances] = v[Id::BeastEntrances] = 1;
    v[Id::MasterSword] = Val::SwordChest;
    BuildRun(g_Run, v, "Zelda");
    Open("D-7");
    const Route::Steps& all = g_Menu.RouteForTest();
    CHECK(all.count > 25 && g_Menu.RouteCursorForTest() == 0);
    Shot("debug_route");
    // Every step from the open: a warp to its chest or entrance, or a word on why not.
    unsigned warps = 0;
    for (unsigned i = 0; i < all.count; ++i) {
        const Route::Step s = all.list[i];
        float to[3] = {};
        const bool open = Press(A), went = g_Menu.TakeWarp(to);
        CHECK(open != went);
        warps += went;
        if (went && s.at.star) CHECK(fabsf(to[0] - s.at.spot.at[0]) < 2 && fabsf(to[2] - s.at.spot.at[2]) < 2);
        if (went) {
            Open("D-7");    // starts at the first step that isn't done
            CHECK(g_Menu.RouteCursorForTest() == 0);
            Press(Down, i);
        }
        CHECK(g_Menu.RouteCursorForTest() == (int)i);
        if (s.goal == Route::kLeave || s.goal == Route::kGanon) CHECK(went);
        if (s.goal == Route::kMemories) CHECK(!went);
        if (i == 7 || (s.goal >= Route::kClear && s.goal < Route::kPower && s.at.gate < (int)kMonkCount)) Shot("debug_route_step");
        Press(Down);
    }
    CHECK(g_Menu.RouteCursorForTest() == 0);    // around once
    printf("route: %u steps, a warp to %u of them\n", all.count, warps);
    CHECK(warps + 6 > all.count);
    Press(Right);
    CHECK(g_Menu.RouteCursorForTest() == 9);
    Press(Left, 2);
    CHECK(g_Menu.RouteCursorForTest() == 0);
    Press(Left);
    CHECK(g_Menu.RouteCursorForTest() == 0);
    // Done: what the game says, and items he has. It opens on the first step that is left.
    for (unsigned i = 0; i < 12; ++i) {
        const unsigned goal = all.list[i].goal, item = Route::ItemOf(goal);
        if (item < kItemCount && OnlyOne(item)) g_World.have[item] = true;
        else g_World.steps |= Route::One(goal);
    }
    Open("D-7");
    CHECK(g_Menu.RouteCursorForTest() == 12);
    Shot("debug_route_done");
    for (bool& h : g_World.have) h = false;
    g_World.steps = ~0ull;
    Open("D-7");
    CHECK(g_Menu.RouteCursorForTest() == (int)all.count - 1);
    g_World.steps = 0;
    Open("Dungeon012");
    CHECK(Press(A));    // leave first
    // Places that were searched: counted, and last in the list.
    BuildRun(g_Run, DefaultValues(), "Zelda");
    for (unsigned p = 0; p < Places::kFirstWild; ++p)
        if (p % 3 == 0) Take(p);
    Open("D-7");
    Press(R);
    if (g_Names.ok) {
        Press(Y);
        TypeText("diam", 1);
        Press(Plus);
        Shot("debug_searched");
        Press(A);
        Shot("debug_searched_places");
        Press(Up);
        Shot("debug_searched_last");
        Press(B);
        Press(X);
    }
    Press(L);
    for (uint8_t& b : g_World.taken) b = 0;

    // The names of the flags: one for each place, and none twice, except for a Champion and his Divine Beast.
    std::set<std::string> names;
    unsigned none = 0, twice = 0;
    for (unsigned p = 0; p < Places::kFirstWild; ++p) {
        const Str<80> n = Places::Flag(p);
        CHECK(n.n < 79);
        if (!n.n) ++none;
        else if (!names.insert(n.s).second) ++twice;
    }
    CHECK(none == kStatueCount + 5 && twice == kBeastCount);
    CHECK(names.count("Clear_Dungeon007") && names.count("Clear_Dungeon135") && names.count("Clear_RemainsWind") && names.count("Bottle_Mes_Finish") &&
          names.count("BalladOfHeroRito_Finish") && names.count("MainField_Npc_HiddenKorokGround_8592007") + names.count("MainField_Npc_HiddenKorokFly_8592007"));
}

// Opens the menu on `map`, goes through every item and place and warps to
// each. Counts what a warp led to; every chest must have been reached.
static unsigned g_Direct, g_Entrance, g_Loose, g_Refused;
static void Everywhere(const char* map, bool inside) {
    g_Direct = g_Entrance = g_Loose = g_Refused = 0;
    static int reached[kChestCount];
    for (int& r : reached) r = 0;
    static int lying[Loose::kSpotCount];
    for (int& r : lying) r = 0;
    static int hiding[KorokTable::kKorokCount], growing[Loose::kPatchCount];
    for (int& r : hiding) r = 0;
    for (int& r : growing) r = 0;
    const unsigned items = g_Menu.ItemCountForTest();
    unsigned total = 0;
    for (unsigned i = 0; i < items; ++i) {
        for (unsigned k = 0;; ++k) {
            Open(map);    // the list comes back where it was: on item i
            CHECK(Press(A));
            Press(Down, k);    // wraps around after the last place
            const bool open = Press(A);
            float to[3];
            if (!open) {
                CHECK(g_Menu.TakeWarp(to));
                CHECK(to[0] >= -5000 && to[0] <= 5000 && to[2] >= -4000 && to[2] <= 4000);
                bool chest = false, door = false;
                for (const auto& r : ChestPlaces::kRows) {
                    const float at[3] = {(float)r.x, r.y + 2.0f, (float)r.z};
                    if (Off(at, to) < 0.01f) {
                        const bool own = (kChests[r.chest].flags & (kShrine | kBeast)) != 0;
                        if (own ? Eq(ChestPlaces::kPlaceLabels[r.place], map) : !inside) {
                            chest = true;
                            ++reached[r.chest];
                        }
                    }
                }
                for (const auto& s : ChestPlaces::kShrines) {
                    const float at[3] = {s.x, s.y + 0.5f, s.z};
                    door |= Off(at, to) < 0.01f;
                }
                bool loose = false;
                for (unsigned q = 0; q < Loose::kSpotCount; ++q) {
                    const auto& s = Loose::kSpots[q];
                    const float at[3] = {(float)s.x, s.y + 1.0f, (float)s.z};
                    if (Off(at, to) < 0.01f) {
                        loose = true;
                        ++lying[q];
                    }
                }
                for (unsigned q = 0; q < Loose::kPatchCount; ++q) {
                    const auto& s = Loose::kPatches[q];
                    const float at[3] = {(float)s.x, s.y + 1.0f, (float)s.z};
                    if (Off(at, to) < 0.01f) {
                        loose = true;
                        ++growing[q];
                    }
                }
                for (unsigned q = 0; q < KorokTable::kKorokCount; ++q) {
                    const auto& s = KorokTable::kKoroks[q];
                    const float at[3] = {(float)s.x, s.y + 1.0f, (float)s.z};
                    if (Off(at, to) < 0.01f) {
                        loose = true;
                        ++hiding[q];
                    }
                }
                CHECK(chest || ((door || loose) && !inside));
                g_Direct += chest;
                g_Entrance += door && !chest;
                g_Loose += loose && !chest && !door;
            } else {
                CHECK(!g_Menu.TakeWarp(to));
                Press(B);
                Press(B);
                ++g_Refused;
            }
            ++total;
            const unsigned here = g_Menu.PlaceCountForTest();    // how many places this item has
            if (k + 1 >= here) break;
        }
        Open(map);
        Press(Down);
        if (i % 40 == 0) Shot(nullptr);
        Press(B);
    }
    CHECK(total == kChestCount + kSpotCount + 1 + Loose::kSpotCount + Loose::kPatchCount);
    for (int r : lying) CHECK((r > 0) == !inside);
    for (int r : hiding) CHECK((r > 0) == !inside);
    for (int r : growing) CHECK((r > 0) == !inside);
    for (unsigned i = 0; i < kChestCount; ++i) {
        const auto* row = &ChestPlaces::kRows[0];
        while (row->chest != i) ++row;
        const bool trial = (kChests[i].flags & kTrial) != 0, own = trial || (kChests[i].flags & (kShrine | kBeast)) != 0;
        CHECK((reached[i] > 0) == (own ? Eq(trial ? "AocField" : ChestPlaces::kPlaceLabels[row->place], map) : !inside));
    }
    printf("  on %-14s %4u to a chest, %3u to a shrine, %4u to a Korok or something loose or growing, %4u refused\n", map, g_Direct, g_Entrance, g_Loose,
           g_Refused);
}

int main(int argc, char** argv) {
    const int fuzz = argc > 4 && Eq(argv[3], "fuzz") ? atoi(argv[4]) : 0;                  // random buttons, from this seed
    const char* only = argc > 3 && !fuzz && !Eq(argv[3], "render") ? argv[3] : nullptr;    // a map: every item and place from there
    g_Render = argc > 3 && !only && !fuzz;
    std::vector<uint8_t> z = argc > 1 ? Load(argv[1]) : std::vector<uint8_t>(), scratch(5 << 20);
    BuildAtlas(g_Fonts, g_Atlas, z.data(), (uint32_t)z.size(), scratch.data(), (uint32_t)scratch.size());
    const std::vector<uint8_t> pack = argc > 2 ? Load(argv[2]) : std::vector<uint8_t>();
    static std::vector<uint8_t> text(Spoiler::kMessageMax);
    if (!pack.empty()) CHECK(Spoiler::LoadNames(g_Names, Ui::impl::Archive(pack.data(), (uint32_t)pack.size()), Spoiler::kPacks[0][1], text.data(), (uint32_t)text.size()));
    BuildRun(g_Run, DefaultValues(), "Zelda");

    if (!only && !fuzz) Gifts();
    if (!only && !fuzz) RouteTab();

    // Items, search, places.
    BuildRun(g_Run, DefaultValues(), "Zelda");
    Open("G-7");
    Press(R);    // past the route
    Shot("debug_items");
    float to[3];
    if (g_Names.ok) {
        Press(Y);
        TypeText("diam", 1);
        Shot("debug_search");
        Press(Plus);
        Shot("debug_found");
        Press(A);
        Shot("debug_places");
        Press(B);
        Press(Y);
        Press(B, 4);
        TypeText("royal", 1);
        Press(Plus);
        Press(A);
        Shot("debug_loose");
        Press(B);
        Press(Y);
        Press(B, 5);
        TypeText("diam", 1);
        Press(Plus);
        Press(Y);
        Press(B, 4);
        TypeText("orb", 1);
        Press(Plus);
        Press(A);
        Press(Down, 3);
        Shot("debug_shrine");
        Press(B);
        Press(Y);
        Press(B, 3);
        TypeText("korok", 1);
        Press(Plus);
        Press(A);
        Shot("debug_korok");
        Press(B);
        Press(Y);
        Press(B, 5);
        TypeText("topaz", 1);
        Press(Plus);
        Press(A);
        Press(Down, 2);
        Shot("debug_wild");
        Press(B);
        Press(Y);
        Press(B, 5);
        TypeText("orb", 1);
        Press(Plus);
        Press(A);
        Press(Down, 3);
        CHECK(!Press(A) || !g_Menu.TakeWarp(to));
        g_Menu.TakeWarp(to);
        Open("G-7");
        Press(Y);
        Press(B, 3);
        TypeText("zzz", 1);
        Press(Plus);
        Shot("debug_nothing");
        Press(A);
        Press(X);
        Press(B);
    }
    // Position: typed, stepped, moved, and back again.
    Open("G-7");
    Press(R);
    Press(A);
    TypeText("-1032.5", 0);
    Shot("debug_number");
    Press(Plus);
    Press(Down);
    Press(A);
    TypeText("294", 0);
    Press(Plus);
    Press(Right);
    Press(Down);
    Press(A);
    TypeText("99999", 0);
    Press(Plus);
    Press(A);
    TypeText("1.2.3", 0);
    Press(Plus);
    Press(Minus);    // refused
    Press(Down);
    Shot("debug_position");
    CHECK(!Press(A));
    {
        const float want[3] = {-1032.5f, 295, 4000};
        CHECK(g_Menu.TakeWarp(to) && Off(to, want) < 0.01f && !g_Menu.TakeWarp(to));
    }
    const float before[3] = {g_Pos[0], g_Pos[1] + 0.5f, g_Pos[2]};
    g_Pos[0] = -1032.5f;
    g_Pos[1] = 295;
    g_Pos[2] = 3000;
    Open("D-8");
    Press(Down, 2);
    Shot("debug_back");
    CHECK(!Press(A));
    CHECK(g_Menu.TakeWarp(to) && Off(to, before) < 0.01f);
    Open("Dungeon012");
    CHECK(Press(A));
    CHECK(!g_Menu.TakeWarp(to));
    Press(B);    // the last spot is on another map
    // Pins.
    Open("G-7");
    Press(R);
    Shot("debug_nopins");
    CHECK(Press(A));
    Press(B);
    g_World.pinCount = 12;
    for (int i = 0; i < 12; ++i) {
        g_World.pins[i][0] = 300.0f * i - 1500;
        g_World.pins[i][1] = 100;
        g_World.pins[i][2] = 1000;
    }
    Open("G-7");
    Shot("debug_pins");
    CHECK(!Press(A));
    CHECK(g_Menu.TakeWarp(to) && to[1] == 101 && fabsf(to[0] - g_Pos[0]) <= 150);
    Open("Dungeon012");
    CHECK(Press(A));
    CHECK(!g_Menu.TakeWarp(to));

    // Map squares, as the game counts them.
    CHECK(Eq(MapSquare(-4337, -2723).s, "MainField/A-2") && Eq(MapSquare(15, 2135).s, "MainField/F-7") && Eq(MapSquare(-1200, 1800).s, "MainField/D-6"));
    CHECK(Eq(MapSquare(-6000, -9000).s, "MainField/A-1") && Eq(MapSquare(5000, 4000).s, "MainField/J-8"));

    // Every item and every place, from the field, a shrine, a Divine Beast.
    Press(R, 3);    // from Map Pins, past Give Items and the route, to Find Items
    if (only) {
        Everywhere(only, only[1] != '-');
        printf("debug_test %s: %s (%d failed)\n", only, g_Fails ? "FAILED" : "ok", g_Fails);
        return g_Fails != 0;
    }

    if (!fuzz) {
        printf("debug_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails);
        return g_Fails != 0;
    }

    // Random buttons.
    srand(fuzz);
    unsigned opens = 0, warps = 0;
    Pad p{};
    for (int i = 0; i < 50000; ++i) {
        for (auto b : kButtons)
            if (rand() % 6 == 0) p.*b = rand() % 3 == 0;
        const bool open = g_Menu.Tick(p, g_Pos);
        if (rand() % 3 == 0) Answer(rand() % 2 ? "There is no room for more" : "", rand() % 4 ? 0 : 1);
        if (!open) {
            if (g_Menu.TakeWarp(to)) {
                ++warps;
                CHECK(to[0] >= -5000.0f && to[0] <= 5000.0f && to[1] > -600 && to[1] < 3100);
                for (int k = 0; k < 3; ++k) g_Pos[k] = to[k];
            }
            static const char* const maps[] = {"G-7", "Dungeon012", "RemainsFire", "", "Dungeon130"};
            g_World.pinCount = rand() % 80;
            for (auto& q : g_World.pins) {
                q[0] = (float)(rand() % 9000 - 4500);
                q[1] = (float)(rand() % 1500);
                q[2] = (float)(rand() % 7000 - 3500);
            }
            for (float& c : g_World.pins[0]) c = 50;
            g_World.map.Clear().Add(maps[rand() % 5]);
            for (bool& h : g_World.have) h = false;
            for (uint8_t& b : g_World.taken) b = (uint8_t)rand();
            g_World.steps = (uint64_t)rand() << 30 ^ (uint64_t)rand() << 15 ^ rand();
            if (rand() % 20 == 0) {
                char s[12];
                sprintf(s, "%d", rand());
                Values v = DefaultValues();
                v[Id::Chests] = (int16_t)(rand() % 3);
                v[Id::OldMan] = (int16_t)(rand() % 4);
                v[Id::World] = (int16_t)(rand() % 3);
                v[Id::Progression] = rand() % 32;
                v[Id::LinkAbilities] = rand() % (1 << kAbilityCount);
                BuildRun(g_Run, v, s);
            }
            g_Menu.Open(g_World);
            ++opens;
        }
        if (i % 50 == 0) Shot(nullptr);
    }
    printf("fuzz: %u opens, %u warps, %u orders, at most %u of %u quads\n", opens, warps, g_Orders, g_MaxQuads, Canvas::kMaxQuads);
    printf("debug_test fuzz %d: %s (%d failed)\n", fuzz, g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
