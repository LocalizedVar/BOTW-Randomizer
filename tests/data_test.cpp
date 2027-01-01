// Seed -> placement, the save record, presets and keywords (rando/*.hpp) on a PC.
// With arguments, prints one placement for datagen/shuffle.py --check:
//   data_test <seed text> <chests> <progression> <old man> <hint currency> <locked abilities> <win conditions>
//             <shrine entrances> <beast entrances> <dlc> <master sword> <inventory slots> <starting abilities> <run length> <regions>
#define _CRT_SECURE_NO_WARNINGS
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "check.hpp"
#include "play.hpp"
#include "rando/bought.hpp"
#include "rando/champions.hpp"
#include "rando/effects.hpp"
#include "rando/run_state.hpp"
#include "rando/presets.hpp"
#include "rando/fallen.hpp"
#include "rando/slot_file.hpp"
#include "rando/slot_seed.hpp"
using namespace Rando;
static Run a, b;
static uint8_t buf[kRunFileMax + 64], buf2[kRunFileMax + 64];
static char txt[kOldPresetFileMax];
static PresetList pl, pl2;
// An SD card. It doesn't tell capitals from small letters, refuses what the SDK's files.cpp refuses, and lists its files in no useful order.
struct Disk {
    std::map<std::string, std::string> f;
    bool full = false, fails = false;      // fails: nothing can be read, though it is there
    static std::string Key(const char* p) {
        std::string s = p;
        for (char& c : s) c = Lower(c);
        return s;
    }
    std::map<std::string, std::string> shown;
    bool Read(const char* p, char* to, size_t most, size_t& n) {
        n = 0;
        auto i = f.find(Key(p));
        if (fails || i == f.end()) return false;
        n = i->second.size() < most ? i->second.size() : most;
        memcpy(to, i->second.data(), n);
        return true;
    }
    bool Missing(const char* p) { return !fails && !f.count(Key(p)); }
    bool Write(const char* p, const char* d, size_t n) {
        if (full) return false;
        f[Key(p)] = std::string(d, n);
        if (!shown.count(Key(p))) shown[Key(p)] = p;
        return true;
    }
    bool Move(const char* a, const char* b) {
        if (full || !f.count(Key(a)) || f.count(Key(b))) return false;
        const std::string d = f[Key(a)];
        f.erase(Key(a));
        shown.erase(Key(a));
        f[Key(b)] = d;
        shown[Key(b)] = b;
        return true;
    }
    bool Remove(const char* p) {
        shown.erase(Key(p));
        return f.erase(Key(p)) == 1;
    }
    void Folder(const char*) {}
    template <typename F>
    void List(const char* dir, F&& fn) {
        std::vector<std::string> n;
        const std::string d = Key(dir) + "/";
        for (auto& s : shown)
            if (s.first.rfind(d, 0) == 0) n.push_back(s.second.substr(d.size()));
        for (size_t i = n.size(); i--;) fn(n[i].c_str());
    }
};
// What the DLC may and may not do to a world.
static void CheckDlc(const Run& r) {
    const bool dlc = r.values[Id::Dlc] != 0;
    const int c = r.values[Id::Chests];
    static int was[2][kItemCount], now[2][kItemCount];
    memset(was, 0, sizeof was);
    memset(now, 0, sizeof now);
    auto needed = [](unsigned it) {
        bool champ = false;
        for (unsigned k = 3; k < 7; k++) champ |= it == kSpecials[k];
        return champ || IsAbility(it) || IsSoul(it) || it == kParagliderItem;
    };
    for (unsigned i = 0; i < kChestCount; i++) {
        const Entry& e = kChests[i];
        const uint16_t it = r.placement.item[i];
        if (!(e.flags & kDlc)) {
            if (!dlc) CHECK(!IsDlcItem(it));
            continue;
        }
        CHECK(!needed(it));
        if (!dlc) CHECK(it == e.item);
        if (!(e.flags & (kMaster | kTrial))) continue;
        const int g = (e.flags & kTrial) != 0;
        ++was[g][e.item];
        ++now[g][it];
        CHECK(!IsSpecial(it) && it != kHintItem);
    }
    for (int g = 0; g < 2; g++)
        for (unsigned i = 0; i < kItemCount; i++) CHECK(c == 2 ? !now[g][i] || was[g][i] : now[g][i] == was[g][i]);
    for (unsigned s = 0; s < kSpotCount; s++) {
        const uint16_t it = r.placement.spot[s];
        if (IsDlcSpot(s)) {
            CHECK(it == kNoItem || !needed(it));
            CHECK((it != kNoItem) == SpotPicked(s, r.values));
        } else if (!dlc && it != kNoItem) CHECK(!IsDlcItem(it));
    }
    if (!dlc && r.placement.oldMan != kNoItem) CHECK(!IsDlcItem(r.placement.oldMan));
}
// What 1.1.1 promises: every weapon, the Master Sword, enough hearts, enough room for gear.
static unsigned g_NearLeast = 99;
static void CheckNew(const Run& r) {
    const Values& v = r.values;
    const bool chests = v[Id::Chests] != 0, koroks = (v[Id::Progression] & Val::FromKoroks) != 0;
    static unsigned n[kItemCount];
    memset(n, 0, sizeof n);
    unsigned near = 0, sword = 0;
    for (unsigned i = 0; i < kChestCount; i++) {
        const Entry& c = kChests[i];
        const uint16_t it = r.placement.item[i];
        if (it == kMasterSword) {
            ++sword;
            CHECK(!(c.flags & (kFixed | kBreakable | kBeast | kDlc | kMaster | kTrial | kFirst)));
        }
        if (IsSlot(it)) CHECK(ChestTakesSpecials(c));
        if (!InPool(c, v)) continue;
        ++n[it];
        near += it == kHeartItem && !(c.flags & kDlc);
    }
    if (r.placement.oldMan != kNoItem) ++n[r.placement.oldMan];
    if (chests)
        for (unsigned i = 0; i < kItemCount; i++)
            if (StartsWith(kItemNames[i], "Weapon_") && i != kMasterSword) CHECK(n[i] > 0);
    for (unsigned s = 0; s < kSpotCount; s++) {
        const uint16_t it = r.placement.spot[s];
        if (it == kNoItem) {
            near += IsNearSpot(s) && SpotVanilla(s) == kHeartItem;
            continue;
        }
        CHECK(it != kMasterSword && it != kHintItem && !StartsWith(kItemNames[it], "Weapon_"));
        ++n[it];
        near += it == kHeartItem && (s < 120 || (s >= 150 && s < 158));
    }
    CHECK(sword == (v[Id::MasterSword] ? 1u : 0u) && n[kHintItem] == 0);
    if ((v[Id::Progression] & Val::FromStatues) && (chests || (v[Id::Progression] & Val::FromShrines)) && !v[Id::MasterSword]) {
        CHECK(near >= 15);
        if (near < g_NearLeast) g_NearLeast = near;
    }
    const bool one = v[Id::InventorySlots] != 0;
    const int start[2][3] = {{8, 5, 4}, {1, 1, 1}}, most[3] = {19, 13, 20};
    for (int k = 0; k < 3; k++) {
        const int have = (int)n[kFirstSlot + k], use = most[k] - start[one][k];
        if (chests || koroks) CHECK(have >= use * 13 / 10 && have <= use * 3 / 2);
        else CHECK(!have);
    }
    CHECK(v[Id::SlotItems] == (chests || koroks) && v[Id::AllWeapons] == 1 && v[Id::AllEnemies] == 2 && v[Id::HintCurrency] <= Val::HintsSeeds);
    for (uint16_t b : kBoosts) CHECK(n[b] == ((v[Id::Progression] & Val::FromQuests) && v[Id::Dlc] ? 1u : 0u));
}
// Version 1.0.0 of the game: nothing it doesn't know is ever given, what came later stays as it is, and every other rule holds.
static void CheckFirstVersion(int part, int parts) {
    g_FirstVersion = true;
    unsigned worlds = 0;
    char seed[20];
    for (unsigned n = part; n < 6000; n += parts) {
        Values v = DefaultValues();
        SplitMix64 rng{Mix64(n + 77)};
        for (unsigned i = 0; n && i < kSettingCount; i++)
            v.v[i] = ClampValue(i, (int)(rng.Below(0x7fffffff) & (kSettings[i].max ? 0x7fffffff : 0)) % (kSettings[i].max + 1));
        snprintf(seed, sizeof seed, "old%u", n);
        BuildRun(a, v, seed);
        ++worlds;
        CHECK(!a.values[Id::Dlc]);
        auto fine = [&](unsigned it) { return it == kNoItem || !IsUnknownItem(it); };
        for (unsigned i = 0; i < kChestCount; i++) {
            const uint16_t it = a.placement.item[i];
            if (InWorld(kChests[i], a.values)) {
                CHECK(fine(it));
                CHECK(!(kChests[i].flags & (kLater | kDlc)));
            } else CHECK(it == kChests[i].item && a.placement.paragliderChest != (int)i);
        }
        for (uint16_t s : a.placement.spot) CHECK(fine(s));
        CHECK(fine(a.placement.oldMan));
        CHECK(Play(a) == 0);
        if (n < 200) {
            const uint32_t k = SerializeRun(a, buf, kRunFileMax);
            CHECK(k && DeserializeRun(buf, k, b) == LoadResult::Ok && !memcmp(&a.placement, &b.placement, sizeof a.placement));
            const Phrase here = RaceCode(a.values, a.seed);
            g_FirstVersion = false;
            CHECK(!Eq(here.s, RaceCode(a.values, a.seed).s));
            g_FirstVersion = true;
        }
    }
    unsigned later = 0;
    for (const Entry& c : kChests) later += (c.flags & kLater) != 0;
    CHECK(later == 6);
    g_FirstVersion = false;
    printf("version 1.0.0: %u worlds\n", worlds);
}
int main(int argc, char** argv) {
    if (argc == 16) {
        Values v = DefaultValues();
        v[Id::Chests] = atoi(argv[2]);
        v[Id::Progression] = atoi(argv[3]);
        v[Id::OldMan] = atoi(argv[4]);
        v[Id::HintCurrency] = atoi(argv[5]);
        v[Id::LinkAbilities] = atoi(argv[6]);
        v[Id::WinConditions] = atoi(argv[7]);
        v[Id::ShrineEntrances] = atoi(argv[8]);
        v[Id::BeastEntrances] = atoi(argv[9]);
        v[Id::Dlc] = atoi(argv[10]);
        v[Id::MasterSword] = atoi(argv[11]);
        v[Id::InventorySlots] = atoi(argv[12]);
        v[Id::AbilityStart] = atoi(argv[13]);
        v[Id::RunLength] = atoi(argv[14]);
        v[Id::NeededRegions] = atoi(argv[15]);
        BuildRun(a, v, argv[1]);
        printf("%d %d", a.placement.paragliderChest, a.placement.oldMan == kNoItem ? -1 : a.placement.oldMan);
        for (unsigned i = 0; i < kChestCount; i++) printf(" %u", a.placement.item[i]);
        for (uint16_t s : a.placement.spot) printf(" %d", s == kNoItem ? -1 : s);
        printf("\n");
        return 0;
    }
    // data_test <part> <parts>: every parts-th world of the two big loops, and all the rest, so that several can run at once.
    const int part = argc == 3 ? atoi(argv[1]) : 0, parts = argc == 3 ? atoi(argv[2]) : 1;
    // The words of a race code are all different.
    for (unsigned i = 0; i < 256; i++)
        for (unsigned j = i + 1; j < 256; j++) CHECK(!Eq(kWords[i], kWords[j]));
    CheckFirstVersion(part, parts);
    unsigned combos = 0;
    static int glider[4][2];
    // The same with only some regions for what Link needs, and Champions' abilities among it: the last thing to be moved.
    for (int seed = part; seed < 1200; seed += parts) {
        Values v = DefaultValues();
        v[Id::Chests] = seed % 7 != 6;
        v[Id::Progression] = seed % 3 ? Val::FromAll : Val::FromAll & ~Val::FromKoroks;
        v[Id::WinConditions] = Val::WinChampions;
        v[Id::NeededRegions] = 1 + seed % 3;
        BuildRun(a, v, std::to_string(seed).c_str());
        CheckDlc(a);
        CheckNew(a);
    }
    // The Koroks are sorted and found by their number. A filler is an ordinary thing.
    for (unsigned i = 1; i < KorokTable::kKorokCount; i++) CHECK(KorokTable::kKoroks[i - 1].hash < KorokTable::kKoroks[i].hash);
    for (unsigned i = 0; i < KorokTable::kKorokCount; i++) CHECK(FindKorok(KorokTable::kKoroks[i].hash) == (int)(kFirstKorok + i));
    CHECK(FindKorok(0) == -1 && FindKorok(0xFFFFFFFF) == -1);
    for (const Filler& f : kFillers) CHECK(StartsWith(kItemNames[f.item], "Item_") && f.weight);
    // Every reward outside a chest has a name of its own in the saves.
    {
        static uint32_t key[kSpotCount];
        for (unsigned i = 0; i < kSpotCount; i++) {
            key[i] = Fnv32(SpotKey(i).s);
            CHECK(SpotKey(i).n < 23);
            for (unsigned k = 0; k < i; k++) CHECK(key[k] != key[i]);
        }
    }
    // The big loop: every choice for chests, Paraglider and Koroks. Nothing is lost, nothing that must be found lies where it can't be.
    for (int c = 0; c < 3; c++)
        for (int g = 0; g < 4; g++)
            for (int kor = 0; kor < 2; kor++)
                for (int seed = part; seed < 250; seed += parts) {
                    Values v = DefaultValues();
                    v[Id::Chests] = c;
                    v[Id::OldMan] = g;
                    v[Id::Progression] = kor * Val::FromAll;
                    v[Id::Dlc] = seed & 1;
                    v[Id::MasterSword] = seed % 5 == 1;
                    v[Id::InventorySlots] = seed % 7 == 1;
                    char st[20];
                    sprintf(st, "%d", seed * 7919);
                    BuildRun(a, v, st);
                    ++combos;
                    CheckDlc(a);
                    CheckNew(a);
                    int gl = 0;
                    for (unsigned i = 0; i < kChestCount; i++) {
                        gl += a.placement.item[i] == kParagliderItem;
                        if (kChests[i].flags & kFixed) CHECK(a.placement.item[i] == kChests[i].item);
                        CHECK(a.placement.item[i] < kItemCount);
                    }
                    CHECK(gl == (g == Val::OldManVanilla ? 0 : 1));
                    if (!c)
                        for (unsigned i = 0; i < kChestCount; i++)
                            CHECK(a.placement.item[i] == kChests[i].item || (int)i == a.placement.paragliderChest || v[Id::MasterSword]);
                    // Specials exist exactly as often as in the original game (of the seeds, kSeedCount), never where they could be lost.
                    {
                        static int want[kItemCount], got[kItemCount];
                        memset(want, 0, sizeof want);
                        memset(got, 0, sizeof got);
                        for (unsigned i = 0; i < kSpotCount; i++) {
                            const uint16_t it = a.placement.spot[i];
                            want[SpotVanilla(i)] += !(kor && IsKorok(i) && i >= kFirstKorok + kSeedCount);
                            if (!kor || !SpotInWorld(i, a.values)) {
                                CHECK(it == kNoItem);
                                got[SpotVanilla(i)]++;
                                continue;
                            }
                            CHECK(it < kItemCount && it != kParagliderItem && SpotTakes(i, it) && IsInventoryItem(it));
                            if (it < kItemCount) got[it]++;
                        }
                        for (unsigned i = 0; i < kChestCount; i++)
                            if (IsSpecial(a.placement.item[i])) {
                                got[a.placement.item[i]]++;
                                CHECK(ChestTakesSpecials(kChests[i]));
                            }
                        CHECK(a.placement.oldMan == kNoItem || (!IsSpecial(a.placement.oldMan) && !NeedsStandIn(a.placement.oldMan)));
                        for (uint16_t sp : kSpecials) CHECK(got[sp] == want[sp]);
                    }
                    if (g != Val::OldManVanilla) {
                        CHECK(a.placement.paragliderChest >= 0);
                        const Entry& e = kChests[a.placement.paragliderChest];
                        CHECK(e.flags & kParaglider);
                        glider[g][(e.flags & kShrine) != 0]++;
                        CHECK(IsInventoryItem(a.placement.oldMan));
                        if (!c && IsInventoryItem(e.item)) CHECK(a.placement.oldMan == e.item);
                    } else CHECK(a.placement.oldMan == kNoItem);
                    // Shuffled: nothing is lost but what there is plenty of, and spare copies of gear, which make way for the slots and for the
                    // weapons that no chest had.
                    if (c == 1 && !kor) {
                        static int left[kItemCount], total[kItemCount];
                        static bool had[kItemCount];
                        memset(left, 0, sizeof left);
                        memset(total, 0, sizeof total);
                        memset(had, 0, sizeof had);
                        for (unsigned i = 0; i < kChestCount; i++) {
                            ++left[kChests[i].item];
                            ++total[kChests[i].item];
                            --left[a.placement.item[i]];
                            had[kChests[i].item] |= InPool(kChests[i], a.values);
                        }
                        if (g) {
                            --left[a.placement.oldMan];
                            ++left[kParagliderItem];
                        }
                        int gone = 0, came = 0;
                        for (unsigned i = 0; i < kItemCount; i++) {
                            const bool gear = IsGear(i) && had[i];
                            if (IsPlenty(i) || gear) {
                                CHECK(left[i] >= 0 || (int)i == a.placement.oldMan);
                                if (gear) CHECK(left[i] < total[i]);
                                gone += left[i];
                                continue;
                            }
                            came -= left[i];
                            CHECK(IsSlot(i)           ? left[i] == -SlotsToFind(v, i - kFirstSlot)
                                  : i == kMasterSword ? left[i] == -v[Id::MasterSword]
                                                      : left[i] == (StartsWith(kItemNames[i], "Weapon_") && !had[i] ? -1 : 0));
                        }
                        CHECK(gone == came);
                    }
                    if (seed < 2) {
                        uint32_t n = SerializeRun(a, buf, kRunFileMax);
                        CHECK(n > 0);
                        CHECK(DeserializeRun(buf, n, b) == LoadResult::Ok);
                        CHECK(!memcmp(&a.placement.item, &b.placement.item, sizeof a.placement.item));
                        CHECK(!memcmp(a.placement.spot, b.placement.spot, sizeof a.placement.spot));
                        CHECK(a.placement.oldMan == b.placement.oldMan);
                        CHECK(a.placement.paragliderChest == b.placement.paragliderChest);
                        CHECK(!memcmp(&a.values, &b.values, sizeof(Values)));
                        CHECK(a.seed == b.seed && !strcmp(a.seedText, b.seedText));
                    }
                }
    // Every choice of who gives random items.
    {
        unsigned worlds = 0;
        for (int c = 0; c < 3; c++)
            for (int mask = 0; mask <= Val::FromAll; mask++)
                for (int seed = part; seed < 24; seed += parts) {
                    Values v = DefaultValues();
                    v[Id::Chests] = c;
                    v[Id::Progression] = mask;
                    v[Id::OldMan] = seed % 4;
                    v[Id::Dlc] = seed % 3 != 0;
                    v[Id::WinConditions] = seed % 16;
                    v[Id::MasterSword] = seed % 5 == 1;
                    v[Id::InventorySlots] = seed % 7 == 1;
                    v[Id::ShrineEntrances] = seed % 2;
                    v[Id::LinkAbilities] = seed % 4 ? 0 : Val::AbilitiesAll;
                    char st[20];
                    sprintf(st, "%d", seed * 31337 + mask);
                    BuildRun(a, v, st);
                    ++worlds;
                    CHECK(Play(a) == 0);
                    CheckDlc(a);
                    CheckNew(a);
                    const bool thin = !c && !(mask & Val::FromKoroks), souls = (v[Id::WinConditions] & Val::WinBeasts) && (mask & Val::FromBeasts);
                    static unsigned n[kItemCount];
                    memset(n, 0, sizeof n);
                    static bool had[kItemCount];
                    memset(had, 0, sizeof had);
                    unsigned other = 0, usual = 0;
                    for (unsigned i = 0; i < kChestCount; i++) {
                        const uint16_t it = a.placement.item[i];
                        ++n[it];
                        had[kChests[i].item] |= InPool(kChests[i], a.values);
                        if (IsSpecial(it)) CHECK(ChestTakesSpecials(kChests[i]));
                        if (!c)
                            CHECK(it == kChests[i].item || (int)i == a.placement.paragliderChest || it == kMasterSword || IsAbility(it) ||
                                  v[Id::LinkAbilities] || v[Id::MasterSword]);
                    }
                    if (a.placement.oldMan != kNoItem) ++n[a.placement.oldMan];
                    for (unsigned s = 0; s < kSpotCount; s++) {
                        const uint16_t it = a.placement.spot[s];
                        CHECK((it != kNoItem) == SpotPicked(s, v));
                        if (it == kNoItem) {
                            ++n[SpotVanilla(s)];
                            continue;
                        }
                        ++n[it];
                        CHECK(SpotTakes(s, it) && IsInventoryItem(it) && !IsAbility(it) && IsSoul(it) == (souls && s >= kFirstChampion && s < kFirstHeart));
                        other += it != SpotVanilla(s);
                        ++usual;
                        if ((v[Id::WinConditions] & Val::WinChampions) && (RewardGroup(s) == Val::FromStatues || IsQuest(s)))
                            for (unsigned k = 3; k < 7; k++) CHECK(it != kSpecials[k]);
                    }
                    if (mask) CHECK(other * 4 > usual || (!c && mask == Val::FromBeasts));    // it has to show
                    auto kept = [&](uint16_t it, unsigned all, int from) {
                        if (thin && (mask & from)) CHECK(n[it] < all && n[it] * 3 >= all * 2 - 2);
                        else CHECK(n[it] == all);
                    };
                    kept(kOrbItem, kMonkCount + kDlcMonkCount, Val::FromShrines);
                    kept(kStaminaItem, kStatueCount - kStatueHearts, Val::FromStatues);
                    if (!thin || mask != Val::FromBeasts) kept(kHeartItem, kStatueHearts + kBeastCount, Val::FromStatues | Val::FromBeasts);
                    for (unsigned k = 3; k < 7; k++) CHECK(n[kSpecials[k]] == 1);
                    CHECK(n[kSeedItem] == (mask & Val::FromKoroks ? kSeedCount : KorokTable::kKorokCount));
                    CHECK(n[kHeartItem] >= 13);
                    if (c == 1)
                        for (unsigned i = 0; i < kItemCount; i++)
                            if (had[i] && (IsGear(i) || !IsPlenty(i)) && !NeedsStandIn(i)) CHECK(n[i]);
                }
        printf("reward groups: %u worlds\n", worlds);
    }
    // What hints cost changes nothing in the world; Star Fragments and Gossip Shards aren't offered any more.
    {
        for (int c = 0; c < 3; c++)
            for (int seed = 0; seed < 20; seed++) {
                Values v = DefaultValues();
                v[Id::Chests] = c;
                char st[20];
                sprintf(st, "%d", seed * 31 + 1);
                BuildRun(b, v, st);
                for (int cur = 0; cur < 4; cur++) {
                    v[Id::HintCurrency] = cur;
                    BuildRun(a, v, st);
                    CHECK(!memcmp(&a.placement, &b.placement, sizeof a.placement));
                    CHECK(a.values[Id::HintCurrency] == (cur ? 1 : 0));
                }
            }
        // A save from before goes on with them, and without the new rules.
        BuildRun(a, DefaultValues(), "Zelda");
        a.values[Id::HintCurrency] = Val::HintsShards;
        a.values[Id::SlotItems] = a.values[Id::AllWeapons] = 0;
        const uint32_t k = SerializeRun(a, buf, kRunFileMax);
        CHECK(DeserializeRun(buf, k, b) == LoadResult::Ok && b.values[Id::HintCurrency] == Val::HintsShards && !b.values[Id::SlotItems] &&
              !b.values[Id::AllWeapons]);
        CHECK(!strcmp(kItemNames[kHintItem], "Obj_HintStone") && IsOwn(kHintItem) && !IsCommon(kHintItem) && !IsSpecial(kHintItem) && NeedsStandIn(kHintItem));
        CHECK(!IsCommon(FindItem(Fnv32("Item_Ore_J"))) && IsCommon(FindItem(Fnv32("Item_Ore_I"))));
    }
    // Abilities, souls and the Champions' abilities as win conditions, in every kind of world.
    {
        static unsigned at[kAbilityCount], inShrine[kAbilityCount];
        static bool used[kChestCount];
        unsigned open = 0, plateau = 0;
        for (const Entry& e : kChests) {
            CHECK((e.shrine != kNoShrine) == ((e.flags & kShrine) != 0) &&
                  (e.shrine == kNoShrine || (e.shrine < kShrineCount && (e.shrine >= kMonkCount) == ((e.flags & kDlc) != 0))));
            CHECK(!(e.flags & kDlc) || !(e.flags & (kFixed | kParaglider | kAbility | kFirst)));
            CHECK(!(e.flags & (kMaster | kTrial)) || (e.flags & kDlc));
            open += (e.flags & kAbility) != 0;
            plateau += (e.flags & (kAbility | kParaglider | kFirst)) == (kAbility | kParaglider);
        }
        unsigned walked[2] = {};
        for (int c = 0; c < 3; c++)
            for (int g = 0; g < 4; g++)
                for (int kor = 0; kor < 2; kor++)
                    for (int w = 0; w < 4; w++)
                        for (int seed = part; seed < 60; seed += parts) {
                            Values v = DefaultValues();
                            v[Id::Chests] = c;
                            v[Id::OldMan] = g;
                            v[Id::Progression] = kor * Val::FromAll;
                            v[Id::Dlc] = seed % 7 > 2;
                            char st[20];
                            sprintf(st, "%d", seed * 104729 + w);
                            BuildRun(b, v, st);
                            const int32_t locks = seed % 3 ? (int32_t)((seed * 0x9E3779B1u >> 7) & Val::AbilitiesAll) : Val::AbilitiesAll;
                            v[Id::LinkAbilities] = locks;
                            v[Id::WinConditions] = w | (seed % 4) << 2;
                            v[Id::ShrineEntrances] = seed % 5 > 1;
                            v[Id::BeastEntrances] = seed % 5 > 2;
                            v[Id::MasterSword] = seed % 3 == 1;
                            v[Id::InventorySlots] = seed % 4 == 1;
                            v[Id::AbilityStart] = (seed / 3 + w) % 2;
                            const bool all = locks == Val::AbilitiesAll, extreme = all && v[Id::AbilityStart] == Val::StartExtreme;
                            const uint32_t given = extreme ? Bit(Ability::Sprint) | Bit(Ability::Crouch) : all ? Bit(Ability::Climb) : 0;
                            BuildRun(a, v, st);
                            CHECK(Play(a) == 0);
                            CheckDlc(a);
                            CheckNew(a);
                            const Entrances::Map doors = Entrances::Build(v, a.seed);
                            bool hit = false;
                            CHECK(a.placement.paragliderChest == b.placement.paragliderChest);
                            unsigned n[kItemCount] = {};
                            for (unsigned i = 0; i < kChestCount; i++) {
                                const uint16_t it = a.placement.item[i];
                                const uint16_t f = kChests[i].flags;
                                ++n[it];
                                if (f & kFixed) CHECK(it == kChests[i].item);
                                if (IsSpecial(it)) CHECK(ChestTakesSpecials(kChests[i]));
                                if (!IsAbility(it)) continue;
                                ++at[it - kFirstAbility];
                                used[i] = true;
                                CHECK(f & kAbility);
                                CHECK(!(f & (kFixed | kBeast | kBreakable)));
                                const unsigned sh = kChests[i].shrine;
                                inShrine[it - kFirstAbility] += sh != kNoShrine;
                                if ((f & kParaglider) && sh != 9) hit |= it == AbilityItem(Ability::Weapon) || it == AbilityItem(Ability::Bow);
                                CHECK(((f & kFirst) != 0) == (it == AbilityItem(Ability::Climb) && !extreme));
                                if (extreme && it == AbilityItem(Ability::Climb)) ++walked[kChests[i].hash == 946822747u];
                                if (it == AbilityItem(Ability::Talk)) CHECK(f & kParaglider);
                                if (it == AbilityItem(Ability::Eat))
                                    CHECK((f & kParaglider) && (sh == kNoShrine ? (f & kWarm) != 0 : doors.from[sh] != 9 && doors.from[sh] != 65));
                                if (it == AbilityItem(Ability::Armor)) CHECK(!(f & kNeedsArmor));
                            }
                            CHECK(hit || !(locks >> (int)Ability::Weapon & 1));
                            for (unsigned k = 0; k < kAbilityCount; k++) CHECK(n[kFirstAbility + k] == (unsigned)((locks & ~given) >> k & 1));
                            CHECK(n[kParagliderItem] == (g ? 1u : 0u));
                            for (unsigned i = 0; i < kSpotCount; i++) {
                                const uint16_t it = a.placement.spot[i];
                                if (it == kNoItem) {
                                    ++n[SpotVanilla(i)];
                                    continue;
                                }
                                ++n[it];
                                CHECK(!IsAbility(it) && SpotTakes(i, it) && IsInventoryItem(it));
                                CHECK(IsSoul(it) == (kor && (w & 1) && i >= kFirstChampion && i < kFirstHeart));
                                if (IsSoul(it)) CHECK(it == kFirstSoul + i - kFirstChampion);
                                if ((w & 2) && ((i >= kFirstStatue && i < kFirstChampion) || IsQuest(i)))
                                    for (unsigned k = 3; k < 7; k++) CHECK(it != kSpecials[k]);
                            }
                            CHECK(n[kOrbItem] == kMonkCount + kDlcMonkCount && n[kStaminaItem] == kStatueCount - kStatueHearts &&
                                  n[kHeartItem] == kStatueHearts + kBeastCount && n[kSeedItem] == (kor ? kSeedCount : KorokTable::kKorokCount));
                            for (unsigned k = 3; k < 7; k++) CHECK(n[kSpecials[k]] == 1);
                            // Gear isn't lost, unless its chest was never shuffled into the count (Random rolls).
                            if (c == 1 && !(w & 1)) {
                                unsigned m[kItemCount] = {};
                                for (uint16_t it : b.placement.item) ++m[it];
                                for (unsigned i = 0; i < kSpotCount; i++) ++m[b.placement.spot[i] != kNoItem ? b.placement.spot[i] : SpotVanilla(i)];
                                m[kMasterSword] = n[kMasterSword];
                                if (a.placement.oldMan != kNoItem) {
                                    ++m[b.placement.oldMan];
                                    ++n[a.placement.oldMan];
                                }
                                for (unsigned i = 0; i < kItemCount; i++)
                                    if (IsGear(i)) CHECK((n[i] != 0) == (m[i] != 0));
                            }
                            if (seed < 2) {
                                uint32_t k = SerializeRun(a, buf, kRunFileMax);
                                CHECK(k && DeserializeRun(buf, k, b) == LoadResult::Ok && !memcmp(&a.placement, &b.placement, sizeof a.placement) &&
                                      !memcmp(&a.values, &b.values, sizeof(Values)));
                            }
                        }
        CHECK(walked[0] && walked[1]);             // both chests he can walk to get their turn
        unsigned u = 0;
        for (bool x : used) u += x;
        printf("abilities: %u chests may hold one (%u on the Great Plateau for Talking), %u did\n", open, plateau, u);
        printf("in a shrine, of 100:");
        for (unsigned k = 0; k < kAbilityCount; k++)
            if (at[k]) {
                printf(" %s %u", kItemNames[kFirstAbility + k] + 12, inShrine[k] * 100 / at[k]);
                CHECK((inShrine[k] != 0) == (k != (unsigned)Ability::Climb));
            }
        printf("\n");
        for (const OwnItem& o : kOwnItems) {
            int lines = 1, col = 0;
            for (const char16_t* p = o.desc; *p; ++p)
                if (*p == '\n') {
                    ++lines;
                    col = 0;
                } else {
                    CHECK(*p < 128);
                    CHECK(++col <= 44);
                }
            CHECK(lines == 3);
        }
        for (unsigned i = kHintItem; i < kItemCount; i++) {
            CHECK(FindOwn(kItemNames[i]) == (int)i && NeedsStandIn(i) && IsInventoryItem(i) && !IsCommon(i) && !IsGear(i));
            Str<64> l;
            l.Add(kItemNames[i]).Add("_Name");
            CHECK(FindText(l.s) == Own(i).name);
            l.Clear().Add(kItemNames[i]).Add("_Desc");
            CHECK(FindText(l.s) == Own(i).desc);
            CHECK(!FindText(kItemNames[i]));
            CHECK((Own(i).cant != nullptr) == IsAbility(i));
        }
        CHECK(FindText("RandoTalk0") == kBabble[0] && FindText("RandoTalk7") == kBabble[7] && !FindText("RandoTalk8") && !FindText("RandoTalk") &&
              !FindText("RandoTalk00") && FindText("RandoTalkR") == kNoRide && FindOwn("Obj_KorokNuts") < 0 && FindOwn("Weapon_Sword_001") < 0 &&
              FindOwn("") < 0 && FindOwn(nullptr) < 0);
    }
    // A monk's shrine and a shrine's monk lead back to each other.
    for (unsigned s = 0; s < kSpotCount; s++) CHECK(MonkShrine(s) < 0 || MonkSpot((unsigned)MonkShrine(s)) == (int)s);
    CHECK(MonkSpot(121) == -1 && MonkSpot(134) == -1 && MonkSpot(136) == -1 && MonkSpot(135) == (int)kFirstQuest - 1);
    printf("hearts that no Korok, quest, statue or DLC place has: at least %u\n", g_NearLeast);
    // Without the DLC nobody gets a world with it, whatever the menu or a preset says; and a world made without it stays the same once it is there.
    {
        Values v = DefaultValues();
        BuildRun(a, v, "Zelda");
        CHECK(a.values[Id::Dlc] == 1);
        v[Id::Dlc] = 0;
        BuildRun(b, v, "Zelda");
        CHECK(memcmp(&a.placement, &b.placement, sizeof a.placement) != 0);
        v[Id::Dlc] = 1;
        g_DlcInstalled = false;
        CHECK(!IsRelevant(v, (unsigned)Id::Dlc));
        BuildRun(a, v, "Zelda");
        g_DlcInstalled = true;
        CHECK(a.values[Id::Dlc] == 0 && !memcmp(&a.placement, &b.placement, sizeof a.placement));
    }
    // The Paraglider was only where the setting allows, and everywhere it does.
    CHECK(glider[Val::OldManShrine][1] && !glider[Val::OldManShrine][0] && glider[Val::OldManPlateau][0] && !glider[Val::OldManPlateau][1] &&
          glider[Val::OldManAll][0] && glider[Val::OldManAll][1]);
    {
        unsigned in = 0, out = 0;
        for (const Entry& e : kChests)
            if ((e.flags & kParaglider) && !(e.flags & kFixed)) ++(e.flags & kShrine ? in : out);
        printf("paraglider chests: %u in shrines, %u outside; with Random All %d / %d\n", in, out, glider[3][1], glider[3][0]);
    }
    // Settings with flags: what their value is called, and which abilities a world has by its age.
    {
        const unsigned L = (unsigned)Id::LinkAbilities, W = (unsigned)Id::WinConditions;
        const SettingInfo& s = kSettings[L];
        CHECK(!strcmp(ValueText(L, 0).s, "Off") && !strcmp(ValueText(L, s.max).s, "All") && !strcmp(ValueText(L, 1 << 17).s, "Eat") &&
              !strcmp(ValueText(L, 0x20001).s, "2 of 19") && !strcmp(ValueText(W, 12).s, "2 of 4") && !strcmp(ValueText(0, 1).s, "Shuffled"));
        CHECK(CountFlags(s.max) == (int)kAbilityCount - 1 && FlagAt(s, 0) == 0 && FlagAt(s, 2) == 3 && FlagAt(s, 18) == 19 && FlagAt(s, 19) == -1 &&
              ClampValue(L, -1) == 0 && ClampValue(L, 0x7fffffff) == s.max && ClampValue(L, 4) == 0);
        Str<96> t;
        CHECK(!strcmp(FlagNames(t, kSettings[W], 12).s, "Memories, Master Sword"));
        for (unsigned i = 0; i < kAbilityCount; i++)
            CHECK((s.choices[i].name != nullptr) == (i != (unsigned)Ability::Jump) && (s.max >> i & 1) == (i != (unsigned)Ability::Jump));
        CHECK(IsAbilityIn(1, Ability::Jump, 7) && !IsAbilityIn(1, Ability::Jump, 10) && !IsAbilityIn(s.max, Ability::Ride, 8) &&
              IsAbilityIn(s.max, Ability::Ride, 9) && !IsAbilityIn(s.max, Ability::Eat, 9) && IsAbilityIn(s.max, Ability::Eat, 10) &&
              !IsAbilityIn(1 << 17, Ability::Climb, 10));
        unsigned warm = 0, hot = 0;
        for (const Entry& e : kChests) {
            warm += (e.flags & kWarm) != 0;
            hot += (e.flags & kNeedsArmor) != 0;
        }
        CHECK(warm == 7 && hot == 14);
    }
    // A save comes back as it was written. Nothing broken is taken for one.
    BuildRun(a, DefaultValues(), "Zelda");
    uint32_t n = SerializeRun(a, buf, kRunFileMax);
    printf("combos %u, run file %u bytes, header %u\n", combos, n, impl::kHeaderSize);
    CHECK(DeserializeRun(buf, 0, b) == LoadResult::NoFile);
    CHECK(DeserializeRun(buf, n / 2, b) == LoadResult::Damaged);
    auto fix = [&](uint32_t k) {
        uint32_t c = Crc32(buf2, k - 4);
        memcpy(buf2 + k - 4, &c, 4);
    };
    srand(1);
    for (int i = 0; i < 3000; i++) {
        memcpy(buf2, buf, n);
        buf2[rand() % n] ^= 1 << (rand() % 8);
        CHECK(DeserializeRun(buf2, n, b) == LoadResult::Damaged);
    }
    // random junk with a VALID crc must never crash or index out of range
    for (int i = 0; i < 3000; i++) {
        memcpy(buf2, buf, n);
        for (int k = 0; k < 8; k++) buf2[4 + rand() % (i % 2 ? 120 : n - 8)] = rand();
        fix(n);
        LoadResult r = DeserializeRun(buf2, n, b);
        if (r == LoadResult::Ok || r == LoadResult::OkOlder || r == LoadResult::OkNewer) {
            for (unsigned c = 0; c < kChestCount; c++) CHECK(b.placement.item[c] < kItemCount);
            for (unsigned s = 0; s < kSpotCount; s++) CHECK(b.placement.spot[s] == kNoItem || SpotTakes(s, b.placement.spot[s]));
        }
    }
    // newer format, older/newer version, extended header, unknown setting
    memcpy(buf2, buf, n);
    buf2[4] = 3;
    fix(n);
    CHECK(DeserializeRun(buf2, n, b) == LoadResult::TooNew);
    memcpy(buf2, buf, n);
    buf2[10] = 9;
    fix(n);
    CHECK(DeserializeRun(buf2, n, b) == LoadResult::OkNewer);
    memcpy(buf2, buf, n);
    buf2[10] = 0;
    fix(n);
    CHECK(DeserializeRun(buf2, n, b) == LoadResult::OkOlder);
    {
        uint32_t h = impl::kHeaderSize;
        memcpy(buf2, buf, h);
        memset(buf2 + h, 0xAA, 16);
        memcpy(buf2 + h + 16, buf + h, n - h);
        buf2[6] = h + 16;
        fix(n + 16);
        CHECK(DeserializeRun(buf2, n + 16, b) == LoadResult::Ok);
        CHECK(!memcmp(&a.placement.item, &b.placement.item, sizeof a.placement.item));
    }
    {
        memcpy(buf2, buf, n);
        buf2[impl::kHeaderSize] ^= 0x55;
        fix(n);
        CHECK(DeserializeRun(buf2, n, b) == LoadResult::Ok);
        CHECK(b.values.v[0] == kSettings[0].vanilla);
    }
    // Saves from before 0.9.0: the header without a run id, and the settings under their old names.
    {
        auto old = [&](std::initializer_list<std::pair<const char*, int>> set, bool format1) {
            Values o = VanillaValues();
            BuildRun(a, o, "Zelda", 7);
            uint32_t k = SerializeRun(a, buf, kRunFileMax);
            const uint32_t h = impl::kHeaderSize, h2 = format1 ? impl::kHeaderSize1 : impl::kHeaderSize2;
            memcpy(buf2, buf, h2);
            uint32_t at = h2;
            for (auto& s : set) {
                uint32_t key = Fnv32(s.first);
                memcpy(buf2 + at, &key, 4);
                memcpy(buf2 + at + 4, &s.second, 4);
                at += 8;
            }
            const uint32_t rest = h + 8 * kSettingCount;
            memcpy(buf2 + at, buf + rest, k - rest);
            k = at + k - rest;
            buf2[4] = format1 ? 1 : 2;
            buf2[6] = (uint8_t)h2;
            buf2[7] = (uint8_t)(h2 >> 8);
            buf2[10] = 0;
            buf2[9] = 8;
            const uint16_t c = (uint16_t)set.size();
            memcpy(buf2 + 44, &c, 2);
            fix(k);
            return DeserializeRun(buf2, k, b);
        };
        CHECK(old({{"chests", 1},        {"shrine_chests", 0}, {"beast_chests", 0},  {"old_man", 1},      {"monks", 1},          {"statues", 1},
                   {"champions", 1},     {"beast_hearts", 1},  {"koroks", 1},        {"loose_items", 2},  {"wild_items", 3},     {"enemies", 2},
                   {"enemy_weapons", 1}, {"enemy_drops", 1},   {"paraglider", 1},    {"cutscenes", 1},    {"skip_forbidden", 1}, {"skip_delay", 0},
                   {"text_speed", 3},    {"text_advance", 1},  {"advance_delay", 0}, {"position_hud", 1}, {"marker_warp", 1},    {"spoiler_log", 1}},
                  false) == LoadResult::OkOlder);
        CHECK(b.id == 0 && b.values[Id::Chests] == 1 && b.values[Id::Progression] == Val::FromAll && !b.values[Id::AllEnemies] && b.values[Id::World] == 2 &&
              b.values[Id::LooseItems] == 2 && b.values[Id::WildItems] == 3 && b.values[Id::EnemySpawns] == Val::EnemiesRandomWild &&
              b.values[Id::OldMan] == Val::OldManShrine);
        CHECK(b.values[Id::Cutscenes] == Val::CutExperimental && b.values[Id::InstantText] == 1 && b.values[Id::TextAdvance] == 1 &&
              b.values[Id::Hearts] == 0 && b.values[Id::Permadeath] == 0 && b.values[Id::MarkerWarp] == 1);
        CHECK(!memcmp(&a.placement, &b.placement, sizeof a.placement));
        // 0.15.0 to 0.16.0: the abilities all at once, and a setting for each win condition.
        CHECK(old({{"link_abilities", 1}, {"win_beasts", 1}, {"win_champions", 0}, {"win_memories", 1}, {"win_sword", 1}}, false) == LoadResult::OkOlder &&
              b.values[Id::LinkAbilities] == 0x7FFB && b.values[Id::WinConditions] == 13);
        CHECK(old({{"link_abilities", 0}, {"win_beasts", 0}}, false) == LoadResult::OkOlder && b.values[Id::LinkAbilities] == 0 &&
              b.values[Id::WinConditions] == 0);
        // 0.7.0: loose items without growing things. The plants must stay what they are.
        CHECK(old({{"chests", 1}, {"loose_items", 2}, {"enemies", 1}, {"paraglider", 0}, {"text_speed", 0}, {"cutscenes", 0}, {"skip_forbidden", 1}}, false) ==
              LoadResult::OkOlder);
        CHECK(b.values[Id::LooseItems] == 2 && b.values[Id::WildItems] == 0 && b.values[Id::World] == 2 &&
              b.values[Id::EnemySpawns] == Val::EnemiesRandomTame && b.values[Id::OldMan] == Val::OldManAll && b.values[Id::Cutscenes] == 0 &&
              b.values[Id::InstantText] == 0 && b.values[Id::Progression] == 0);
        CHECK(old({{"chests", 2}, {"paraglider", 2}}, true) == LoadResult::OkOlder);
        CHECK(b.values[Id::Chests] == 2 && b.values[Id::OldMan] == Val::OldManVanilla && b.values[Id::EnemySpawns] == 0);
    }
    // the run id, and the list of ended runs
    {
        BuildRun(a, DefaultValues(), "Zelda", 0xDEADBEEF);
        uint32_t k = SerializeRun(a, buf, kRunFileMax);
        CHECK(DeserializeRun(buf, k, b) == LoadResult::Ok && b.id == 0xDEADBEEF);
        static FallenList f, g;
        static char t[kFallenFileMax];
        f.Add(0, "x");
        CHECK(!f.count && !f.Has(0));
        f.Add(0xDEADBEEF, "Zelda\n1");
        f.Add(0xDEADBEEF, "again");
        f.Add(5, "");
        CHECK(f.count == 2 && f.Has(5) && !f.Has(6));
        for (unsigned i = 0; i < 2; i++) {
            unsigned m = f.Write(t, sizeof t);
            CHECK(m);
            g.Parse(t, m);
            CHECK(g.count == f.count);
            for (unsigned e = 0; e < f.count; e++) CHECK(g.items[e].id == f.items[e].id && !strcmp(g.items[e].seed, f.items[e].seed));
            for (uint32_t n = 1; n <= 1000; n++) f.Add(n * 77777, "a seed of 19 letter");
            CHECK(f.count == kMaxFallen && f.Has(77777000) && !f.Has(0xDEADBEEF));
        }
        for (int i = 0; i < 2000; i++) {
            unsigned m = f.Write(t, sizeof t);
            for (int k = 0; k < 30; k++) t[rand() % m] = (char)rand();
            g.Parse(t, m);
            CHECK(g.count <= kMaxFallen);
            CHECK(!g.Has(0));
        }
        CHECK(!f.Write(t, 100));
    }
    // Its file can't be read for a while: it isn't written over, and what ended meanwhile is in it afterwards.
    {
        static FallenFile<Disk> first, second, third;
        CHECK(!first.Has(1) && first.Add(1, "one") && first.Add(2, "two") && first.Add(2, "two") && first.disk.f.size() == 1);
        second.disk = first.disk;
        second.disk.fails = true;
        CHECK(!second.Has(1) && !second.Add(3, "three") && second.Has(3) && second.disk.f == first.disk.f);
        second.disk.fails = false;
        CHECK(second.Has(1) && second.Has(2) && second.Has(3));
        third.disk = second.disk;
        CHECK(third.Has(1) && third.Has(3) && third.Count() == 3);
        third.disk.full = true;
        CHECK(!third.Add(4, "four") && third.Has(4) && third.disk.f == second.disk.f);
        third.disk.full = false;
        CHECK(third.Has(4) && third.disk.f != second.disk.f);
    }
    // Hints stay bought, whatever save is loaded (bought.hpp).
    {
        using Hints::Kind;
        Values v = DefaultValues();
        v[Id::HintCurrency] = Val::HintsSeeds;
        v[Id::HintShrineRegion] = 1; v[Id::HintShrineExact] = 2; v[Id::HintItemRegion] = 3; v[Id::HintItemExact] = 5; v[Id::HintRegionCheck] = 4;
        // Saved with one hint bought and paid. Then three more, and back to that save.
        HintBook saved{}, now;
        Hints::Buy(saved, 7, Kind::Region, 1);
        saved.paid = saved.spent;
        now = saved;
        Hints::Buy(now, 7, Kind::Exact, 2);
        Hints::Buy(now, Hints::kFirstItem + 1, Kind::Exact, 5);
        Hints::Buy(now, Hints::kFirstRegion + 31, Kind::Region, 4);
        static BoughtFile<Disk> first, second, third;
        CHECK(!first.Find(9) && first.Add(9, now) && first.disk.f.size() == 1 && first.Find(9) && !first.Find(8));
        second.disk = first.disk;                          // the game was started again
        const HintBook* all = second.Find(9);
        HintBook b = saved;
        CHECK(all && AddHints(b, *all, v) == 3 && b.spent == 12 && b.Owed() == 11 && b.paid == 1);
        CHECK(Hints::Known(b, 7, Kind::Exact) && Hints::Known(b, Hints::kFirstItem + 1, Kind::Exact) && Hints::Known(b, Hints::kFirstRegion + 31, Kind::Region) &&
              !Hints::Known(b, 8, Kind::Region) && !Hints::Known(b, Hints::kFirstRegion, Kind::Region));
        const HintBook once = b;
        CHECK(AddHints(b, *all, v) == 0 && !memcmp(&b, &once, sizeof b));                   // not twice
        b = now;
        CHECK(AddHints(b, *all, v) == 0 && b.spent == now.spent);                          // the newest save owes nothing new
        // An older save goes on and buys another: the file has all of them. Runs without an id aren't in it.
        HintBook other = saved;
        Hints::Buy(other, 3, Kind::Region, 1);
        CHECK(second.Add(9, other) && Hints::Known(*second.Find(9), 3, Kind::Region) && Hints::Known(*second.Find(9), 7, Kind::Exact));
        CHECK(second.Add(0, now) && !second.Find(0));
        // The file can't be read or written for a while.
        third.disk = second.disk;
        third.disk.fails = true;
        CHECK(!third.Find(9) && !third.Add(10, now) && third.Find(10) && third.disk.f == second.disk.f);
        third.disk.fails = false;
        CHECK(third.Find(9) && third.Find(10) && third.disk.f != second.disk.f);
        third.disk.full = true;
        CHECK(!third.Add(11, now) && third.Find(11));
        third.disk.full = false;
        CHECK(third.Add(11, now));
        // Full: the run that bought nothing for the longest time goes. And damaged text.
        static BoughtList f, g;
        static char t[kBoughtFileMax];
        for (uint32_t n = 1; n <= kMaxBought; ++n) CHECK(f.Add(n * 0x01234567u, now));
        CHECK(!f.Add(0x01234567u, now) && f.count == kMaxBought && f.Add(5, saved) && f.count == kMaxBought && f.Find(0x01234567u) && !f.Find(2 * 0x01234567u));
        const unsigned m = f.Write(t, sizeof t);
        g.Parse(t, m);
        CHECK(m && g.count == f.count && !memcmp(g.items, f.items, sizeof(f.items[0]) * f.count) && !f.Write(t, 300));
        for (int i = 0; i < 2000; ++i) {
            const unsigned n = f.Write(t, sizeof t);
            for (int k = 0; k < 30; ++k) t[rand() % n] = (char)rand();
            g.Parse(t, n);
            CHECK(g.count <= kMaxBought && !g.Find(0));
        }
    }
    // A Champion's ability that is somewhere else isn't the game's to hand out (champions.hpp).
    {
        static const char* const kSouls[] = {"Obj_HeroSoul_Rito", "Obj_HeroSoul_Zora", "Obj_HeroSoul_Goron", "Obj_HeroSoul_Gerudo"};
        Values v = DefaultValues();
        v[Id::Progression] = Val::FromAll;
        BuildRun(a, v, "champions");
        for (unsigned i = 0; i < 4; ++i) {
            CHECK(Eq(kItemNames[SpotVanilla(kFirstChampion + i)], kSouls[i]) && Champions::Of(kSouls[i]) == (int)i);
            CHECK(Champions::IsElsewhere(a, kSouls[i]) == (a.placement.spot[kFirstChampion + i] < kItemCount));
        }
        CHECK(Champions::IsElsewhere(a, kSouls[0]) && !Champions::IsElsewhere(a, "Obj_KorokNuts") && !Champions::IsElsewhere(a, ""));
        a.active = false;
        CHECK(!Champions::IsElsewhere(a, kSouls[0]));
        v[Id::Progression] = Val::FromAll & ~Val::FromBeasts;
        BuildRun(a, v, "champions");
        for (const char* s : kSouls) CHECK(!Champions::IsElsewhere(a, s));      // they give their own: the game may
    }
    // A save slot's file: what this build can't use or read isn't lost with the next save.
    {
        struct Slots {
            std::map<std::string, std::string> f;
            bool fails = false;
            SlotRead Read(const char* p, uint8_t* to, uint32_t most, uint32_t& n) {
                n = 0;
                if (fails) return SlotRead::Failed;
                if (!f.count(p)) return SlotRead::Missing;
                if (f[p].size() > most) return SlotRead::Failed;
                n = (uint32_t)f[p].size();
                memcpy(to, f[p].data(), n);
                return SlotRead::Read;
            }
            bool Write(const char* p, const uint8_t* from, uint32_t n) {
                if (n || f.count(p)) f[p] = std::string((const char*)from, n);
                return true;
            }
        };
        static SlotFile<Slots> file;
        auto& f = file.disk.f;
        static Run plain;
        ClearRun(plain);
        BuildRun(a, DefaultValues(), "Zelda", 7);
        CHECK(file.Load("2", b) == LoadResult::NoFile && !b.active && file.Save("2", plain) && f.empty());
        CHECK(file.Save("2", a) && f["2"].size() == file.Size() && file.Load("2", b) == LoadResult::Ok && b.id == 7);
        const std::string run = f["2"];
        CHECK(file.Save("3", plain) && !f.count("3") && file.Save("2", plain) && f["2"].empty());       // the original game over a run
        for (const std::string& other : {std::string("junk"), run.substr(0, 99)}) {
            f = {{"2", other}, {"3", run}};
            CHECK(file.Load("2", b) == LoadResult::Damaged && !b.active && !file.Unread() && file.Save("2", plain) && f["2"] == other);
            CHECK(file.Save("3", plain) && f["3"] == other);
        }
        f = {{"2", run}, {"3", "another run"}, {"4", "another run"}};
        file.disk.fails = true;
        CHECK(file.Load("2", b) == LoadResult::Unread && !b.active && file.Unread());
        CHECK(!file.Save("2", b) && f["2"] == run && file.Unread());                                     // still not: left alone
        CHECK(!file.Save("3", b) && f["3"].empty() && f["2"] == run);
        file.disk.fails = false;
        CHECK(file.Save("4", b) && f["4"] == run && !file.Unread() && file.Save("2", b) && f["2"] == run);
        f["2"] = std::string(kRunFileMax + 1, 'x');                                                     // longer than any of ours
        CHECK(file.Load("2", b) == LoadResult::Unread && !file.Save("2", b) && f["2"].size() == kRunFileMax + 1);
        file.Forget();                                                                                  // a new game, without a run
        CHECK(file.Save("2", b) && f["2"].empty());
    }
    // Presets: one text each. What is written comes back, and junk is never out of range.
    {
        Values p = DefaultValues();
        for (unsigned i = 0; i < kSettingCount; i++)
            if (kSettings[i].section != Section::Hidden) p.v[i] = Top(kSettings[i]);
        unsigned m = WritePreset(p, txt, sizeof txt);
        printf("preset file %u of %u\n", m, kPresetFileMax);
        CHECK(m && m < kPresetFileMax / 2 && !WritePreset(p, txt, m - 1));
        m = WritePreset(p, txt, sizeof txt);
        const Values q = ReadPreset(txt, m);
        CHECK(!memcmp(&p, &q, sizeof p));
        txt[m] = 0;
        CHECK(strstr(txt, "reward_sources=31\r\n") && !strncmp(txt, "# For Import Preset: 1", 22) && !strchr(txt + 1, '#') && !strstr(txt, "all_enemies"));
        const char* j = "x=1\r\n[A]\r\n chests = 99 \nbogus=3\ntext_speed=-5\nprogression=1\n# no\nshops";
        const Values w = ReadPreset(j, strlen(j));
        CHECK(w[Id::Chests] == 2 && w[Id::Progression] == Val::FromAll && w[Id::Shops] == 0);
        const char* marked = "\xEF\xBB\xBF" "chests=1\r\n";       // as some editors save it
        CHECK(ReadPreset(marked, strlen(marked))[Id::Chests] == 1 && ReadPreset(marked, 3)[Id::Chests] == 0);
        CHECK(!memcmp(&(const Values&)ReadPreset("", 0), &(const Values&)VanillaValues(), sizeof p));
        for (int i = 0; i < 3000; i++) {
            memcpy(buf2, txt, m);
            for (int k = 0; k < 20; k++) buf2[rand() % m] = rand();
            const Values r = ReadPreset((char*)buf2, m);
            for (unsigned s = 0; s < kSettingCount; s++) CHECK(r.v[s] >= kSettings[s].min && r.v[s] <= kSettings[s].max);
        }
    }
    // Preset codes. These were given out: they have to mean the same for good.
    {
        using namespace PresetCode;
        const auto same = [](const Values& a, const Values& b) {
            for (unsigned i = 0; i < kSettingCount; ++i)
                if (kSettings[i].section != Section::Hidden && Effective(a, i) != Effective(b, i)) return false;
            return true;
        };
        const auto random = [] {
            Values v = VanillaValues();
            for (const Field& f : kFields) {
                const SettingInfo& s = Info(f.id);
                v[f.id] = rand() % 3 ? ClampValue((unsigned)f.id, s.flags ? rand() * 32768 + rand() : s.min + rand() % (Top(s) - s.min + 1)) : s.def;
            }
            return v;
        };
        Values all = DefaultValues(), v;
        Values all13 = all;                                // every setting there was up to 1.3.0
        for (const Field& f : kFields) all[f.id] = Info(f.id).flags && f.usual ? 1 : f.usual == Top(Info(f.id)) ? Info(f.id).min : Top(Info(f.id));
        Values mystery = DefaultValues();
        mystery[Id::Mystery] = 1;
        all[Id::Mystery] = 0;                              // or nothing else would count
        for (unsigned i = 0; i < 37; ++i) all13[kFields[i].id] = all[kFields[i].id];
        const struct { Values v; const char* code; } fixed[] = {{DefaultValues(), "1MWM"}, {VanillaValues(), "1H02-4RW0-G009-GN1G"}, {all13, "1N06-7RWB-1ZZZ-QCZ0-1DXQ-ZNMQ"},
                                                                      {all, "1N06-7RWB-1ZZZ-QCZ0-1DXQ-ZNCR-011"},
                                                                      {mystery, "1000-0000-0G44-K"}};
        for (const auto& f : fixed) {
            if (strcmp(Write(f.v).s, f.code)) printf("code %s\n", Write(f.v).s);
            CHECK(!strcmp(Write(f.v).s, f.code) && Decode(f.code, v) == Read::Ok && same(v, f.v));
        }
        // Where there is no DLC the code is the same: others may have it.
        for (int without = 1; without < 3; ++without) {
            for (const auto& f : fixed) {
                g_DlcInstalled = false;
                g_FirstVersion = without == 2;
                const Code c = Write(f.v);
                const bool read = Decode(f.code, v) == Read::Ok;
                g_DlcInstalled = true;
                g_FirstVersion = false;
                CHECK(!strcmp(c.s, f.code) && read && same(v, f.v));
            }
        }
        unsigned most = 0, missed = 0, tried = 0;
        for (int i = 0; i < 20000; ++i) {
            const Values a = random();
            const Code c = Write(a);
            if (c.n > most) most = c.n;
            CHECK(Decode(c.s, v) == Read::Ok && same(a, v) && !strcmp(Write(v).s, c.s));
            std::string t;                                 // as somebody might type it
            for (const char* p = c.s; *p; ++p)
                if (*p != '-' || i % 2) t += *p == '0' ? 'o' : *p == '1' ? (i % 3 ? 'l' : 'I') : (char)tolower(*p);
            CHECK(Decode((" " + t).c_str(), v) == Read::Ok && same(a, v));
            t = c.s;                                       // one wrong letter, or two that changed places
            const size_t k = rand() % t.size(), o = (k + 1) % t.size();
            if (i % 2) std::swap(t[k], t[o]);
            else t[k] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"[rand() % 32];
            if (t == c.s || t[k] == '-' || t[o] == '-') continue;
            ++tried;
            const Values before = v;
            if (Decode(t.c_str(), v) == Read::Ok) ++missed;
            else CHECK(!memcmp(&before, &v, sizeof v));
        }
        printf("preset codes: %u letters at most, %u of %u typos not seen\n", most, missed, tried);
        CHECK(most <= kMost && missed < 5);
        for (const char* bad : {"", "1", "1-", "10", "hello world", "1UUU", "zelda", "1C4K 90TW 1C4K 90TW 1C4K 90TW 1C4K 90TW 1C4K 90TW 1C4K 90TW 1C4K"})
            CHECK(Decode(bad, v) == Read::Wrong);
        // From a later version: another kind of code, a value this one doesn't have, and a setting it doesn't have.
        const auto code = [](std::initializer_list<uint8_t> letters) {
            std::vector<uint8_t> l(letters);
            const uint32_t sum = PresetCode::impl::Sum(l.data(), (unsigned)l.size());
            for (int i = 2; i >= 0; --i) l.push_back(sum >> 5 * i & 31);
            std::string t;
            for (uint8_t x : l) t += PresetCode::impl::kLetters[x];
            return t;
        };
        CHECK(Decode(code({1}).c_str(), v) == Read::Ok && Decode(code({2}).c_str(), v) == Read::Newer && Decode(code({1, 0b11110}).c_str(), v) == Read::Newer);
        CHECK(Decode(code({1, 0, 0, 0, 0, 0, 0, 0, 0, 0}).c_str(), v) == Read::Ok && Decode(code({1, 0, 0, 0, 0, 0, 0, 0, 0, 1}).c_str(), v) == Read::Newer);
    }
    for (const char* n : {"My Race", "a", "v1.0 (final) #2", "con man", "common", "lpt", "Rennen f\xc3\xbcr alle"}) CHECK(FileNameOk(n));
    for (const char* n : {"", " a", "a ", "a.", ".a", "a/b", "a\\b", "a:b", "a*b", "a?b", "a\"b", "a<b", "a>b", "a|b", "CON", "nul.x", "Com1", "a\nb",
                          "1234567890123456789012345678901234567890123456789012345678901"})
        CHECK(!FileNameOk(n));
    // The files, on a make-believe SD card that doesn't tell capitals from small letters.
    {
        Disk disk;
        PresetFiles<Disk> files(disk);
        auto change = [&](PresetChange::Kind k, const char* n, const char* was, const Values& v) {
            PresetChange c;
            c.kind = k;
            strcpy(c.name, n);
            strcpy(c.before, was);
            c.values = v;
            return files.Follow(c);
        };
        files.Load(pl);
        CHECK(!pl.count && !pl.hasLast);
        // The one file of before is taken apart, once, and kept.
        const char* o = "# x\n[*last used*]\nchests=2\nprogression=1\n\n[test]\nchests=1\n[What? Me/You.]\nchests=2\n[Test]\nchests=0\n";
        disk.f[Disk::Key(kOldPresetPath)] = o;
        disk.full = true;
        files.Load(pl);
        CHECK(!pl.count && disk.f.count(Disk::Key(kOldPresetPath)));
        disk.full = false;
        files.Load(pl);
        CHECK(pl.count == 2 && !strcmp(pl.items[0].name, "test") && !strcmp(pl.items[1].name, "What_ Me_You") && pl.items[0].values[Id::Chests] == 1 &&
              pl.items[1].values[Id::Chests] == 2 && pl.hasLast && pl.last[Id::Chests] == 2 && pl.last[Id::Progression] == Val::FromAll);
        CHECK(!disk.f.count(Disk::Key(kOldPresetPath)) && disk.f["sd:/botw randomizer/presets (old).txt"] == o);
        Values v = DefaultValues();
        v[Id::Hearts] = 1;
        CHECK(change(PresetChange::Delete, "test", "", v) && change(PresetChange::Save, "Alpha", "", v) &&
              change(PresetChange::Rename, "zeta", "What_ Me_You", v) && change(PresetChange::Rename, "Zeta", "zeta", v) &&
              !change(PresetChange::Rename, "Alpha", "Zeta", v) && !change(PresetChange::Rename, "x", "none", v) &&
              !change(PresetChange::Rename, "X", "x", v) &&
              change(PresetChange::LastUsed, "", "", v));
        files.Load(pl);
        CHECK(pl.count == 2 && !strcmp(pl.items[0].name, "Alpha") && !strcmp(pl.items[1].name, "Zeta") && !memcmp(&pl.items[0].values, &v, sizeof v) &&
              !memcmp(&pl.last, &v, sizeof v) && pl.items[1].values[Id::Chests] == 2);
        disk.full = true;
        CHECK(!change(PresetChange::Rename, "ZETA", "Zeta", v) && !change(PresetChange::Rename, "Beta", "Zeta", v));
        disk.full = false;
        files.Load(pl2);
        CHECK(pl2.count == 2 && !strcmp(pl2.items[1].name, "Zeta"));
        // An old file again, with names that are there: they stay as they are, and so does the backup.
        disk.f[Disk::Key(kOldPresetPath)] = "[ALPHA]\nchests=2\n[new]\nchests=2\n";
        files.Load(pl);
        CHECK(pl.count == 3 && !strcmp(pl.items[0].name, "Alpha") && pl.items[0].values[Id::Chests] == 1 &&
              disk.f["sd:/botw randomizer/presets (old).txt"] == o && disk.f.count("sd:/botw randomizer/presets (old 2).txt"));
        // What others put there: other files, names too long, more than there is room for.
        const std::string dir = std::string(kPresetFolder) + "/";
        for (const char* n : {"readme.md", ".txt", "x.TXT", "long long long long long long long long long long long long long long.txt"})
            disk.Write((dir + n).c_str(), "chests=2", 8);
        files.Load(pl);
        CHECK(pl.count == 4 && !strcmp(pl.items[2].name, "x") && pl.items[2].values[Id::Chests] == 2);
        for (int i = 0; i < 100; i++) {
            char n[20];
            sprintf(n, "p%d.txt", i);
            disk.Write((dir + n).c_str(), "", 0);
        }
        files.Load(pl);
        CHECK(pl.count == kMaxPresets);
        for (unsigned i = 1; i < pl.count; i++) CHECK(CompareNames(pl.items[i - 1].name, pl.items[i].name) < 0);
    }
    {
        const char* o =
            "[Old]\nlink_abilities=1\nwin_champions=1\n[New]\nlocked_abilities=1048571\nwin_conditions=15\n[Junk]\nlocked_abilities=99999999999\nwin_"
            "conditions=-4\n";
        static PresetList q;
        ReadOldPresets(o, strlen(o), q);
        CHECK(q.count == 3);
        CHECK(q.items[0].values[Id::LinkAbilities] == 0x7FFB && q.items[0].values[Id::WinConditions] == 2 &&
              q.items[1].values[Id::LinkAbilities] == Val::AbilitiesAll && q.items[1].values[Id::WinConditions] == 15 &&
              q.items[2].values[Id::WinConditions] == 0);
    }
    // the user's kind of preset file from 0.8.1
    {
        const char* o =
            "[*last "
            "used*]\nchests=1\nold_man=1\nmonks=1\nloose_items=2\nwild_items=3\nenemies=2\nparaglider=1\ncutscenes=1\nskip_forbidden=1\ntext_speed=3\n\n[test]"
            "\nchests=1\nparaglider=0\nmonks=0\nenemies=0\ncutscenes=1\n";
        ReadOldPresets(o, strlen(o), pl2);
        CHECK(pl2.hasLast && pl2.count == 1);
        const Values& l = pl2.last;
        const Values& t = pl2.items[0].values;
        CHECK(l[Id::Progression] == Val::FromAll && l[Id::World] == 2 && l[Id::EnemySpawns] == 4 && l[Id::OldMan] == 1 && l[Id::Cutscenes] == 2 &&
              l[Id::InstantText] == 1);
        CHECK(t[Id::Progression] == 0 && t[Id::World] == 0 && t[Id::EnemySpawns] == 0 && t[Id::OldMan] == 3 && t[Id::Cutscenes] == 1 &&
              t[Id::InstantText] == 0);
    }
    // Mystery: the seed rolls, always the same, the words don't tell, and every world can be won.
    {
        unsigned same[kSettingCount] = {};
        for (int i = part; i < 400; i += parts) {
            Values v = DefaultValues();
            v[Id::Mystery] = 1;
            v[Id::Permadeath] = i & 1;
            const std::string seed = std::to_string(i);
            const Phrase words = RaceCode(v, SeedFromText(seed.c_str()));
            BuildRun(a, v, seed.c_str());
            BuildRun(b, v, seed.c_str());
            CHECK(!memcmp(&a.values, &b.values, sizeof a.values) && !memcmp(&a.placement, &b.placement, sizeof a.placement));
            CHECK(!strcmp(RaceCode(a.values, a.seed).s, words.s) && a.values[Id::Permadeath] == (i & 1) && a.values[Id::Dlc] == v[Id::Dlc]);
            CHECK(!(Play(a) & 1u << 31) && !(Play(a) & a.values[Id::LinkAbilities]) && a.values[Id::AbilityStart] == Val::StartSimple);
            for (unsigned s = 0; s < kSettingCount; ++s) {
                CHECK(ClampValue(s, a.values.v[s]) == a.values.v[s] && (kSettings[s].flags || a.values.v[s] <= Top(kSettings[s])));
            }
            Values edit = v, back;                         // what was chosen under it is neither in the words nor in the code
            edit[Id::EnemySpawns] = 0;
            edit[Id::WinConditions] = 7;
            CHECK(!strcmp(RaceCode(edit, a.seed).s, words.s) && !strcmp(PresetCode::Write(edit).s, PresetCode::Write(v).s));
            CHECK(PresetCode::Decode(PresetCode::Write(v).s, back) == PresetCode::Read::Ok && back[Id::Mystery] == 1);
        }
        for (unsigned i = 0; i < 1000; ++i)
            for (unsigned s = 0; s < kSettingCount; ++s) same[s] += IsRolled(s) && RollSetting((Id)s, Mix64(i)) == kSettings[s].def;
        for (Id id : {Id::Chests, Id::Progression, Id::World, Id::EnemySpawns, Id::ShrineEntrances, Id::LinkAbilities, Id::WinConditions, Id::RunLength,
                      Id::NeededRegions, Id::RandomStats, Id::MasterSword, Id::FoodEffects, Id::ArmorEffects})
            CHECK(same[(unsigned)id] > 50 && same[(unsigned)id] < 950);
        Values off = DefaultValues();
        BuildRun(a, off, "1");
        CHECK(a.values[Id::EnemySpawns] == off[Id::EnemySpawns] && a.values[Id::RunLength] == Val::LengthNormal);
    }
    // Food and armor: every effect is still there as often as before, and an ingredient without room for a time gets one that needs none.
    {
        using namespace Effects;
        Values v = DefaultValues();
        const Effects::Table none = Effects::Build(v, 7);
        v[Id::FoodEffects] = v[Id::ArmorEffects] = 1;
        unsigned moved = 0;
        for (uint64_t seed = 0; seed < 3000; ++seed) {
            const Effects::Table t = Effects::Build(v, Mix64(seed)), again = Effects::Build(v, Mix64(seed));
            bool food[kFoodCount] = {}, piece[kPieceCount] = {};
            CHECK(!memcmp(&t, &again, sizeof t));
            for (unsigned i = 0; i < kFoodCount; ++i) {
                CHECK(t.food[i] < kFoodCount && !food[t.food[i]] && (kFoods[i].time || !NeedsTime(kFoods[t.food[i]].effect)));
                food[t.food[i]] = true;
                moved += kFoods[t.food[i]].effect != kFoods[i].effect;
            }
            for (unsigned i = 0; i < kPieceCount; ++i) { CHECK(t.piece[i] < kPieceCount && !piece[t.piece[i]]); piece[t.piece[i]] = true; }
        }
        CHECK(moved > 3000 * kFoodCount * 7 / 10);
        for (unsigned i = 0; i < kFoodCount; ++i) CHECK(none.food[i] == i && (!NeedsTime(kFoods[i].effect) || kFoods[i].time));
        for (unsigned i = 0; i < kPieceCount; ++i) CHECK(none.piece[i] == i && PieceOf(kPieces[i].name) == (int)i);
        for (unsigned i = 0; i < kWornCount; ++i) CHECK(PieceOf(kWorn[i].name) == kWorn[i].piece);
        CHECK(PieceOf("Armor_001_Head") == -1 && PieceOf("Weapon_Sword_001") == -1 && PieceOf(nullptr) == -1 && PieceOf("Armor_999") == -1);
    }
    // keywords
    Values v = DefaultValues();
    for (unsigned s = 0; s < kSectionCount; s++) printf("%-22s %s\n", kSections[s].title, SectionKeywords(v, s).s);
    printf("race %s | %s\n", RaceCode(v, 1).s, RaceCode(v, 2).s);
    for (unsigned i = 0; i < kSettingCount; i++) {
        if (kSettings[i].section == Section::Hidden) continue;
        Values w = DefaultValues();
        w.v[i] = w.v[i] == kSettings[i].min ? Top(kSettings[i]) : kSettings[i].min;
        bool rel = IsRelevant(v, i);
        unsigned sec = (unsigned)kSettings[i].section;
        bool diff = strcmp(SectionKeywords(v, sec).s, SectionKeywords(w, sec).s) != 0;
        if (diff != (rel && sec < kSectionCount)) printf("  %s: relevant %d, words differ %d\n", kSettings[i].key, rel, diff);
        CHECK(diff == (rel && sec < kSectionCount));
    }
    {
        const char* d = "12/25/2026 03:17";
        auto is = [&](const char* seed, unsigned most, const char* want) {
            auto s = SlotSeed::Line(d, 16, seed, most);
            if (strcmp(s.s, want)) printf("  slot '%s', not '%s'\n", s.s, want);
            CHECK(!strcmp(s.s, want));
        };
        is("295234445", 95, "12/25/2026 03:17  Seed 295234445");
        is("295234445", 30, "12/25/2026 03:17  295234445");
        is("1234567", 30, "12/25/2026 03:17  Seed 1234567");
        is("a seed of 18 chars", 30, "12/25/2026  a seed of 18 chars");
        is("295234445 - Game Over", 30, "295234445 - Game Over");
    }
    printf("fails %d\n", g_Fails);
    return g_Fails != 0;
}
