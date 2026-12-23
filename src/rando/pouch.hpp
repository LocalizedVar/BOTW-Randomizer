#pragma once
// Link's inventory (the game's PauseMenuDataMgr): what is in it, and putting things in it.
// Only on the game's own frame (OnTick), or where the game itself asks for his gear.
//
// Giving is what the monks, the Koroks and the Old Man do: their events end in an action
// that reads "TargetActorName" (1.9.0 0x650f0c) and calls giveItem (0xbe1630) with it. It
// adds hearts, stamina and rupees where they belong, and everything else to the inventory.
#include <cstdint>
#include "../base/game_module.hpp"
#include "../game/addresses.hpp"
#include "chests.hpp"

namespace Rando::Pouch {

#if SWITCH_BUILD

using Chests::impl::MakeString;
using Chests::impl::PlainSafeString;
using Chests::impl::Plausible;

inline uintptr_t Mgr() {                       // uking::ui::PauseMenuDataMgr
    const uintptr_t m = *reinterpret_cast<const uintptr_t*>(base::At(game::var_PauseMenuDataMgr));
    return Plausible(m) ? m : 0;
}

// The game can only say whether there are at least n.
inline int Count(const char* item) {
    PlainSafeString name;
    const uintptr_t pouch = Mgr(), fn = base::At(game::PauseMenuDataMgr_checkAddOrRemoveItem);
    if (!item || !pouch || !fn || !MakeString(name, item)) return 0;
    auto atLeast = [&](int n) { return reinterpret_cast<bool (*)(uintptr_t, const PlainSafeString*, int, bool)>(fn)(pouch, &name, -n, false); };
    int lo = 0, hi = 1000;
    while (hi - lo > 1) { const int mid = (lo + hi) / 2; if (atLeast(mid)) lo = mid; else hi = mid; }
    return lo;
}
inline bool Has(const char* item) {
    PlainSafeString name;
    const uintptr_t pouch = Mgr(), fn = base::At(game::PauseMenuDataMgr_hasItem);
    return pouch && fn && MakeString(name, item) && reinterpret_cast<bool (*)(uintptr_t, const PlainSafeString*)>(fn)(pouch, &name);
}

enum Kind : int { kWeapon, kBow, kArrow, kShield, kHead, kUpper, kLower };
inline uintptr_t Worn(int kind) {              // the item of that kind he wears, 0: none
    const uintptr_t pouch = Mgr(), fn = base::At(game::PauseMenuDataMgr_getEquippedItem);
    return pouch && fn ? reinterpret_cast<uintptr_t (*)(uintptr_t, int)>(fn)(pouch, kind) : 0;
}

enum class Gave : uint32_t { Yes, NoRoom, Enough, Failed };
// One of it. The game itself never asks whether there is room, or whether hearts and stamina are full.
inline Gave Give(const char* item) {
    PlainSafeString name;
    const uintptr_t pouch = Mgr(), player = *reinterpret_cast<const uintptr_t*>(base::At(game::var_PlayerInfo));
    if (!pouch || !Plausible(player) || !MakeString(name, item)) return Gave::Failed;
    if (Eq(item, kItemNames[kHeartItem])) {
        if (*reinterpret_cast<const float*>(player + 0xa0) >= 120.0f) return Gave::Enough;      // quarters of a heart
    } else if (Eq(item, kItemNames[kStaminaItem])) {
        if (*reinterpret_cast<const float*>(player + 0xa8) >= 3000.0f) return Gave::Enough;     // three wheels
    } else if (Eq(item, "Weapon_Sword_070") && Has(item)) {
        return Gave::Enough;                                                                    // the Master Sword can't be thrown away
    } else if (!StartsWith(item, "PutRupee")) {
        const auto cannot = reinterpret_cast<bool (*)(uintptr_t, const PlainSafeString*, int)>(base::At(game::PauseMenuDataMgr_cannotGetItem));
        if (cannot(pouch, &name, 1)) return Gave::NoRoom;
    }
    const struct { uint32_t kind, value; } plain = {};      // no extra power
    reinterpret_cast<void (*)(const PlainSafeString*, const void*)>(base::At(game::act_giveItem))(&name, &plain);
    return Gave::Yes;
}

#endif

}  // namespace Rando::Pouch
