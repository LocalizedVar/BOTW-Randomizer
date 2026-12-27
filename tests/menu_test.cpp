// The New Game menu (rando/menu.hpp) on a PC: renders its pages to images,
// walks through the preset and seed typing flows, then presses random buttons.
//   menu_test <Font_US.sbfarc or "-"> [render]
#define _CRT_SECURE_NO_WARNINGS
#include <cctype>
#include <string>
#include "test_ui.hpp"
#include "rando/menu.hpp"

static Menu g_Menu;

static void Frame() {
    g_Canvas.Begin(&g_Fonts);
    g_Menu.Draw(g_Canvas);
    if (g_Canvas.Count() / 6 > g_MaxQuads) g_MaxQuads = g_Canvas.Count() / 6;
    CHECK(g_Canvas.dropped == 0);
}
static void Shot(const char* name) {
    Frame();
    if (!g_Render || !name) return;
    Background();
    DrawAll();
    Write(name);
}

// ---- pressing buttons -----------------------------------------------------
static Result Press(int b, int n = 1) {
    Result last = Result::Open;
    for (int i = 0; i < n; ++i)
        for (int down = 1; down >= 0; --down) {
            Pad p{};
            p.*kButtons[b] = down != 0;
            const Result r = g_Menu.Tick(p, 1234567 + i);
            if (r != Result::Open) last = r;
        }
    return last;
}
static void Idle(int n) {
    for (int i = 0; i < n; ++i) g_Menu.Tick(Pad{}, 1);
}

