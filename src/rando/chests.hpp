#pragma once
// Chest randomizer. Gives each chest the item the
// current run says it holds (run_state.hpp; worked out in placement.hpp).
// Does nothing while no run is active.
//
// Where the swap happens: ksys::act::ai::RootAi::getMapUnitParam<SafeString>
// (1.5.0 0xd66508). TreasureBox::loadParams_ and DropData::initFromActor read
// a chest's "DropActor" through it. After the game's own lookup succeeds, if
// the key is "DropActor", the actor's map HashId (Actor+0x640, confirmed on
// 1.9.0 by the chest probe: 15/15 chests matched) is in the table and the
// value read equals the table's vanilla item, the value is replaced the way
// the function itself fills it: value->operator=(tmp), the virtual at
// vtable+0x10, with tmp a plain sead::SafeString naming the new item.
// Anything that does not match is left untouched.
//
// Spirit orbs, vessels, abilities and our own items (own_items.hpp) can't lie in a chest: the
// game has no object for them, or one that only works on an altar. Such a chest gets a
// piece of jewellery instead (kStandIn), and pickups.hpp makes it the real
// thing when it is handed over.
#include <cstdint>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_places.hpp"
#include "chest_table.hpp"
#include "game_calls.hpp"
#include "run_state.hpp"

namespace Rando::Chests {

namespace impl {

inline bool Plausible(uintptr_t p) {
    return p >= 0x1000000 && p < 0x8000000000ull && (p & 7) == 0;
}

inline bool StrEq(const char* a, const char* b) {
    for (unsigned i = 0; i < 128; ++i) {
        if (a[i] != b[i]) return false;
        if (!a[i]) return true;
    }
    return false;
}

using GameCalls::PlainSafeString;

// A sead::SafeString naming s.
inline PlainSafeString MakeString(const char* s) { return GameCalls::String(s); }
inline bool MakeString(PlainSafeString& out, const char* s) { out = MakeString(s); return true; }
// *value = s, the way the game fills it: SafeString's virtual operator=.
inline bool Assign(uintptr_t value, const char* s) {
    PlainSafeString tmp;
    const uintptr_t vtbl = *reinterpret_cast<const uintptr_t*>(value);
    if (!Plausible(vtbl) || !MakeString(tmp, s)) return false;
    using AssignFn = void* (*)(uintptr_t, const PlainSafeString*);
    reinterpret_cast<AssignFn>(*reinterpret_cast<const uintptr_t*>(vtbl + game::in::string::assign))(value, &tmp);
    return true;
}
// The actor an AI belongs to, 0 if it isn't that actor's root.
inline uintptr_t ActorOf(uintptr_t rootAi) {
    const uintptr_t actor = Plausible(rootAi) ? *reinterpret_cast<const uintptr_t*>(rootAi + game::in::ai::actor) : 0;
    return Plausible(actor) && *reinterpret_cast<const uintptr_t*>(actor + game::in::actor::rootAi) == rootAi ? actor : 0;
}
inline uint32_t HashOf(uintptr_t actor) { return *reinterpret_cast<const uint32_t*>(actor + game::in::actor::mapId); }

// Never found in a chest and an ordinary pickup, so it works there.
inline constexpr const char* kStandIn = "Obj_Head_024";

}  // namespace impl
}  // namespace Rando::Chests

#include "enemy_hooks.hpp"

namespace Rando::Chests {
namespace impl {

// v: the "DropActor" the map gives a chest.
inline void FillChest(uintptr_t actor, uintptr_t v) {
    const Run& run = CurrentRun();
    if (!run.active || !Plausible(v)) return;
    const uint32_t hash = HashOf(actor);
    const int idx = FindChest(hash);
    if (idx < 0) return;

    static unsigned s_Logged = 0;
    const char* cur = *reinterpret_cast<const char* const*>(v + 8);
    const char* vanilla = kItemNames[kChests[idx].item];
    if (!cur || !StrEq(cur, vanilla)) {
        if (s_Logged++ < 200) base::Log("Rando: chest %u read '%s', table says '%s' - left alone", hash, cur ? cur : "(null)", vanilla);
        return;
    }
    const uint16_t item = run.placement.item[idx];
    if (item == kChests[idx].item) return;

    if (!Assign(v, NeedsStandIn(item) ? kStandIn : kItemNames[item])) return;

    if (s_Logged++ < 200) {
        const char* now = *reinterpret_cast<const char* const*>(v + 8);
        base::Log("Rando: chest %u %s -> %s (now '%s')", hash, vanilla, kItemNames[item], now ? now : "(null)");
    }
    return;
}
inline base::Hook<bool(void* rootAi, void* value, const void* key)> RootAiGetMapUnitStringHook;
inline bool OnRootAiGetMapUnitString(void* rootAi, void* value, const void* key) {
    const bool ok = RootAiGetMapUnitStringHook.original(rootAi, value, key);
    if (const int e = EnemyHooks::OnMapParam(reinterpret_cast<uintptr_t>(rootAi), reinterpret_cast<uintptr_t>(value),
                                             reinterpret_cast<uintptr_t>(key), ok); e >= 0) return e != 0;
    if (!ok || !CurrentRun().active) return ok;
    const uintptr_t k = reinterpret_cast<uintptr_t>(key);
    const char* keyStr = Plausible(k) ? *reinterpret_cast<const char* const*>(k + 8) : nullptr;
    if (!keyStr || !StrEq(keyStr, "DropActor")) return ok;
    if (const uintptr_t actor = ActorOf(reinterpret_cast<uintptr_t>(rootAi))) FillChest(actor, reinterpret_cast<uintptr_t>(value));
    return ok;
}

}  // namespace impl

inline void Init() {
#if SWITCH_BUILD
    // 1.5.0 reference offset; module_port.hpp maps it per build.
    impl::RootAiGetMapUnitStringHook.Set(game::RootAi_getMapUnitParam_string, impl::OnRootAiGetMapUnitString);
#endif
}

}  // namespace Rando::Chests
