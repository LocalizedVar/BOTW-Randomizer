#pragma once
// Turns an item Link is about to receive into the one the run says, by changing
// its name. Everything after that (Link holding it up, the text box, the
// inventory, "first time" flags) goes by the name.
//
//   Chests   uking::act::triggerGetAnotherItemDemo(chest, item name, ...):
//            a chest whose item is a spirit orb, a
//            vessel, an ability or an item of our own holds a stand-in (chests.hpp).
//   Beasts   uking::act::triggerGetItemDemo(item, ...):
//            the heart container a Divine Beast's boss leaves. It stays a heart
//            container until touched, so its map links still set the "taken"
//            flags the story looks at.
//
// The second calls the game's private "start the event" (startGetItemEvent),
// because the public function would hand over most items without one.
#include <cstdint>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "common.hpp"
#include "game_places.hpp"
#include "chests.hpp"
#include "chest_places.hpp"

namespace Rando::Pickups {

#if CONSOLE_BUILD

namespace impl {

using namespace Chests::impl;

// An actor's name is a sead::FixedSafeString<64>: a SafeString, size, buffer.
inline bool Rename(uintptr_t actor, const char* name) {
    const uintptr_t text = actor + game::in::actor::name, size = text + 2 * GameCalls::kPointer, buffer = size + 4;
    if (reinterpret_cast<uintptr_t>(TextOf(text)) != buffer || *reinterpret_cast<const int32_t*>(size) != 64 || Len(name) >= 64) {
        base::Log("Pickup: unexpected actor name layout - left alone");
        return false;
    }
    char* d = reinterpret_cast<char*>(buffer);
    base::Log("Pickup: %s becomes %s", d, name);
    while ((*d++ = *name++)) {}
    return true;
}
inline bool Named(uintptr_t actor, const char* name) {
    const char* n = TextOf(actor + game::in::actor::name);
    return n && Eq(n, name);
}

// item: the NAME of what the chest holds, a const sead::SafeString& (the
// function reads its text at +8 and hands it to the event), not an actor.
// fits: there is room for it. If not, the item goes back in the chest.
inline base::Hook<void(uintptr_t chest, const PlainSafeString* item, bool fits, bool c, void* d)> ChestItemHook;
inline void OnChestItem(uintptr_t chest, const PlainSafeString* item, bool fits, bool c, void* d) {
    const Run& run = CurrentRun();
    PlainSafeString now;
    if (run.active && fits && Plausible(chest) && Plausible(reinterpret_cast<uintptr_t>(item)) && item->top && Eq(item->top, kStandIn)) {
        const int i = FindChest(ActorHash(chest));
        if (i >= 0 && NeedsStandIn(run.placement.item[i])) {
            now = MakeString(kItemNames[run.placement.item[i]]);
            base::Log("Pickup: chest %u gives %s", kChests[i].hash, now.top);
            item = &now;
        } else {
            base::Log("Pickup: stand-in from an unknown chest %u", ActorHash(chest));
        }
    }
    ChestItemHook.original(chest, item, fits, c, d);
}

// The game's startGetItemEvent, or what it does where it is a part of its caller (1.0.0 0x6a50f0).
inline void StartGetItem(uintptr_t events, uintptr_t item, bool b) {
    if (game::Has(game::startGetItemEvent)) { base::Call<void(uintptr_t, bool)>(game::startGetItemEvent)(item, b); return; }
    alignas(16) uint8_t meta[0x200] = {};
    base::Call<void(void*)>(game::EventMetadata_construct)(meta);
    base::Call<void(void*, uintptr_t, bool, bool, void*)>(game::EventMetadata_setGetItem)(meta, item, true, b, nullptr);
    base::Call<bool(uintptr_t, void*, uintptr_t, void*)>(game::EventMgr_start)(events, meta, item, nullptr);
    base::Call<void(void*, int)>(game::EventMetadata_destruct)(meta, 0);
}
// Version 1.6.0 starts the event in there itself, once it knows that this item has one (inlined.hpp).
inline bool g_HasEvent = false;
inline void OnHeartEvent(base::Registers& r) { if (g_HasEvent) r.w(8, r.w(8) & ~1u); }
inline base::Hook<bool(uintptr_t item, bool b, bool c)> ItemHook;
inline bool OnItem(uintptr_t item, bool b, bool c) {
    const Run& run = CurrentRun();
    if (run.active && Plausible(item) && Named(item, "Obj_HeartUtuwa_A_01")) {
        const uint32_t hash = ActorHash(item);
        for (const auto& h : ChestPlaces::kHearts) {
            if (h.hash != hash) continue;
            const uint16_t now = run.placement.spot[kFirstHeart + h.beast];
            if (now >= kItemCount || now == kHeartItem) break;
            // The game's own check: no event while another is running.
            const uintptr_t events = *reinterpret_cast<const uintptr_t*>(base::At(game::var_EventMgr));
            if (!Plausible(events) || *reinterpret_cast<const uint8_t*>(events + game::in::eventMgr::running)) return false;
            if (!Rename(item, kItemNames[now])) break;
            if (!game::Has(game::startGetItemEvent) && !game::Has(game::EventMetadata_setGetItem)) {
                g_HasEvent = true;
                const bool did = ItemHook.original(item, b, c);
                g_HasEvent = false;
                return did;
            }
            StartGetItem(events, item, b);
            return true;
        }
    }
    return ItemHook.original(item, b, c);
}

}  // namespace impl

inline void Init() {
    impl::ChestItemHook.Set(game::act_triggerGetAnotherItemDemo, impl::OnChestItem);
    impl::ItemHook.Set(game::act_triggerGetItemDemo, impl::OnItem);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::Pickups
