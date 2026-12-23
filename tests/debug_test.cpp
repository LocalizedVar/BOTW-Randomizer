// The debug menu (rando/debug_menu.hpp) on a PC.
//   debug_test <Font_US.sbfarc or "-"> <Bootup_USen.pack or "-"> [render | a map: G-7, Dungeon012, RemainsWater]
#define _CRT_SECURE_NO_WARNINGS
#include "test_ui.hpp"
#include "wiixlaunch/botw/rando/debug_menu.hpp"

static DebugMenu g_Menu;
static Run g_Run;
static Spoiler::Names g_Names;
static DebugWorld g_World;
static float g_Pos[3] = {-1000, 200, 1900};

static void Shot(const char* name) {
    g_Canvas.Begin(&g_Fonts); g_Menu.Draw(g_Canvas);
    if (g_Canvas.Count() / 6 > g_MaxQuads) g_MaxQuads = g_Canvas.Count() / 6;
    CHECK(g_Canvas.dropped == 0);
    if (g_Render && name) { Background(); DrawAll(); Write(name); }
}
static bool Press(int b, int n = 1) {
    bool open = true;
    for (int i = 0; i < n; ++i) for (int down = 1; down >= 0; --down) { Pad p{}; p.*kButtons[b] = down != 0; if (!g_Menu.Tick(p, g_Pos)) open = false; }
    return open;
}
static void Open(const char* map) {
    g_World.run = &g_Run; g_World.names = &g_Names; g_World.map.Clear().Add(map);
    for (int i = 0; i < 3; ++i) g_World.pos[i] = g_Pos[i];
    g_Menu.Open(g_World);
    for (int i = 0; i < 20; ++i) CHECK(g_Menu.Tick(Pad{}, g_Pos));
}
static void TypeText(const char* s, int r) {
    static const char* const rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-_."};
    int c = 0;
    for (; *s; ++s) for (int i = 0; i < 4; ++i) for (int k = 0; k < 10; ++k) if (rows[i][k] == *s) {
        Press(Down, (i - r + 5) % 5); Press(Right, (k - c + 10) % 10); r = i; c = k; Press(A); i = 3; break;
    }
}
static float Off(const float* a, const float* b) { return fabsf(a[0] - b[0]) + fabsf(a[1] - b[1]) + fabsf(a[2] - b[2]); }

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
        for (unsigned k = 0; ; ++k) {
            Open(map);                  // the list comes back where it was: on item i
            CHECK(Press(A));
            Press(Down, k);             // wraps around after the last place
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
                        if (own ? Eq(ChestPlaces::kPlaceLabels[r.place], map) : !inside) { chest = true; ++reached[r.chest]; }
                    }
                }
                for (const auto& s : ChestPlaces::kShrines) { const float at[3] = {s.x, s.y + 0.5f, s.z}; door |= Off(at, to) < 0.01f; }
                bool loose = false;
                for (unsigned q = 0; q < Loose::kSpotCount; ++q) {
                    const auto& s = Loose::kSpots[q];
                    const float at[3] = {(float)s.x, s.y + 1.0f, (float)s.z};
                    if (Off(at, to) < 0.01f) { loose = true; ++lying[q]; }
                }
                for (unsigned q = 0; q < Loose::kPatchCount; ++q) {
                    const auto& s = Loose::kPatches[q];
                    const float at[3] = {(float)s.x, s.y + 1.0f, (float)s.z};
                    if (Off(at, to) < 0.01f) { loose = true; ++growing[q]; }
                }
                for (unsigned q = 0; q < KorokTable::kKorokCount; ++q) {
                    const auto& s = KorokTable::kKoroks[q];
                    const float at[3] = {(float)s.x, s.y + 1.0f, (float)s.z};
                    if (Off(at, to) < 0.01f) { loose = true; ++hiding[q]; }
                }
                CHECK(chest || ((door || loose) && !inside));
                g_Direct += chest; g_Entrance += door && !chest; g_Loose += loose && !chest && !door;
            } else { CHECK(!g_Menu.TakeWarp(to)); Press(B); Press(B); ++g_Refused; }
            ++total;
            const unsigned here = g_Menu.PlaceCountForTest();     // how many places this item has
            if (k + 1 >= here) break;
        }
        Open(map); Press(Down);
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
    printf("  on %-14s %4u to a chest, %3u to a shrine, %4u to a Korok or something loose or growing, %4u refused\n", map, g_Direct, g_Entrance, g_Loose, g_Refused);
}

