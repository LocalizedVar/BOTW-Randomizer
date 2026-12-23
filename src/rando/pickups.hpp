#pragma once
// Turns an item Link is about to receive into the one the run says, by changing
// its name. Everything after that (Link holding it up, the text box, the
// inventory, "first time" flags) goes by the name.
//
//   Chests   uking::act::triggerGetAnotherItemDemo(chest, item name, ...) (1.5.0
//            0x73b7b4, 1.9.0 0xbe1e30): a chest whose item is a spirit orb, a
//            vessel, an ability or an item of our own holds a stand-in (chests.hpp).
//   Beasts   uking::act::triggerGetItemDemo(item, ...) (0x73b870 / 0xbe1ee0):
//            the heart container a Divine Beast's boss leaves. It stays a heart
//            container until touched, so its map links still set the "taken"
//            flags the story looks at.
//
// 1.9.0 only: the second calls the game's private "start the event" (0xbe1db0),
// because the public function would hand over most items without one.
#include <cstdint>
#include <wiixlaunch.hpp>
#include "chests.hpp"
#include "chest_places.hpp"

namespace WiiXLaunch::BotW::Rando::Pickups {

#if WIIXL_SWITCH

namespace impl {

using namespace Chests::impl;

// An actor's name is a sead::FixedSafeString<64> at +8: vtable, text, size, buffer.
inline bool Rename(uintptr_t actor, const char* name) {
    const uintptr_t buffer = actor + 0x1c;
    if (*reinterpret_cast<const uintptr_t*>(actor + 0x10) != buffer || *reinterpret_cast<const int32_t*>(actor + 0x18) != 64 || Len(name) >= 64) {
        WIIXL_LOG("Pickup: unexpected actor name layout - left alone");
        return false;
    }
    char* d = reinterpret_cast<char*>(buffer);
    WIIXL_LOG("Pickup: %s becomes %s", d, name);
    while ((*d++ = *name++)) {}
    return true;
}
inline bool Named(uintptr_t actor, const char* name) {
    const char* n = *reinterpret_cast<const char* const*>(actor + 0x10);
    return n && Eq(n, name);
}

WIIXL_HOOK_DEFINE_TRAMPOLINE(ChestItemHook) {
    // item: the NAME of what the chest holds, a const sead::SafeString& (the
    // function reads its text at +8 and hands it to the event), not an actor.
    // fits: there is room for it. If not, the item goes back in the chest.
    static void Callback(uintptr_t chest, const PlainSafeString* item, bool fits, bool c, void* d) {
        const Run& run = CurrentRun();
        PlainSafeString now;
        if (run.active && fits && Plausible(chest) && Plausible(reinterpret_cast<uintptr_t>(item)) && item->top && Eq(item->top, kStandIn)) {
            const int i = FindChest(HashOf(chest));
            if (i >= 0 && NeedsStandIn(run.placement.item[i]) && MakeString(now, kItemNames[run.placement.item[i]])) {
                WIIXL_LOG("Pickup: chest %u gives %s", kChests[i].hash, now.top);
                item = &now;
            } else {
                WIIXL_LOG("Pickup: stand-in from an unknown chest %u", HashOf(chest));
            }
        }
        Orig(chest, item, fits, c, d);
    }
};

WIIXL_HOOK_DEFINE_TRAMPOLINE(ItemHook) {
    static bool Callback(uintptr_t item, bool b, bool c) {
        const Run& run = CurrentRun();
        if (run.active && Plausible(item) && Named(item, "Obj_HeartUtuwa_A_01")) {
            const uint32_t hash = HashOf(item);
            for (const auto& h : ChestPlaces::kHearts) {
                if (h.hash != hash) continue;
                const uint16_t now = run.placement.spot[kFirstHeart + h.beast];
                if (now >= kItemCount || now == kHeartItem) break;
                // The game's own check: no event while another is running.
                const uintptr_t events = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x1e3a638));
                if (!Plausible(events) || *reinterpret_cast<const uint8_t*>(events + 0x1d128)) return false;
                if (!Rename(item, kItemNames[now])) break;
                reinterpret_cast<void (*)(uintptr_t, bool)>(WiiXLaunch::ResolveTargetRaw(0xbe1db0))(item, b);
                return true;
            }
        }
        return Orig(item, b, c);
    }
};

}  // namespace impl

inline void Init() {
    impl::ChestItemHook::Install(0x0073b7b4, 0);
    const char* build = WiiXLaunch::GameVersion::Name();
    if (build && Eq(build, "1.9.0")) impl::ItemHook::Install(0x0073b870, 0);
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::Pickups
