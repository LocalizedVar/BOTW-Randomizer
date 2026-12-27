#pragma once
// What the shops sell, and for how much. No game access here: shop_hooks.hpp puts it in the game.
//
// Every good of shop_table.hpp becomes another one: ores, food, monster parts, arrows, and in shops
// that are a list, now and then a weapon. Clothes trade places with clothes, those on mannequins only
// among themselves (the game has one mannequin per piece). What the story needs isn't in the table.
// Nobody sells the same thing twice, but for a mannequin; what is used for cooking and grows nowhere
// (staple) is always sold somewhere.
//
// A thing costs the same wherever it is sold: half to two and a half times of what it did, and
// always more than what Link gets for it.
//
// Worked out from the seed, like the enemies: the same for all of a run, whatever comes first.
#include <cstdint>
#include "common.hpp"
#include "enemies.hpp"
#include "run_state.hpp"
#include "shop_table.hpp"

namespace Rando::Shops {

using namespace ShopTable;

inline constexpr uint16_t kNone = 0xFFFF;
struct Stock { uint16_t ware[kGoodCount]; };             // an index in kWares, kNone: what always was there

inline bool On(const Values& v) { return v[Id::Shops] == Val::ShopsRandom; }
inline int FindWare(const char* actor) {
    for (unsigned i = 0; i < kWareCount; ++i) if (Eq(kWares[i].actor, actor)) return static_cast<int>(i);
    return -1;
}
inline int FindSeller(const char* actor) {
    for (unsigned i = 0; i < kSellerCount; ++i) if (Eq(kSellers[i].actor, actor)) return static_cast<int>(i);
    for (const Alias& a : kAliases) if (Eq(a.actor, actor)) return a.seller;
    return -1;
}
inline int FindObject(uint32_t hash) {                   // -> its good
    const int at = FindHash(kObjects, kObjectCount, hash);
    return at < 0 ? -1 : kObjects[at].good;
}

// One caller at a time (Prepare).
inline void Fill(uint64_t seed, Stock& out) {
    for (uint16_t& w : out.ware) w = kNone;
    SplitMix64 rng = Stream(seed, "shops");
    auto shuffle = [&](uint16_t* list, unsigned n) {
        for (unsigned i = n; i-- > 1;) { const unsigned j = rng.Below(i + 1); const uint16_t t = list[i]; list[i] = list[j]; list[j] = t; }
    };
    auto has = [&](unsigned good, uint16_t ware) {       // does its seller have that already?
        for (unsigned g = 0; g < kGoodCount; ++g) if (kGoods[g].seller == kGoods[good].seller && out.ware[g] == ware) return true;
        return false;
    };
    // Near Death Mountain wood burns, food roasts and bombs go off.
    auto fits = [&](unsigned good, const Ware& w) {
        return !kGoods[good].hot || StartsWith(w.item, "Item_Ore_") || StartsWith(w.item, "Obj_FireArrow") || StartsWith(w.item, "Obj_IceArrow");
    };
    static uint16_t s_Good[kGoodCount], s_Ware[kGoodCount];
    for (unsigned k = kHead; k < kKindCount; ++k) {
        unsigned n = 0;
        for (unsigned g = 0; g < kGoodCount; ++g)
            if (kGoods[g].kind == k) {
                s_Good[n] = static_cast<uint16_t>(g);
                s_Ware[n++] = static_cast<uint16_t>(FindWare(kGoods[g].was));
            }
        shuffle(s_Ware, n);
        for (unsigned i = 0; i < n; ++i) out.ware[s_Good[i]] = s_Ware[i];
    }
    unsigned n = 0;
    for (unsigned g = 0; g < kGoodCount; ++g) if (kGoods[g].kind == kStuff && !kGoods[g].hot) s_Good[n++] = static_cast<uint16_t>(g);
    shuffle(s_Good, n);
    n = 0;
    for (unsigned w = 0; w < kWareCount; ++w) if (kWares[w].staple) out.ware[s_Good[n++]] = static_cast<uint16_t>(w);
    for (unsigned g = 0; g < kGoodCount; ++g) {
        if (out.ware[g] != kNone) continue;
        const unsigned r = rng.Below(100);
        const Kind kind = r < 25 ? kArrow : r < 40 && kGoods[g].few && !kGoods[g].hot ? kWeapon : kStuff;
        unsigned all = 0;
        auto ok = [&](unsigned w) { return kWares[w].kind == kind && fits(g, kWares[w]) && !has(g, static_cast<uint16_t>(w)); };
        for (unsigned w = 0; w < kWareCount; ++w) all += ok(w);
        unsigned pick = rng.Below(all);
        for (unsigned w = 0; w < kWareCount; ++w) if (ok(w) && pick-- == 0) { out.ware[g] = static_cast<uint16_t>(w); break; }
    }
}

// What a thing costs, in rupees or in Kilton's mon; `was`: in the original game, 0: nobody sells it.
inline int Price(uint64_t seed, const Ware& w, bool mon) {
    SplitMix64 rng = Enemies::Roll(seed, mon ? "shops/mon" : "shops/price", Fnv32(w.item));
    const int percent = 50 + static_cast<int>(rng.Below(201)), other = 20 + static_cast<int>(rng.Below(581));
    if (mon) {
        const int p = (w.mon ? w.mon : w.buy ? w.buy / 4 + 5 : other / 4) * percent / 100;
        return p < 5 ? 5 : p > 999 ? 999 : p;
    }
    int p = w.buy ? w.buy * percent / 100 : other;
    if (p <= w.sell) p = w.sell + 1 + w.sell / 5;
    if (p >= 200) p = (p + 9) / 10 * 10; else if (p >= 50) p = (p + 4) / 5 * 5;
    return p < 2 ? 2 : p;
}
// By the name of what Link gets, or of what stands on the counter. 0: not ours, it costs what it always did.
inline int Price(const Values& v, uint64_t seed, const char* name, bool mon) {
    if (!On(v)) return 0;
    for (const Ware& w : kWares) if (Eq(w.item, name) || Eq(w.actor, name)) return Price(seed, w, mon);
    return 0;
}

// The stock of a run. Any thread may ask: maps load on several, and the spoiler log is written on another. So each gets a copy, made under one lock.
inline Stock Prepare(uint64_t seed) {
    const OneAtATime<Stock> lock;
    static Stock s_Stock;
    static uint64_t s_Seed = 0;
    static bool s_Known = false;
    if (!s_Known || s_Seed != seed) { Fill(seed, s_Stock); s_Seed = seed; s_Known = true; }
    return s_Stock;
}
// What `seller` has instead of `was` in a list, and the other way round; -1: neither is ours.
inline int Instead(const Stock& s, unsigned seller, const char* was) {
    for (unsigned g = 0; g < kGoodCount; ++g) if (kGoods[g].seller == seller && !kGoods[g].counter && Eq(kGoods[g].was, was)) return s.ware[g];
    return -1;
}
inline const char* Was(const Stock& s, unsigned seller, const char* now) {
    for (unsigned g = 0; g < kGoodCount; ++g) if (kGoods[g].seller == seller && !kGoods[g].counter && Eq(kWares[s.ware[g]].actor, now)) return kGoods[g].was;
    return nullptr;
}

}  // namespace Rando::Shops