// Types on the open keyboard by moving the cursor (lower case and digits).
static void TypeText(const char* s, int r = 1) {    // r: the row the cursor is in
    static const char* const rows[4] = {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-_."};
    int c = 0;
    for (; *s; ++s) {
        if (*s == ' ') {
            Press(Y);
            continue;
        }
        for (int i = 0; i < 4; ++i)
            for (int k = 0; k < 10; ++k)
                if (rows[i][k] == *s) {
                    Press(Down, (i - r + 5) % 5);
                    Press(Right, (k - c + 10) % 10);
                    r = i;
                    c = k;
                }
        Press(A);
    }
}
static void TypeNumber(const char* s) {    // the keyboard opens on 1
    int c = 0;
    for (; *s; ++s) {
        const int k = *s == '0' ? 9 : *s - '1';
        Press(Right, (k - c + 10) % 10);
        c = k;
        Press(A);
    }
}
static void Fresh() {
    g_Menu = Menu();
    g_Menu.Open(9);
    Idle(30);
}

static void Flows() {
    Fresh();
    Shot("start");
    // One page per section. Every setting's last choice goes round to the first.
    for (unsigned s = 0; s < kSectionCount; ++s) {
        Press(R);
        Shot(kSections[s].title);
        for (unsigned i = 0; i < kSettingCount; ++i) {
            if (static_cast<unsigned>(kSettings[i].section) != s) continue;
            if (i == (unsigned)Id::Dlc) {    // greyed out, says why, and stays put without the DLC
                g_DlcInstalled = false;
                Shot("dlc_off");
                const int was = g_Menu.edit.v[i];
                Press(A);
                Press(Right);
                CHECK(g_Menu.edit.v[i] == was);
                Shot("dlc_refused");
                g_DlcInstalled = true;
            }
            if (kSettings[i].hasNeeds) {    // greyed out until the other one is on
                for (unsigned k = (unsigned)kSettings[i].needs; kSettings[k].hasNeeds; k = (unsigned)kSettings[k].needs)
                    g_Menu.edit[kSettings[k].needs] = Info(kSettings[k].needs).max;
                g_Menu.edit[kSettings[i].needs] = Info(kSettings[i].needs).vanilla;
                Str<48> off;
                off.Add(kSettings[i].key).Add("_off");
                Shot(off.s);
                const int32_t was = g_Menu.edit.v[i];
                Press(Right);
                CHECK(g_Menu.edit.v[i] == was);
                g_Menu.edit[kSettings[i].needs] = Info(kSettings[i].needs).max;
            }
            g_Menu.edit.v[i] = Top(kSettings[i]);
            Str<48> n;
            n.Add(kSettings[i].key);
            Shot(n.s);
            if (kSettings[i].flags) {    // a list to tick off, over the section
                const int32_t all = Top(kSettings[i]);
                const int rows = CountFlags(all);
                Press(A);
                Shot((n.Add("_list")).s);
                CHECK(g_Menu.edit.v[i] == all);
                Press(X);
                CHECK(g_Menu.edit.v[i] == 0);
                Press(A);
                CHECK(g_Menu.edit.v[i] == 1);
                Press(Up);
                Press(A);
                CHECK(g_Menu.edit.v[i] == (1 | 1 << FlagAt(kSettings[i], rows - 1)));
                Shot(n.Add("_two").s);
                Press(R);
                Press(Left);
                CHECK(CountFlags(g_Menu.edit.v[i]) == 2);
                Press(X);
                CHECK(g_Menu.edit.v[i] == all);
                Press(A);
                CHECK(CountFlags(g_Menu.edit.v[i]) == rows - 1);
                Press(Y);
                CHECK(g_Menu.edit.v[i] == kSettings[i].def);
                g_Menu.edit.v[i] = 0;
                Press(Down);
                for (int k = 0; k < rows; ++k) {
                    Press(A);
                    Shot(k == 14 ? "flags_scrolled" : nullptr);
                    Press(Down);
                }
                CHECK(g_Menu.edit.v[i] == all);
                Press(X);
                CHECK(Press(B) == Result::Open);
                CHECK(g_Menu.edit.v[i] == 0);
                n.Clear().Add(kSettings[i].key).Add("_off");
                Shot(n.s);
                g_Menu.edit.v[i] = all;
            } else if (!kSettings[i].choices) {    // a number stops at its ends; A types one
                Press(Right);
                CHECK(g_Menu.edit.v[i] == Top(kSettings[i]));
                Press(A);
                TypeNumber("7");
                if (Top(kSettings[i]) > 100) Shot("type_number");
                Press(Plus);
                CHECK(g_Menu.edit.v[i] == 7);
                Press(A);
                TypeNumber("99999");
                Press(Plus);
                CHECK(g_Menu.edit.v[i] == Top(kSettings[i]));
                Press(A);
                Press(Minus);
                CHECK(g_Menu.edit.v[i] == Top(kSettings[i]));
                Press(A);
                Press(Plus);
                Press(Down);
                Press(A);
                Press(Plus);
                Press(Minus);
                CHECK(g_Menu.edit.v[i] == Top(kSettings[i]));    // nothing, a letter: refused
                Press(A);
                TypeNumber("0");
                Press(Plus);
                CHECK(g_Menu.edit.v[i] == kSettings[i].min);
                Press(Left);
                CHECK(g_Menu.edit.v[i] == kSettings[i].min);
                Press(Right);
                CHECK(g_Menu.edit.v[i] == kSettings[i].min + kSettings[i].step);
            } else {
                Press(Right);
                CHECK(g_Menu.edit.v[i] == kSettings[i].min);
                Press(Left);
                CHECK(g_Menu.edit.v[i] == Top(kSettings[i]));
            }
            Press(Y);
            CHECK(g_Menu.edit.v[i] == kSettings[i].def);
            Press(Down);
        }
    }

    // New Preset, on the Start page: as many as there is room for, and the next is refused.
    const int full = kMaxPresets, end = full - 1;
    char last[24];
    sprintf(last, "race %d", 10 + end);
    Press(R);
    Press(Down, 3);
    char name[24];
    for (int i = 0; i < full; ++i) {
        sprintf(name, "race %d", 10 + i);
        g_Menu.edit = DefaultValues();
        g_Menu.edit[Id::EnemySpawns] = (int16_t)(i % 4);
        Press(A);
        TypeText(name);
        if (i == 3) Shot("keyboard");
        Press(Plus);
        CHECK((int)g_Menu.presets.count == i + 1);
        sprintf(name, "Race %d", 10 + i);
        CHECK(!strcmp(g_Menu.presets.items[i].name, name));
        {
            const PresetChange c = g_Menu.TakeChange();
            CHECK(c.kind == PresetChange::Save && !strcmp(c.name, name) && !memcmp(&c.values, &g_Menu.edit, sizeof(Values)) &&
                  g_Menu.TakeChange().kind == PresetChange::None);
        }
        if (i == 0) Shot("preset_new");
    }
    Press(A);
    Shot("presets_full");
    CHECK((int)g_Menu.presets.count == full);
    // Select Preset opens on the one in use, here the last. Back and L/R change nothing.
    Press(Down);
    Press(A);
    Shot("preset_list");
    {
        const Values v = g_Menu.edit;
        Press(R);
        Press(Down);
        Press(Up);
        CHECK(Press(Plus) == Result::Open);
        CHECK(Press(B) == Result::Open);
        CHECK(!memcmp(&v, &g_Menu.edit, sizeof v));
    }
    // Rename the last one, then delete it.
    Press(A);
    Press(X);
    Press(B, 7);
    TypeText("mine");
    Press(Plus);
    CHECK(!strcmp(g_Menu.presets.items[end].name, "mine") || !strcmp(g_Menu.presets.items[end].name, "Mine"));
    {
        const PresetChange c = g_Menu.TakeChange();
        CHECK(c.kind == PresetChange::Rename && SameName(c.before, last) && !strcmp(c.name, g_Menu.presets.items[end].name));
    }
    Press(Y);
    Shot("delete");
    Press(A);
    CHECK((int)g_Menu.presets.count == full && g_Menu.TakeChange().kind == PresetChange::None);    // "Go Back" is the default
    Press(Y);
    Press(Left);
    Press(A);
    CHECK((int)g_Menu.presets.count == end);
    {
        const PresetChange c = g_Menu.TakeChange();
        CHECK(c.kind == PresetChange::Delete && SameName(c.name, "mine"));
    }
    // The cursor is on the new last row. Loading it goes back to the Start page.
    Press(Down);
    Press(Up);
    Press(A);
    CHECK(!memcmp(&g_Menu.edit, &g_Menu.presets.items[end - 1].values, sizeof(Values)));
    Shot("preset_loaded");
    // Saving under a used name asks first.
    g_Menu.edit = VanillaValues();
    Press(Up);
    Press(A);
    TypeText("race 10");
    Press(Plus);
    Press(Left);
    Press(A);
    CHECK((int)g_Menu.presets.count == end && g_Menu.presets.items[0].values[Id::Chests] == Val::ChestsVanilla);
    Press(A);
    TypeText("standard");
    Press(Plus);
    CHECK((int)g_Menu.presets.count == end);
    Shot("name_taken");
    Press(Minus);
    // Load "Chaos", the second built-in.
    g_Menu.edit = DefaultValues();
    g_Menu.presets.count = 0;
    Press(Down);
    Press(A);
    Press(Down);
    Shot("chaos");
    Press(A);
    CHECK(g_Menu.edit[Id::Chests] == Val::ChestsRandom);

    // Mystery: what the seed rolls can't be changed and isn't shown.
    {
        g_Menu.edit = DefaultValues();
        g_Menu.edit[Id::Mystery] = 1;
        const Values was = g_Menu.edit;
        Press(R);
        Press(Down);
        Press(Right);
        Shot("mystery");
        CHECK(!memcmp(&was, &g_Menu.edit, sizeof was));
        Press(L);
        g_Menu.edit = DefaultValues();
        g_Menu.edit[Id::Chests] = Val::ChestsRandom;
    }
    // Export Preset shows a code, Import Preset takes it: also with a typo that is put right.
    {
        g_Menu.edit[Id::LinkAbilities] = Val::AbilitiesAll;
        g_Menu.edit[Id::StatsCustom] = 700;
        g_Menu.edit[Id::RandomStats] = 1;
        g_Menu.TakeChange();                               // the preset replaced above
        const Values mine = g_Menu.edit;
        std::string code = PresetCode::Write(mine).s;
        for (char& c : code) c = (char)tolower(c);
        Press(Down);
        Shot("start_export");
        Press(A);
        Shot("export");
        CHECK(Press(Plus) == Result::Open && Press(L) == Result::Open && Press(B) == Result::Open);
        CHECK(!memcmp(&mine, &g_Menu.edit, sizeof mine) && g_Menu.TakeChange().kind == PresetChange::None);
        g_Menu.edit = VanillaValues();
        const Values before = g_Menu.edit;
        Press(Down);
        Press(A);
        TypeText((code.substr(0, code.size() - 1) + (code.back() == 'z' ? "y" : "z")).c_str(), 0);
        Press(Plus);
        Shot("import_wrong");
        CHECK(!memcmp(&before, &g_Menu.edit, sizeof before));
        Press(Minus);
        Press(A);
        TypeText(code.c_str(), 0);
        Press(Plus);
        Shot("imported");
        CHECK(g_Menu.edit[Id::LinkAbilities] == Val::AbilitiesAll && g_Menu.edit[Id::StatsCustom] == 700 && g_Menu.edit[Id::Chests] == Val::ChestsRandom);
        CHECK(PresetCode::Write(g_Menu.edit).n == code.size());
        Press(Up, 2);
    }

    // Seed typing, then start. The typed seed stays after Back.
    Press(Up, 3);
    Press(A);
    for (int i = 0; i < 9; ++i) Press(B);
    TypeText("ganon");
    Press(Plus);
    CHECK(!strcmp(g_Menu.seed.s, "ganon"));
    Shot("seed");
    CHECK(Press(B) == Result::Back);
    g_Menu.Open(77);
    Idle(2);
    CHECK(!strcmp(g_Menu.seed.s, "ganon"));
    CHECK(g_Menu.edit[Id::Chests] == Val::ChestsRandom);
    Press(Plus);
    Shot("confirm");
    CHECK(Press(A) == Result::Start);
    CHECK(g_Menu.presets.hasLast && g_Menu.TakeChange().kind == PresetChange::LastUsed);
    g_Menu.Open(78);
    Idle(2);
    CHECK(strcmp(g_Menu.seed.s, "ganon"));    // a new game gets a new seed
    // A button held while the menu opens must not act.
    g_Menu.Open(79);
    Pad held{};
    held.a = held.plus = true;
    for (int i = 0; i < 40; ++i) CHECK(g_Menu.Tick(held, 1) == Result::Open);
}

static void Fuzz() {
    // Starts with a full list, so scrolling, renaming and deleting get their share.
    while (g_Menu.presets.count < kMaxPresets) {
        Preset& p = g_Menu.presets.items[g_Menu.presets.count];
        Str<20> n;
        n.Add("P").Num(g_Menu.presets.count++);
        SetPresetName(p, n.s);
        p.values = DefaultValues();
    }
    srand(7);
    int starts = 0, backs = 0;
    unsigned most = 0;
    for (int i = 0; i < 400000; ++i) {
        Pad p{};
        for (int b = 0; b < 12; ++b)
            if (rand() % (b == B ? 60 : b == Plus ? 25 : 7) == 0) p.*kButtons[b] = true;
        const Result r = g_Menu.Tick(p, (uint64_t)rand());
        starts += r == Result::Start;
        backs += r == Result::Back;
        if (r != Result::Open) g_Menu.Open((uint64_t)rand());
        g_Menu.TakeSound();
        if (i % 7 == 0) Frame();
        for (unsigned s = 0; s < kSettingCount; ++s) CHECK(g_Menu.edit.v[s] >= kSettings[s].min && g_Menu.edit.v[s] <= Top(kSettings[s]));
        CHECK(g_Menu.presets.count <= kMaxPresets && Len(g_Menu.seed.s) >= 1);
        if (g_Menu.presets.count > most) most = g_Menu.presets.count;
        if (g_Fails > 20) return;
    }
    printf("fuzz: 400000 frames, %d starts, %d backs, up to %u presets, at most %u of %u quads\n", starts, backs, most, g_MaxQuads, Canvas::kMaxQuads);
}

int main(int argc, char** argv) {
    g_Render = argc > 2;
    std::vector<uint8_t> z = argc > 1 ? Load(argv[1]) : std::vector<uint8_t>(), scratch(5 << 20);
    BuildAtlas(g_Fonts, g_Atlas, z.data(), (uint32_t)z.size(), scratch.data(), (uint32_t)scratch.size());
    printf("font: %s, icons %d\n", g_Fonts.fromGame ? "from the game" : "built-in", g_Fonts.icons);
    CHECK(z.empty() || (g_Fonts.fromGame && g_Fonts.icons && g_Fonts.title.ok && g_Fonts.ancient.ok));
    Flows();
    if (g_Render) {    // the message over the game
        Background();
        g_Canvas.Begin(&g_Fonts);
        DrawToast(g_Canvas, "Permadeath", "This run is over. Both choices lead to the title screen.", 1, true);
        DrawAll();
        Write("toast");
    }
    Fuzz();
    // Damaged font files: never crash, always leave a usable font.
    static uint8_t other[sizeof g_Atlas];
    Fonts g;
    srand(3);
    for (int i = 0; i < 40 && !z.empty(); ++i) {
        std::vector<uint8_t> y = z;
        for (int k = 0; k <= i % 8; ++k) y[(size_t)rand() * 32768 % y.size()] = (uint8_t)rand();
        if (i % 5 == 0) y.resize(y.size() / 2);
        BuildAtlas(g, other, y.data(), (uint32_t)y.size(), scratch.data(), (uint32_t)scratch.size());
        CHECK(g.body.ok);
    }
    BuildAtlas(g_Fonts, g_Atlas, nullptr, 0, scratch.data(), 0);
    CHECK(g_Fonts.body.ok && !g_Fonts.fromGame);
    Fresh();
    Press(R);
    Shot("fallback_font");
    printf("menu_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
