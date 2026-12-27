// What the shops sell (rando/shops.hpp) on a PC.
#include <cstdio>
#include <cstring>
#include <atomic>
#include <set>
#include <thread>
#include <string>
#include "rando/shops.hpp"
using namespace Rando;
using namespace Rando::Shops;
static int g_Fails = 0;
#define CHECK(c)                                                            \
    do {                                                                    \
        if (!(c)) {                                                         \
            if (++g_Fails < 40) printf("FAIL line %d: %s\n", __LINE__, #c); \
        }                                                                   \
    } while (0)

int main() {
    // The table: sorted objects, sellers and goods that exist, nothing the story needs.
    for (unsigned i = 1; i < kObjectCount; ++i) CHECK(kObjects[i - 1].hash < kObjects[i].hash);
    std::set<unsigned> stands;
    for (const Object& o : kObjects) {
        CHECK(o.good < kGoodCount && kGoods[o.good].counter && FindObject(o.hash) == o.good);
        stands.insert(o.good);
    }
    CHECK(FindObject(0) == -1 && FindObject(~0u) == -1 && FindSeller("Npc_goron004") == -1 && FindSeller("Npc_oasis015") == -1);
    std::set<std::string> once;
    for (unsigned g = 0; g < kGoodCount; ++g) {
        const Good& a = kGoods[g];
        CHECK(a.seller < kSellerCount && a.counter == (stands.count(g) != 0) && once.insert(std::string(kSellers[a.seller].actor) + a.was).second);
        for (const char* n : {"Armor_011_", "Armor_053_", "Mannequin_005", "Mannequin_007"}) CHECK(!StartsWith(a.was, n));
    }
    for (const Ware& w : kWares) CHECK(w.buy || w.kind >= kHead || w.kind == kStuff);
    for (const Alias& a : kAliases) CHECK(FindSeller(a.actor) == a.seller);

    unsigned kinds[kKindCount] = {}, stays = 0;
    double sum = 0;
    int least = 1 << 30, dearest = 0;
    std::set<std::string> weapons;
    for (uint64_t seed = 0; seed < 400; ++seed) {
        const Stock s = Prepare(seed);
        static Stock again;
        Fill(seed, again);
        CHECK(!memcmp(&s, &again, sizeof s));
        bool sold[kWareCount] = {};
        for (unsigned g = 0; g < kGoodCount; ++g) {
            CHECK(s.ware[g] < kWareCount);
            if (s.ware[g] >= kWareCount) continue;
            const Ware& w = kWares[s.ware[g]];
            const Good& a = kGoods[g];
            sold[s.ware[g]] = true;
            ++kinds[w.kind];
            stays += Eq(w.actor, a.was);
            CHECK(a.kind == kStuff ? w.kind <= kWeapon : w.kind == a.kind);
            if (w.kind == kWeapon) {
                CHECK(a.few && !a.counter);
                weapons.insert(w.item);
            }
            CHECK(!Eq(w.item, "Weapon_Sword_070") && !Eq(w.item, "Weapon_Sword_502"));
            if (a.hot) CHECK(StartsWith(w.item, "Item_Ore_") || StartsWith(w.item, "Obj_FireArrow") || StartsWith(w.item, "Obj_IceArrow"));
            for (unsigned b = 0; b < g && w.kind < kOnHead; ++b)
                if (kGoods[b].seller == a.seller) CHECK(s.ware[b] != s.ware[g]);
            // The way there and back in a list: the flags of the save go by the old names.
            if (!a.counter) {
                CHECK(Instead(s, a.seller, a.was) == s.ware[g]);
                CHECK(Was(s, a.seller, w.actor) && Eq(Was(s, a.seller, w.actor), a.was));
            }
        }
        for (unsigned w = 0; w < kWareCount; ++w)
            if (kWares[w].staple || kWares[w].kind >= kHead) CHECK(sold[w]);
        for (const Ware& w : kWares) {
            const int p = Price(seed, w, false), mon = Price(seed, w, true);
            CHECK(p > w.sell && p >= 2 && p < 10000 && mon >= 5 && mon <= 999);
            if (w.buy > 20) {
                CHECK(p >= w.buy / 2 && p <= w.buy * 5 / 2 + 10);
                sum += double(p) / w.buy;
            }
            if (p < least) least = p;
            if (p > dearest) dearest = p;
        }
    }
    // Two threads that ask for a new seed at the same moment both get the right one.
    static Stock right[2];
    unsigned wrong = 0;
    for (uint64_t seed = 1000; seed < 1200; ++seed) {
        Stock got[2];
        std::atomic<int> ready{0};
        for (int i = 0; i < 2; ++i) Fill(seed + 5000 * i, right[i]);
        auto ask = [&](int i) {
            ++ready;
            while (ready < 2) {}
            got[i] = Prepare(seed + 5000 * i);
        };
        std::thread one(ask, 0), two(ask, 1);
        one.join();
        two.join();
        for (int i = 0; i < 2; ++i) wrong += memcmp(&got[i], &right[i], sizeof(Stock)) != 0;
    }
    CHECK(wrong == 0);
    Values v = DefaultValues();
    CHECK(On(v) && !On(VanillaValues()) && Price(v, 5, "Armor_011_Head", false) == 0 && Price(v, 5, "Item_Horse", false) == 0 &&
          Price(v, 5, "Mannequin_001_Head", false) == Price(v, 5, "Armor_001_Head", false));
    v[Id::Shops] = 0;
    CHECK(Price(v, 5, "Armor_001_Head", false) == 0);
    unsigned differ = 0;
    static Stock one = Prepare(1), two = Prepare(2);
    for (unsigned g = 0; g < kGoodCount; ++g) differ += one.ware[g] != two.ware[g];
    CHECK(differ > kGoodCount * 8 / 10);
    printf("shops: of %u goods %.0f stuff, %.0f arrows, %.0f weapons, %.1f as before; %u weapons seen; prices %d to %d, on average %.2f times\n", kGoodCount,
           kinds[0] / 400.0, kinds[1] / 400.0, kinds[2] / 400.0, stays / 400.0, (unsigned)weapons.size(), least, dearest, sum / 400 / kWareCount);
    printf("shop_test: %s (%d failed)\n", g_Fails ? "FAILED" : "ok", g_Fails);
    return g_Fails != 0;
}
