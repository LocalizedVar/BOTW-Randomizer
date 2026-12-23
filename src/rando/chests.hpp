#pragma once
// Chest randomizer (build with -DWIIXL_RANDO). Gives each chest the item the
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
#include <wiixlaunch.hpp>
#include "chest_table.hpp"
#include "run_state.hpp"

namespace WiiXLaunch::BotW::Rando::Chests {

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

// GOT slot holding &vtable for sead::SafeStringBase<char> (1.5.0 reference;
// module_port.hpp maps it). The address point is +0x10.
inline constexpr uptr kSafeStringVtableSlot = 0x02578db0;

struct PlainSafeString { uintptr_t vtable; const char* top; };

// A sead::SafeString naming s; false if this build's vtable isn't known.
inline bool MakeString(PlainSafeString& out, const char* s) {
    const uintptr_t slot = WiiXLaunch::ResolveTarget(kSafeStringVtableSlot);
    if (!slot) return false;
    out = {*reinterpret_cast<const uintptr_t*>(slot) + 0x10, s};
    return true;
}
// *value = s, the way the game fills it: SafeString's virtual operator=.
inline bool Assign(uintptr_t value, const char* s) {
    PlainSafeString tmp;
    const uintptr_t vtbl = *reinterpret_cast<const uintptr_t*>(value);
    if (!Plausible(vtbl) || !MakeString(tmp, s)) return false;
    using AssignFn = void* (*)(uintptr_t, const PlainSafeString*);
    reinterpret_cast<AssignFn>(*reinterpret_cast<const uintptr_t*>(vtbl + 0x10))(value, &tmp);
    return true;
}
// The actor an AI belongs to, 0 if it isn't that actor's root.
inline uintptr_t ActorOf(uintptr_t rootAi) {
    const uintptr_t actor = Plausible(rootAi) ? *reinterpret_cast<const uintptr_t*>(rootAi + 8) : 0;
    return Plausible(actor) && *reinterpret_cast<const uintptr_t*>(actor + 0x558) == rootAi ? actor : 0;
}
inline uint32_t HashOf(uintptr_t actor) { return *reinterpret_cast<const uint32_t*>(actor + 0x640); }

// Never found in a chest and an ordinary pickup, so it works there.
inline constexpr const char* kStandIn = "Obj_Head_024";

}  // namespace impl
}  // namespace WiiXLaunch::BotW::Rando::Chests

#include "enemy_hooks.hpp"

namespace WiiXLaunch::BotW::Rando::Chests {
namespace impl {

WIIXL_HOOK_DEFINE_TRAMPOLINE(RootAiGetMapUnitStringHook) {
    static bool Callback(void* rootAi, void* value, const void* key) {
        const bool ok = Orig(rootAi, value, key);
        if (const int e = EnemyHooks::OnMapParam(reinterpret_cast<uintptr_t>(rootAi), reinterpret_cast<uintptr_t>(value),
                                                 reinterpret_cast<uintptr_t>(key), ok); e >= 0) return e != 0;
        const Run& run = CurrentRun();
        if (!ok || !run.active) return ok;

        const uintptr_t k = reinterpret_cast<uintptr_t>(key);
        const uintptr_t v = reinterpret_cast<uintptr_t>(value);
        const uintptr_t ai = reinterpret_cast<uintptr_t>(rootAi);
        if (!Plausible(k) || !Plausible(v) || !Plausible(ai)) return ok;
        const char* keyStr = *reinterpret_cast<const char* const*>(k + 8);
        if (!keyStr || !StrEq(keyStr, "DropActor")) return ok;

        const uintptr_t actor = ActorOf(ai);
        if (!actor) return ok;
        const uint32_t hash = HashOf(actor);
        const int idx = FindChest(hash);
        if (idx < 0) return ok;

        static unsigned s_Logged = 0;
        const char* cur = *reinterpret_cast<const char* const*>(v + 8);
        const char* vanilla = kItemNames[kChests[idx].item];
        if (!cur || !StrEq(cur, vanilla)) {
            if (s_Logged++ < 200) WIIXL_LOG("Rando: chest %u read '%s', table says '%s' - left alone", hash, cur ? cur : "(null)", vanilla);
            return ok;
        }
        const uint16_t item = run.placement.item[idx];
        if (item == kChests[idx].item) return ok;

        if (!Assign(v, NeedsStandIn(item) ? kStandIn : kItemNames[item])) return ok;

        if (s_Logged++ < 200) {
            const char* now = *reinterpret_cast<const char* const*>(v + 8);
            WIIXL_LOG("Rando: chest %u %s -> %s (now '%s')", hash, vanilla, kItemNames[item], now ? now : "(null)");
        }
        return ok;
    }
};

}  // namespace impl

inline void Init() {
#if WIIXL_SWITCH
    // 1.5.0 reference offset; module_port.hpp maps it per build.
    impl::RootAiGetMapUnitStringHook::Install(0x00d66508, 0);
#endif
}

}  // namespace WiiXLaunch::BotW::Rando::Chests
