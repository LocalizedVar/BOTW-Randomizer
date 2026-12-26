#pragma once
// Puts shops.hpp in the game.
//
// COUNTERS. Every good is an object of the map. It becomes another one as it is made, like the items
// that lie around (enemy_hooks.hpp OnScaleActor). Link's hand on it is a message to the seller
// (NPCClerkRoot::handleMessage_, 1.9.0 0x98d814), who counts how many of the kind are left among
// the objects linked to him (0x1210890): by their names on the map, which get swapped, too
// (PreActor::getUnitConfigName 0x10a4c78, only while he counts).
//
// LISTS. The game makes the list of a talk shop from the seller's .bshop (0xd51008): what is still
// there, from flags called "<seller>_<item>", and what it costs. When it is done, the names and prices
// become ours. When something was bought it writes the flags (0xd51ae4), by the names in the list:
// for that moment they are the old ones again. Entries, 0x48 bytes each: a FixedSafeString<32>
// (text at +0x14), +0x38 price, +0x3c how many are left, +0x40 how many there were.
//
// PRICES. InfoData's buying price by name (0x108d040), Kilton's (0x108d4e4), and the one of what
// stands on a counter (0xe77cd0), which the game reads from the object's own data.
#include <atomic>
#include <cstdint>
#include "../base/game_module.hpp"
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#include "enemy_hooks.hpp"
#include "shops.hpp"
#include "tracker_host.hpp"