int main(int argc, char** argv) {
    const int fuzz = argc > 4 && Eq(argv[3], "fuzz") ? atoi(argv[4]) : 0;            // random buttons, from this seed
    const char* only = argc > 3 && !fuzz && !Eq(argv[3], "render") ? argv[3] : nullptr;     // a map: every item and place from there
    g_Render = argc > 3 && !only && !fuzz;
    std::vector<uint8_t> z = argc > 1 ? Load(argv[1]) : std::vector<uint8_t>(), scratch(5 << 20);
    BuildAtlas(g_Fonts, g_Atlas, z.data(), (uint32_t)z.size(), scratch.data(), (uint32_t)scratch.size());
    const std::vector<uint8_t> pack = argc > 2 ? Load(argv[2]) : std::vector<uint8_t>();
    static std::vector<uint8_t> text(Spoiler::kMessageMax);
    if (!pack.empty()) CHECK(Spoiler::LoadNames(g_Names, {pack.data(), (uint32_t)pack.size()}, Spoiler::kPacks[0][1], text.data(), (uint32_t)text.size()));
    BuildRun(g_Run, DefaultValues(), "Zelda");

    // Items, search, places.
    Open("G-7"); Shot("debug_items");
    float to[3];
    if (g_Names.ok) {
        Press(Y); TypeText("diam", 1); Shot("debug_search"); Press(Plus); Shot("debug_found");
        Press(A); Shot("debug_places"); Press(B);
        Press(Y); Press(B, 4); TypeText("royal", 1); Press(Plus); Press(A); Shot("debug_loose"); Press(B); Press(Y); Press(B, 5); TypeText("diam", 1); Press(Plus);
        Press(Y); Press(B, 4); TypeText("orb", 1); Press(Plus); Press(A); Press(Down, 3); Shot("debug_shrine"); Press(B); Press(Y); Press(B, 3); TypeText("korok", 1); Press(Plus); Press(A); Shot("debug_korok"); Press(B);
        Press(Y); Press(B, 5); TypeText("topaz", 1); Press(Plus); Press(A); Press(Down, 2); Shot("debug_wild"); Press(B);
        Press(Y); Press(B, 5); TypeText("orb", 1); Press(Plus); Press(A); Press(Down, 3);
        CHECK(!Press(A) || !g_Menu.TakeWarp(to)); g_Menu.TakeWarp(to);
        Open("G-7"); Press(Y); Press(B, 3); TypeText("zzz", 1); Press(Plus); Shot("debug_nothing"); Press(A); Press(X);
        Press(B);
    }
    // Position: typed, stepped, moved, and back again.
    Open("G-7"); Press(R); Press(A); TypeText("-1032.5", 0); Shot("debug_number"); Press(Plus);
    Press(Down); Press(A); TypeText("294", 0); Press(Plus); Press(Right); Press(Down); Press(A); TypeText("99999", 0); Press(Plus);
    Press(A); TypeText("1.2.3", 0); Press(Plus); Press(Minus);      // refused
    Press(Down); Shot("debug_position"); CHECK(!Press(A));
    { const float want[3] = {-1032.5f, 295, 4000}; CHECK(g_Menu.TakeWarp(to) && Off(to, want) < 0.01f && !g_Menu.TakeWarp(to)); }
    const float before[3] = {g_Pos[0], g_Pos[1] + 0.5f, g_Pos[2]};
    g_Pos[0] = -1032.5f; g_Pos[1] = 295; g_Pos[2] = 3000;
    Open("D-8"); Press(Down, 2); Shot("debug_back"); CHECK(!Press(A)); CHECK(g_Menu.TakeWarp(to) && Off(to, before) < 0.01f);
    Open("Dungeon012"); CHECK(Press(A)); CHECK(!g_Menu.TakeWarp(to)); Press(B);     // the last spot is on another map
    // Pins.
    Open("G-7"); Press(R); Shot("debug_nopins"); CHECK(Press(A)); Press(B);
    g_World.pinCount = 12;
    for (int i = 0; i < 12; ++i) { g_World.pins[i][0] = 300.0f * i - 1500; g_World.pins[i][1] = 100; g_World.pins[i][2] = 1000; }
    Open("G-7"); Shot("debug_pins"); CHECK(!Press(A));
    CHECK(g_Menu.TakeWarp(to) && to[1] == 101 && fabsf(to[0] - g_Pos[0]) <= 150);
    Open("Dungeon012"); CHECK(Press(A)); CHECK(!g_Menu.TakeWarp(to));

    // Map squares, as the game counts them.
    CHECK(Eq(MapSquare(-4337, -2723).s, "MainField/A-2") && Eq(MapSquare(15, 2135).s, "MainField/F-7") && Eq(MapSquare(-1200, 1800).s, "MainField/D-6"));
    CHECK(Eq(MapSquare(-6000, -9000).s, "MainField/A-1") && Eq(MapSquare(5000, 4000).s, "MainField/J-8"));

    // Every item and every place, from the field, a shrine, a Divine Beast.
    Press(R);
    if (only) { Everywhere(only, only[1] != '-'); printf("debug_test %s: %s (%d failed)\n", only, g_Fails ? "FAILED" : "ok", g_Fails); return g_Fails != 0; }

    if (!fuzz) { printf("debug_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails); return g_Fails != 0; }

    // Random buttons.
    srand(fuzz);
    unsigned opens = 0, warps = 0;
    Pad p{};
    for (int i = 0; i < 50000; ++i) {
        for (auto b : kButtons) if (rand() % 6 == 0) p.*b = rand() % 3 == 0;
        if (!g_Menu.Tick(p, g_Pos)) {
            if (g_Menu.TakeWarp(to)) { ++warps; CHECK(to[0] >= -5000.0f && to[0] <= 5000.0f && to[1] > -600 && to[1] < 3100); for (int k = 0; k < 3; ++k) g_Pos[k] = to[k]; }
            static const char* const maps[] = {"G-7", "Dungeon012", "RemainsFire", "", "Dungeon130"};
            g_World.pinCount = rand() % 80;
            for (auto& q : g_World.pins) { q[0] = (float)(rand() % 9000 - 4500); q[1] = (float)(rand() % 1500); q[2] = (float)(rand() % 7000 - 3500); }
            for (float& c : g_World.pins[0]) c = 50;
            g_World.map.Clear().Add(maps[rand() % 5]);
            if (rand() % 20 == 0) { char s[12]; sprintf(s, "%d", rand()); Values v = DefaultValues(); v[Id::Chests] = (int16_t)(rand() % 3); v[Id::OldMan] = (int16_t)(rand() % 4); v[Id::World] = (int16_t)(rand() % 3); v[Id::Progression] = (int16_t)(rand() % 2); BuildRun(g_Run, v, s); }
            g_Menu.Open(g_World); ++opens;
        }
        if (i % 50 == 0) Shot(nullptr);
    }
    printf("fuzz: %u opens, %u warps, at most %u of %u quads\n", opens, warps, g_MaxQuads, Canvas::kMaxQuads);
    printf("debug_test fuzz %d: %s (%d failed)\n", fuzz, g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
