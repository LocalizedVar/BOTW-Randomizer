// The spoiler log (rando/spoiler.hpp) on a PC.
//   spoiler_test <Bootup_USen.pack or "-">                      tests
//   spoiler_test <pack> <out.txt> <botw_rando.sav>              log of a save
//   spoiler_test <pack> <out.txt> <seed> <chests> <progression> <old man> <hint currency> <abilities> <win beasts> <win champions>
// The last form is also how datagen/shuffle.py --check-log compares the log.
#define _CRT_SECURE_NO_WARNINGS
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>
#include "rando/spoiler.hpp"

using namespace Rando;
using QuestTable::kQuestCount, QuestTable::kSideQuestCount;

static int g_Fails = 0;
#define CHECK(c)                                        \
    do {                                                \
        if (!(c)) {                                     \
            printf("FAIL line %d: %s\n", __LINE__, #c); \
            ++g_Fails;                                  \
        }                                               \
    } while (0)

static Run g_Run;
static Spoiler::Names g_Names;
static std::vector<uint8_t> g_Scratch(Spoiler::kMessageMax);
static std::vector<char> g_Text(Spoiler::kPackMax);

static std::vector<uint8_t> Load(const char* p) {
    std::vector<uint8_t> v;
    if (FILE* f = fopen(p, "rb")) {
        fseek(f, 0, SEEK_END);
        v.resize(ftell(f));
        fseek(f, 0, SEEK_SET);
        v.resize(fread(v.data(), 1, v.size(), f));
        fclose(f);
    }
    return v;
}
static bool Names(const std::vector<uint8_t>& pack) {
    return Spoiler::LoadNames(g_Names, {pack.data(), (uint32_t)pack.size()}, Spoiler::kPacks[0][1], g_Scratch.data(), (uint32_t)g_Scratch.size());
}
// The text as any tool would read it: part -> rows of trimmed cells, the first row being the names of the columns.
using Parts = std::map<std::string, std::vector<std::vector<std::string>>>;
static Parts Read(uint32_t n) {
    Parts parts;
    std::vector<std::vector<std::string>>* now = nullptr;
    const std::string text(g_Text.data(), n);
    for (size_t p = 0; p < text.size();) {
        const size_t e = text.find("\r\n", p);
        CHECK(e != std::string::npos);
        const std::string l = text.substr(p, e - p);
        p = e + 2;
        if (l.empty()) {
            now = nullptr;
            continue;
        }
        CHECK(l[0] != '#');
        if (l[0] == '[') {
            CHECK(!now && l.back() == ']');
            now = &parts[l.substr(1, l.size() - 2)];
            CHECK(now->empty());
            continue;
        }
        CHECK(now);
        if (!now) continue;
        now->emplace_back();
        for (size_t a = 0; a <= l.size();) {
            size_t b = l.find('|', a);
            if (b == std::string::npos) b = l.size();
            size_t x = a, y = b;
            while (x < y && l[x] == ' ') ++x;
            while (y > x && l[y - 1] == ' ') --y;
            now->back().push_back(l.substr(x, y - x));
            a = b + 1;
        }
        CHECK(now->back().size() == now->front().size());
    }
    return parts;
}
static size_t Rows(Parts& p, const char* name) {
    auto i = p.find(name);
    return i == p.end() ? 0 : i->second.size() - 1;
}
static unsigned Lines(uint32_t n) {
    unsigned k = 0;
    for (uint32_t i = 0; i < n; ++i) k += g_Text[i] == '\n';
    return k;
}

int main(int argc, char** argv) {
    const std::vector<uint8_t> pack = argc > 1 ? Load(argv[1]) : std::vector<uint8_t>();
    if (argc > 3) {
        if (argc > 7) {    // spoiler_test <pack> <out> <seed> <settings, as for data_test>
            Values v = DefaultValues();
            const Id ids[] = {Id::Chests,          Id::Progression,    Id::OldMan, Id::HintCurrency, Id::LinkAbilities, Id::WinConditions,
                              Id::ShrineEntrances, Id::BeastEntrances, Id::Dlc,    Id::MasterSword,  Id::InventorySlots, Id::AbilityStart};
            for (int i = 0; i < 12 && 4 + i < argc; ++i) v[ids[i]] = atoi(argv[4 + i]);
            BuildRun(g_Run, v, argv[3]);
        } else {
            const std::vector<uint8_t> sav = Load(argv[3]);
            const int r = (int)DeserializeRun(sav.data(), (uint32_t)sav.size(), g_Run);
            if (r > (int)LoadResult::OkNewer) {
                printf("not a usable save (%d)\n", r);
                return 1;
            }
        }
        Names(pack);
        const uint32_t n = Spoiler::Write(g_Run, g_Names, g_Text.data(), (uint32_t)g_Text.size());
        FILE* f = fopen(argv[2], "wb");
        if (!f || !n) return 1;
        fwrite(g_Text.data(), 1, n, f);
        fclose(f);
        printf("%s\n", Spoiler::FileName(g_Run).s);
        return 0;
    }

    // Every chest is listed exactly once.
    static int seen[kChestCount];
    for (const auto& r : ChestPlaces::kRows) {
        ++seen[r.chest];
        CHECK(r.place < ChestPlaces::kPlaceCount && r.region < ChestPlaces::kRegionCount);
    }
    for (int s : seen) CHECK(s == 1);

    BuildRun(g_Run, DefaultValues(), "../a:b*'c");
    CHECK(!strncmp(Spoiler::FileName(g_Run).s, "___a_b__c - ", 12));
    g_Names = {};
    g_Run.values[Id::RandomStats] = 1;
    const uint32_t plain = Spoiler::Write(g_Run, g_Names, g_Text.data(), (uint32_t)g_Text.size());
    CHECK(plain > 100000 && Lines(plain) > kChestCount);
    for (uint32_t cap : {0u, 1u, 100u, plain - 1}) CHECK(Spoiler::Write(g_Run, g_Names, g_Text.data(), cap) == 0);
    CHECK(Spoiler::Write(g_Run, g_Names, g_Text.data(), plain) == plain);

    if (!pack.empty()) {
        CHECK(pack.size() < Spoiler::kPackMax);
        CHECK(Names(pack));
        // 1.0.0 has no names for what the DLC brought: 16 shrines and its gear.
        const bool old = !g_Names.item[FindItem(Fnv32("Armor_176_Head"))].n;
        g_FirstVersion = old;
        unsigned unnamed = 0;
        // The Trial of the Sword's name isn't one of the game's place names: the label is already English.
        for (unsigned i = 0; i < ChestPlaces::kPlaceCount; ++i) unnamed += !g_Names.place[i].n && strcmp(ChestPlaces::kPlaceLabels[i], "Trial of the Sword");
        CHECK(unnamed == (old ? 17u : 0u));
        printf("%s: %u places without a game name\n", old ? "the game before the DLC" : "the game with the DLC", unnamed);
        for (const auto& v : g_Names.tower) CHECK(v.n);
        unsigned missing = 0;
        for (unsigned i = 0; i < kItemCount; ++i) missing += !IsOwn(i) && !g_Names.item[i].n;
        CHECK(missing <= (old ? 31u : 3u));
        auto enemies = [](bool dlc) {
            unsigned n = 0;
            for (const auto& s : EnemyTable::kSpawns) n += (dlc || !Enemies::IsDlc(s)) && !(s.kind & EnemyTable::kStays);
            return n;
        };
        // Every kind of world: the parts are there when they should be, complete, and only with the game's names.
        uint32_t most = 0;
        for (int k = 0; k < 60; ++k) {
            Values v = DefaultValues();
            v[Id::Chests] = (int16_t)(k % 3);
            v[Id::OldMan] = (int16_t)(k % 4);
            v[Id::Progression] = k % 2 * Val::FromAll;
            v[Id::World] = (int16_t)(k / 2 % 3);
            v[Id::EnemySpawns] = (int16_t)(k % 5);
            v[Id::EnemyDrops] = (int16_t)(k / 3 % 2);
            v[Id::ShrineEntrances] = (int16_t)(k / 4 % 2);
            v[Id::BeastEntrances] = (int16_t)(k / 8 % 2);
            v[Id::RandomStats] = (int16_t)(k / 5 % 2);
            v[Id::StatsDeviation] = (int16_t)(k / 10 % 2);
            v[Id::LinkAbilities] = k / 2 % 2 ? k % 3 ? Val::AbilitiesAll : 0x20003 : 0;
            v[Id::WinConditions] = k / 3 % 16;
            v[Id::Shops] = k % 4 != 3;
            v[Id::MasterSword] = k % 5 == 1;
            const bool dlc = k % 7 > 2 && !old;
            v[Id::Dlc] = dlc;
            unsigned there = 0, master = 0;
            for (const Entry& e : kChests) (e.flags & kMaster ? master : there) += dlc || !IsExtra(e);
            char seed[20];
            sprintf(seed, "%d", k);
            BuildRun(g_Run, v, seed);
            const uint32_t n = Spoiler::Write(g_Run, g_Names, g_Text.data(), (uint32_t)g_Text.size());
            CHECK(n && n < Spoiler::kPackMax * 9 / 10);
            if (n > most) most = n;
            const std::string text(g_Text.data(), n);
            for (const char* raw :
                 {"Item_", "Weapon_", "Obj_", "Enemy_", "Animal_", "Armor_", "Mannequin_", "Npc_", "PlayerStole", "Location_", "Dungeon0", "Dungeon1"})
                if (const auto at = text.find(raw); at != std::string::npos) {
                    printf("%s\n", text.substr(at, 40).c_str());
                    CHECK(!"a name of the files' own in the log");
                }
            Parts p = Read(n);
            CHECK(p["RUN"][2][1] == seed && Rows(p, "CHESTS") == there && Rows(p, "MASTER MODE CHESTS") == (dlc ? master : 0) &&
                  Rows(p, "SETTINGS") == kSettingCount - 6 && Rows(p, "KEYWORDS") == kSectionCount &&
                  Rows(p, "KEY ITEMS") == Hints::kItemHints - 1 + (k % 5 == 1) - kAbilityCount + CountFlags(v[Id::LinkAbilities]) - (v[Id::LinkAbilities] == Val::AbilitiesAll));      // he starts with one
            CHECK(Rows(p, "ROUTE") >= 6 && p["ROUTE"].back()[1] == "Calamity Ganon" && p["ROUTE"].back()[5] == "Central" && p["ROUTE"][1][5] == "Great Plateau");
            CHECK(Rows(p, "SHOPS") == (k % 4 != 3 ? Shops::kGoodCount : 0));
            CHECK(Rows(p, "KOROKS") == (k % 2 ? KorokTable::kKorokCount : 0));
            CHECK(Rows(p, "REWARDS") ==
                  (k % 2 ? kFirstKorok + QuestTable::kSideQuestCount + (dlc ? kDlcMonkCount + kQuestCount - kSideQuestCount : 0) : 0) + (k % 4 ? 1 : 0));
            CHECK(Rows(p, "ENEMIES") == (k % 5 || k / 3 % 2 ? enemies(dlc) : 0));
            CHECK(Rows(p, "LOOSE ITEMS") == (k / 2 % 3 ? Loose::kSpotCount : 0) && Rows(p, "GROWING THINGS") == (k / 2 % 3 ? Loose::kPatchCount : 0));
            CHECK(Rows(p, "ENTRANCES") == (k / 4 % 2 ? (k / 8 % 2 ? Entrances::kGateCount : kMonkCount) : 0));
            CHECK((Rows(p, "STATS") > 400) == (k / 5 % 2 != 0) && (k / 5 % 2 || !p.count("STATS")));
        }
        printf("log: at most %u of %u bytes, %u items without a game name\n", most, Spoiler::kPackMax, missing);
        unsigned nameless = 0;
        for (const auto& v : g_Names.lying) nameless += !v.n;
        for (const auto& e : g_Names.enemy)
            for (const auto& v : e) nameless += !v.n;
        for (const auto& v : g_Names.drop) nameless += !v.n;
        for (const Enemies::Species& e : Enemies::kSpecies)
            for (unsigned rank = 0; rank < 4; ++rank) {    // a name for players, not the game's own
                static char room[256];
                Spoiler::Text t(room, sizeof room);
                Spoiler::EnemyName(t, g_Names, e, rank);
                const std::string name(room, t.Size());
                CHECK(!name.empty() && name.find('_') == std::string::npos);
            }
        for (unsigned i = 0; i < EnemyTable::kPlaceCount; ++i) CHECK(old || g_Names.near[i].n || !strcmp(EnemyTable::kPlaceLabels[i], "Trial of the Sword"));
        printf("%u enemy, drop or place names missing\n", nameless);
        // Damaged game files: never crash. Half of them inside the unpacked text.
        srand(4);
        const Ui::impl::View packed = Ui::impl::SarcFile({pack.data(), (uint32_t)pack.size()}, Spoiler::kPacks[0][1]);
        for (int i = 0; i < 40; ++i) {
            std::vector<uint8_t> bad = pack;
            const size_t from = i & 1 ? 0 : packed.p - pack.data(), span = i & 1 ? 0x400 : bad.size() - from;
            for (int k = 0; k < 1 + i; ++k) bad[from + ((size_t)rand() * 32768 + rand()) % span] = (uint8_t)rand();
            if (i % 7 == 0) bad.resize(bad.size() / 2);
            Names(bad);
            Spoiler::Write(g_Run, g_Names, g_Text.data(), (uint32_t)g_Text.size());
        }
        static std::vector<uint8_t> msg(Spoiler::kMessageMax);
        const uint32_t n = Ui::impl::Yaz0(packed.p, packed.n, msg.data(), (uint32_t)msg.size());
        const Ui::impl::View f = Ui::impl::SarcFile({msg.data(), n}, "StaticMsg/LocationMarker.msbt");
        std::vector<uint8_t> file(f.p, f.p + f.n);
        for (int i = 0; i < 3000; ++i) {
            std::vector<uint8_t> bad = file;
            for (int k = 0; k < 40; ++k) bad[((size_t)rand() * 32768 + rand()) % (k & 1 ? 0x1000 : bad.size())] = (uint8_t)rand();
            Spoiler::Text t(g_Text.data(), 4096);
            for (int k = 0; k < 8; ++k)
                t.Game(Spoiler::Message({bad.data(), (uint32_t)bad.size()}, ChestPlaces::kPlaceLabels[rand() % ChestPlaces::kPlaceCount]));
        }
    }
    printf("spoiler_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
