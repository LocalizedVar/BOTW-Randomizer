// The on-screen tracker (rando/tracker.hpp), its pictures, the run's clock and the welcome on a PC.
//   tracker_test <Font_US.sbfarc or "-"> <romfs dir or "-"> [render]
#define _CRT_SECURE_NO_WARNINGS
#include <string>
#include "test_ui.hpp"
#include "rando/game_places.hpp"
#include "rando/tracker.hpp"
#include "rando/notice.hpp"
#include "rando/welcome.hpp"

using namespace Tracker;

static Icons::Loader g_Loader;
static Run g_Run, g_Back;

struct PcFiles {
    std::string dir;
    int* reads;
    bool Whole(const char* path, uint8_t* to, uint32_t most, uint32_t& size) {
        ++*reads;
        const std::vector<uint8_t> v = Load((dir + "/" + path).c_str());
        if (v.empty() || v.size() >= most) return false;
        memcpy(to, v.data(), v.size());
        size = (uint32_t)v.size();
        return true;
    }
    bool Part(const char* path, uint32_t at, uint8_t* to, uint32_t size) {
        ++*reads;
        FILE* f = fopen((dir + "/" + path).c_str(), "rb");
        if (!f) return false;
        const bool ok = fseek(f, (long)at, SEEK_SET) == 0 && fread(to, 1, size, f) == size;
        fclose(f);
        return ok;
    }
};
static bool g_WiiU = false;
static bool Choose(const std::string& version) {    // the one of the dump the test reads
    if (version == "1.9.0") game::g_Column = game::k190;
    else if (version == "1.8.2" || version == "1.8.1") game::g_Column = game::k182;
    else if (version == "1.6.0") game::g_Column = game::k160;
    else if (version == "1.0.0") game::g_Column = game::k100;
    else if (version == "1.5.0") g_WiiU = true;
    else return false;
    return true;
}
static bool PutCell(unsigned x, unsigned y, unsigned w, unsigned h, const uint8_t* p) {
    CHECK(y >= 512 && x + w <= (unsigned)kAtlasW && y + h <= (unsigned)kAtlasH);
    for (unsigned r = 0; r < h; ++r) memcpy(g_Atlas + ((y + r) * kAtlasW + x) * 4, p + r * w * 4, w * 4);
    return true;
}

static State Fresh() {
    State s{};
    for (unsigned a = 0; a < kAbilityCount; ++a)
        if (IsAbilityIn(g_Run.values[Id::LinkAbilities], (Ability)a, g_Run.logic)) s.missing |= 1u << a;
    return s;
}
static bool In(const Needs& n, Ability a, bool have) {
    for (unsigned i = 0; i < n.count; ++i)
        if (n.list[i].pic == Icons::Of(a)) return n.list[i].have == have;
    return false;
}
static bool Shows(const Needs& n, Ability a) { return In(n, a, true) || In(n, a, false); }
static float Shot(const char* name, const State& s, uint32_t ms, bool done = false, bool rows = true) {
    const Entrances::Map doors = Entrances::Build(g_Run.values, g_Run.seed);
    g_Canvas.Begin(&g_Fonts);
    const float h = Panel().Draw(g_Canvas, g_Run, s, doors, ms, done, rows, [](unsigned p) { return g_Loader.Has(p); });
    CHECK(!g_Canvas.dropped);
    const Vertex* v = g_Canvas.Data();
    for (unsigned i = 0; i < g_Canvas.Count(); ++i) {    // stays inside its frame, and above the minimap
        const float x = (v[i].x + 1) * 640, y = (1 - v[i].y) * 360;
        CHECK(x >= kRight - kWidth - 6 && x <= kRight + 6 && y >= kTop - 6 && y <= kTop + h + 6 && y < 500);
    }
    if (g_Canvas.Count() / 6 > g_MaxQuads) g_MaxQuads = g_Canvas.Count() / 6;
    if (g_Render && name) {
        Background();
        DrawAll();
        Write(name);
    }
    return h;
}