namespace Rando::ShopHooks {

#if SWITCH_BUILD

namespace impl {

using namespace Chests::impl;

inline bool Active() { const Run& r = CurrentRun(); return r.active && Shops::On(r.values); }
struct Lock {                                            // maps load on several threads
    static inline bool s_Held = false;
    Lock() { while (__atomic_test_and_set(&s_Held, __ATOMIC_ACQUIRE)) {} }
    ~Lock() { __atomic_clear(&s_Held, __ATOMIC_RELEASE); }
};
// What stands at that place of a counter now, null: not ours. The names are constants.
inline const char* OnCounter(uint32_t hash) {
    const int good = hash && Active() ? Shops::FindObject(hash) : -1;
    if (good < 0) return nullptr;
    Lock lock;
    return Shops::kWares[Shops::Prepare(CurrentRun().seed).ware[good]].actor;
}

inline std::atomic<int> g_Counting{0};
inline base::Hook<const char*(uintptr_t preActor)> UnitNameHook;
inline const char* OnUnitName(uintptr_t preActor) {
    if (g_Counting.load(std::memory_order_relaxed) > 0)
        if (const char* now = OnCounter(EnemyHooks::impl::ReadHash(preActor + game::in->mapObject.data))) return now;
    return UnitNameHook.original(preActor);
}
inline base::Hook<int(uintptr_t clerk, uintptr_t good, int* all, bool near)> CountHook;
inline int OnCount(uintptr_t clerk, uintptr_t good, int* all, bool near) {
    g_Counting.fetch_add(1);
    const int n = CountHook.original(clerk, good, all, near);
    g_Counting.fetch_sub(1);
    static unsigned s_Logged = 0;
    if (Active() && s_Logged++ < 40) base::Log("Shops: %d of them on the counter", n);
    return n;
}

inline base::Hook<int(uintptr_t info, const char* name)> PriceHook;
inline int OnPrice(uintptr_t info, const char* name) {
    const Run& r = CurrentRun();
    const int p = r.active && name ? Shops::Price(r.values, r.seed, name, false) : 0;
    return p ? p : PriceHook.original(info, name);
}
inline base::Hook<int(uintptr_t info, const char* name)> MonHook;
inline int OnMon(uintptr_t info, const char* name) {
    const Run& r = CurrentRun();
    const int p = r.active && name ? Shops::Price(r.values, r.seed, name, true) : 0;
    return p ? p : MonHook.original(info, name);
}
// Of the thing on the counter that is looked at. 0: what the game says.
inline int PriceOnCounter(uintptr_t accessor) {
    __atomic_store_n(&Tracker::impl::g_PriceShown, PosHud::impl::g_TickSeq, __ATOMIC_RELAXED);
    const uintptr_t actor = Active() && Plausible(accessor) ? *reinterpret_cast<const uintptr_t*>(accessor + game::in->ai.actor) : 0;
    const char* name = Plausible(actor) ? *reinterpret_cast<const char* const*>(actor + game::in->actor.name + 8) : nullptr;
    const Run& r = CurrentRun();
    return name ? Shops::Price(r.values, r.seed, name, false) : 0;
}
inline base::Hook<int(uintptr_t accessor)> CounterPriceHook;
inline int OnCounterPrice(uintptr_t accessor) {
    const int p = PriceOnCounter(accessor);
    return p ? p : CounterPriceHook.original(accessor);
}

// Every name of a list, there (new) or back. fill: prices, too.
inline void Swap(uintptr_t list, const PlainSafeString* seller, bool there, bool mon) {
    const int who = Active() && seller && seller->top ? Shops::FindSeller(seller->top) : -1;
    const uintptr_t entries = who >= 0 && Plausible(list) ? *reinterpret_cast<const uintptr_t*>(list + game::in->shopList.entries) : 0;
    if (!Plausible(entries)) return;
    const Run& r = CurrentRun();
    Lock lock;
    const Shops::Stock& stock = Shops::Prepare(r.seed);
    const uint32_t n = *reinterpret_cast<const uint32_t*>(list + game::in->shopList.count);
    for (uint32_t i = 0; i < n && i < 64; ++i) {
        const uintptr_t e = entries + game::in->shopList.entry * i;
        const char* name = *reinterpret_cast<const char* const*>(e + 8);
        if (!name) continue;
        const int ware = there ? Shops::Instead(stock, static_cast<unsigned>(who), name) : -1;
        const char* now = there ? ware >= 0 ? Shops::kWares[ware].actor : nullptr : Shops::Was(stock, static_cast<unsigned>(who), name);
        if (!now) continue;
        static unsigned s_Logged = 0;
        if (there && s_Logged++ < 120) base::Log("Shops: %s has %s for %s", seller->top, now, name);
        Assign(e, now);
        if (there) *reinterpret_cast<int32_t*>(e + game::in->shopList.entryPrice) = Shops::Price(r.seed, Shops::kWares[ware], mon);
    }
}
inline base::Hook<uint64_t(uintptr_t list, uintptr_t data, const PlainSafeString* seller, const PlainSafeString* table, bool mon)> FillHook;
inline uint64_t OnFill(uintptr_t list, uintptr_t data, const PlainSafeString* seller, const PlainSafeString* table, bool mon) {
    const uint64_t r = FillHook.original(list, data, seller, table, mon);
    Swap(list, seller, true, mon);
    __atomic_store_n(&Tracker::impl::g_PriceShown, PosHud::impl::g_TickSeq, __ATOMIC_RELAXED);
    return r;
}
inline base::Hook<uint64_t(uintptr_t list, const PlainSafeString* seller)> KeepHook;
inline uint64_t OnKeep(uintptr_t list, const PlainSafeString* seller) {
    Swap(list, seller, false, false);
    const uint64_t r = KeepHook.original(list, seller);
    Swap(list, seller, true, seller && seller->top && Eq(seller->top, "Npc_MamonoShop"));
    return r;
}

}  // namespace impl

inline void Init() {
    EnemyHooks::impl::g_OnCounter = impl::OnCounter;
    impl::UnitNameHook.Set(game::at->PreActor_getUnitConfigName, impl::OnUnitName);
    impl::CountHook.Set(game::at->countGoodsForSale, impl::OnCount);
    impl::PriceHook.Set(game::at->getItemBuyingPrice, impl::OnPrice);
    impl::MonHook.Set(game::at->getMonsterShopBuyMamo, impl::OnMon);
    impl::CounterPriceHook.Set(game::at->getCounterPrice, impl::OnCounterPrice);
    impl::FillHook.Set(game::at->ShopList_fill, impl::OnFill);
    impl::KeepHook.Set(game::at->ShopList_saveStock, impl::OnKeep);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::ShopHooks