int main(int argc, char** argv) {
    g_Render = argc > 3;
    std::vector<uint8_t> z = argc > 1 ? Load(argv[1]) : std::vector<uint8_t>(), scratch(5 << 20);
    BuildAtlas(g_Fonts, g_Atlas, z.data(), (uint32_t)z.size(), scratch.data(), (uint32_t)scratch.size());

    // ---- pictures ----
    int reads = 0, steps = 0;
    if (argc > 2 && argv[2][0] != '-') {
        const std::vector<uint8_t> version = Load((std::string(argv[2]) + "/System/Version.txt").c_str());
        const bool known = Choose(std::string(version.begin(), version.end()));
        CHECK(known);
        if (!known) return 1;
        const Icons::Places places = g_WiiU ? Icons::kPlacesWiiU : Icons::Places{{game::in::symbols::orb, game::in::symbols::beasts}};
        static Icons::Loader none;    // no files at all: gives up, breaks nothing
        for (steps = 0; !none.Finished() && steps < 100; ++steps) none.Step(PcFiles{"no such folder", &reads}, PutCell, {});
        CHECK(none.Finished() && none.Count() == 0);
        for (steps = 0; !g_Loader.Finished() && steps < 1000; ++steps) {
            const int was = reads;
            g_Loader.Step(PcFiles{argv[2], &reads}, PutCell, places);
            CHECK(reads - was <= 2);
        }
        CHECK(g_Loader.Finished() && g_Loader.Count() == Icons::kPicCount - 1u && !g_Loader.Has((unsigned)Ability::Jump));
        for (unsigned p = 0; p < Icons::kPicCount; ++p) {
            if (!g_Loader.Has(p)) continue;
            const Region r = Icons::Place(p);
            unsigned solid = 0, edge = 0;
            for (int y = -1; y <= r.h; ++y)
                for (int x = -1; x <= r.w; ++x) {
                    const uint8_t a = g_Atlas[((r.y + y) * kAtlasW + r.x + x) * 4 + 3];
                    if (x < 0 || y < 0 || x == r.w || y == r.h) edge += a;
                    else solid += a > 128;
                }
            CHECK(edge == 0);
            if (solid < 150 || solid > 1700) {
                printf("picture %u: %u pixels\n", p, solid);
                CHECK(false);
            }
        }
        // The stream, fed in pieces of any size, against the plain decoder; damaged data ends it.
        const std::vector<uint8_t> icon = Load((std::string(argv[2]) + "/UI/StockItem/Obj_Camera.sbitemico").c_str());
        CHECK(icon.size() > 100);
        static Icons::Stream st;
        static uint8_t keep[Icons::kSymbolBytes];
        for (unsigned piece : {1u, 7u, 1000u, 100000u}) {
            st.Start(keep, places);
            for (size_t i = 0; i < icon.size(); i += piece) st.Feed(icon.data() + i, (uint32_t)(icon.size() - i < piece ? icon.size() - i : piece));
            const uint32_t size = g_WiiU ? 38912 : 159920;
            CHECK(!st.Bad() && st.Out() >= size && st.Out() < size + 300);
        }
        srand(3);
        for (int i = 0; i < 300; ++i) {
            std::vector<uint8_t> bad = icon;
            for (int k = 0; k < 6; ++k) bad[rand() % bad.size()] = (uint8_t)rand();
            st.Start(keep, places);
            st.Feed(bad.data(), (uint32_t)bad.size());
        }
    }

    // ---- what is needed ----
    Values v = DefaultValues();
    v[Id::Timer] = v[Id::BeastTracker] = v[Id::PlateauTracker] = v[Id::GanonTracker] = 1;
    v[Id::LinkAbilities] = Val::AbilitiesAll;
    v[Id::WinConditions] = Val::WinAll;
    BuildRun(g_Run, v, "Zelda");
    Entrances::Map doors = Entrances::Build(g_Run.values, g_Run.seed);
    State s = Fresh();
    CHECK(In(BeastNeeds(g_Run, s, doors, 1), Ability::Swim, false) && !Shows(BeastNeeds(g_Run, s, doors, 0), Ability::Swim));
    s.missing &= ~Bit(Ability::Swim);
    CHECK(In(BeastNeeds(g_Run, s, doors, 1), Ability::Swim, true));
    // Either will do: the one he has is shown; armor and the weapon come first.
    CHECK(In(BeastNeeds(g_Run, s, doors, 2), Ability::Armor, false));
    s.missing &= ~Bit(Ability::Eat);
    CHECK(In(BeastNeeds(g_Run, s, doors, 2), Ability::Eat, true) && !Shows(BeastNeeds(g_Run, s, doors, 2), Ability::Armor));
    CHECK(In(BeastNeeds(g_Run, s, doors, 2), Ability::Weapon, false));
    s.missing &= ~Bit(Ability::Bow);
    CHECK(In(BeastNeeds(g_Run, s, doors, 2), Ability::Bow, true));
    s.missing = 0;
    for (unsigned b = 0; b < 4; ++b) CHECK(BeastNeeds(g_Run, s, doors, b).Met());
    CHECK(!PlateauNeeds(g_Run, s).Met());
    s.runes = 15;
    s.glider = true;
    CHECK(PlateauNeeds(g_Run, s).Met() && GanonNeeds(g_Run, s).Met());
    // Only what is an item in this run: with Swimming alone, nothing else shows up.
    v[Id::LinkAbilities] = 1 << (int)Ability::Swim;
    BuildRun(g_Run, v, "Zelda");
    s = Fresh();
    for (unsigned b = 0; b < 4; ++b) {
        const Needs n = BeastNeeds(g_Run, s, doors, b);
        CHECK(n.count == (b == 1) && !n.unsure);
    }
    CHECK(PlateauNeeds(g_Run, s).count == 5 && GanonNeeds(g_Run, s).count == 0);
    // An older run has no items for the later abilities.
    v[Id::LinkAbilities] = Val::AbilitiesAll;
    BuildRun(g_Run, v, "Zelda");
    g_Run.logic = 8;
    s = Fresh();
    CHECK(!Shows(BeastNeeds(g_Run, s, doors, 1), Ability::Swim) && Shows(BeastNeeds(g_Run, s, doors, 1), Ability::Bow));

    // Shuffled entrances: the way that really leads there counts.
    v[Id::ShrineEntrances] = v[Id::BeastEntrances] = 1;
    unsigned unsure = 0, own = 0, swim = 0, met = 0, most = 0;
    for (int seed = 0; seed < 4000; ++seed) {
        g_Run.values = v;
        g_Run.logic = kLogicVersion;
        g_Run.seed = Mix64(seed);
        doors = Entrances::Build(v, g_Run.seed);
        State a = Fresh();
        a.beasts = (uint8_t)(seed & 15);
        for (unsigned b = 0; b < 4; ++b) {
            if (a.beasts >> b & 1) continue;
            const Needs n = BeastNeeds(g_Run, a, doors, b);
            const unsigned gate = doors.Out(kMonkCount + b, a.beasts);
            CHECK(doors.In(gate, a.beasts) == kMonkCount + b && n.count >= 1 && n.count <= 7);
            if (Entrances::IsBeast(gate)) {
                ++own;
                CHECK(!n.unsure && Shows(n, Ability::Talk));
            } else {
                CHECK(n.unsure == ((NeedsTable::kGate[gate] & kAnything) == kAnything) && !Shows(n, Ability::Talk));
                if (Shows(n, Ability::Swim)) {
                    ++swim;
                    CHECK(gate == 82 || gate == 33);
                }
            }
            unsure += n.unsure;
            met += n.count == 1;
            most = n.count > most ? n.count : most;
        }
    }
    CHECK(unsure > 1000 && own > 50 && swim > 50);
    printf("tracker: %d pictures in %d steps; shuffled: %u unsure, %u behind a beast's gate, %u over water, %u take a weapon only, up to %u icons\n",
           g_Loader.Count(), steps, unsure, own, swim, met, most);

    // ---- the panel ----
    v[Id::ShrineEntrances] = v[Id::BeastEntrances] = 0;
    BuildRun(g_Run, v, "Zelda");
    s = Fresh();
    Shot("tracker_new", s, 61230);
    s.missing &= ~(Bit(Ability::Climb) | Bit(Ability::Talk) | Bit(Ability::Eat) | Bit(Ability::Bow) | Bit(Ability::Ride));
    s.runes = 5;
    s.shrines = 5;
    s.beasts = 2;
    s.champions = 9;
    s.win = {{1, 2, 5, 0}};
    Shot("tracker_middle", s, 15548734);
    s.missing = 0;
    s.runes = s.shrines = s.beasts = s.champions = 15;
    s.glider = true;
    s.win = {{4, 4, 13, 1}};
    Shot("tracker_done", s, 27248080, true);
    const float timer = Shot("tracker_timer", s, 15548734, false, false);
    CHECK(timer < 60);
    g_Canvas.Begin(&g_Fonts);
    Panel::DrawSmall(g_Canvas, g_Run, 359999999, false);
    {
        const Vertex* p = g_Canvas.Data();
        float left = 9999, right = 0;
        for (unsigned i = 0; i < g_Canvas.Count(); ++i) {
            const float x = (p[i].x + 1) * 640;
            left = x < left ? x : left;
            right = x > right ? x : right;
        }
        CHECK(g_Canvas.Count() && left > 990 && right < 1270 - g_Canvas.Width(g_Fonts.body, Watermark::Label().s, 16) - 8);
    }
    if (g_Render) {
        Background();
        DrawAll();
        Write("tracker_small");
    }
    v[Id::ShrineEntrances] = v[Id::BeastEntrances] = 1;
    BuildRun(g_Run, v, "Zelda");
    s = Fresh();
    Shot("tracker_shuffled", s, 100);
    v[Id::LinkAbilities] = 0;
    v[Id::WinConditions] = 0;
    v[Id::ShrineEntrances] = 0;
    BuildRun(g_Run, v, "Zelda");
    s = Fresh();
    Shot("tracker_plain", s, 360000000);
    for (int i = 0; i < 16; ++i)
        for (int k = 0; k < 200; ++k) {    // any settings, any state
            v = DefaultValues();
            v[Id::Timer] = i & 1;
            v[Id::BeastTracker] = i >> 1 & 1;
            v[Id::PlateauTracker] = i >> 2 & 1;
            v[Id::GanonTracker] = i >> 3 & 1;
            g_Run.values = v;
            g_Run.values[Id::LinkAbilities] = rand() * 32 & Val::AbilitiesAll;
            g_Run.values[Id::WinConditions] = rand() & 15;
            g_Run.values[Id::ShrineEntrances] = rand() & 1;
            g_Run.values[Id::BeastEntrances] = rand() & 1;
            g_Run.seed = rand();
            State a = Fresh();
            a.missing &= rand() * 32;
            a.beasts = rand() & 15;
            a.champions = rand() & 15;
            a.runes = rand() & 15;
            a.shrines = rand() & 15;
            a.glider = rand() & 1;
            a.win = {{rand() % 5, rand() % 5, rand() % 14, rand() % 2}};
            CHECK((Shot(nullptr, a, (uint32_t)rand() * 1000u, rand() & 1, rand() & 1) > 0) == (g_Canvas.Count() > 0));
            if (!i) CHECK(!g_Canvas.Count() && !Any(g_Run.values));
        }

    // ---- the clock ----
    CHECK(!strcmp(ClockText(0).s, "0:00:00.00") && !strcmp(ClockText(15548734).s, "4:19:08.73") && !strcmp(ClockText(360000000).s, "100:00:00.00"));
    constexpr uint64_t kSecond = RunClock::kPerSecond;
    RunClock c;
    c.Begin(7, 1, 0, false);
    CHECK(!c.Ended(true) && !c.Done());    // the last game's flag, still there
    CHECK(!c.Ended(false));
    c.Add(3 * kSecond);
    c.Add(3600 * kSecond);    // asleep for an hour
    CHECK(c.Ms() == 13000);
    c.Begin(7, 1, 5000, false);
    CHECK(c.Ms() == 13000);    // an older save of the same run
    c.Begin(7, 1, 90000, false);
    CHECK(c.Ms() == 90000);    // a newer one
    c.Begin(8, 1, 2000, false);
    CHECK(c.Ms() == 2000);    // another run of the same seed
    c.Begin(0, 1, 0, false);
    c.Add(kSecond);
    c.Begin(0, 1, 0, false);
    CHECK(c.Ms() == 0);    // no id: can't tell
    c.Begin(8, 1, 2000, false);
    c.Ended(false);
    c.Add(kSecond);
    CHECK(c.Ended(true) && c.Done() && !c.Ended(true));
    c.Add(kSecond);
    CHECK(c.Ms() == 3000);
    c.Begin(8, 1, 2000, false);
    CHECK(c.Done() && c.Ms() == 3000);    // from before the fight: it was won
    c.Begin(9, 1, 100, false);
    CHECK(!c.Done() && c.Ms() == 100);
    c.Begin(9, 1, 777, true);
    c.Add(kSecond);
    CHECK(c.Done() && c.Ms() == 777);

    // ---- in the save ----
    static uint8_t buf[kRunFileMax], old[kRunFileMax];
    BuildRun(g_Run, DefaultValues(), "Zelda", 5);
    g_Run.playedMs = 15548734;
    g_Run.done = true;
    uint32_t n = SerializeRun(g_Run, buf, sizeof buf);
    CHECK(DeserializeRun(buf, n, g_Back) == LoadResult::Ok && g_Back.playedMs == 15548734 && g_Back.done && g_Back.id == 5);
    {    // one from 1.0.0: eight bytes less, hints and all the rest as they were
        g_Run.hints.spent = 12;
        g_Run.hints.paid = 3;
        n = SerializeRun(g_Run, buf, sizeof buf);
        g_Run.hints.checked = 6;
        n = SerializeRun(g_Run, buf, sizeof buf);
        // Headers of 0.11.0 to 1.0.0, and of 1.1.0 to 1.3.0: what came later is missing, and all the rest is there.
        for (const uint32_t was : {Rando::impl::kHeaderSize4, Rando::impl::kHeaderSize5}) {
            const uint32_t h = Rando::impl::kHeaderSize, size = n - (h - was);
            memcpy(old, buf, was);
            memcpy(old + was, buf + h, n - h);
            old[6] = (uint8_t)was;
            old[7] = (uint8_t)(was >> 8);
            old[9] = 0;
            old[8] = 0;
            const uint32_t crc = Crc32(old, size - 4);
            memcpy(old + size - 4, &crc, 4);
            CHECK(DeserializeRun(old, size, g_Back) == LoadResult::OkOlder && g_Back.hints.spent == 12 && g_Back.id == 5 && !g_Back.hints.checked);
            CHECK(was == Rando::impl::kHeaderSize4 ? !g_Back.playedMs && !g_Back.done : g_Back.playedMs == g_Run.playedMs && g_Back.done == g_Run.done);
            CHECK(!memcmp(&g_Back.placement.item, &g_Run.placement.item, sizeof g_Run.placement.item));
        }
    }

    // ---- the welcome ----
    CHECK(Welcome::Seen(Welcome::FileText(0x12ab34cd).s, 0x12ab34cd) && !Welcome::Seen(Welcome::FileText(0x12ab34cd).s, 0x12ab34ce) && !Welcome::Seen("", 1));
    CHECK(StartsWith(Welcome::FileText(0x12ab34cd).s, "build=12ab34cd\n"));
    CHECK(Welcome::FindText("RandoHi0") && Welcome::FindText("RandoHi1") && Welcome::FindText("RandoHi2") && Welcome::FindText("RandoHi3") && !Welcome::FindText("RandoHi4") && !Welcome::FindText("0001") &&
          !Welcome::FindText(nullptr));
    CHECK(Welcome::FindText("9701") && Welcome::FindText("9702") && !Notice::FindText("RandoHi0") && !FindText("RandoHi0"));
    for (const char* m : Welcome::kMessages) {
        while (*m != ':') ++m;
        CHECK(Welcome::FindText(m + 1) && Welcome::ToBeRead(m + 1));
    }

    printf("tracker: %u quads at most, %d failure(s)\n", g_MaxQuads, g_Fails);
    return g_Fails != 0;
}
