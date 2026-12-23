#pragma once
// Chest probe (build with -DWIIXL_CHEST_PROBE). Read-only: hooks
// uking::ai::TreasureBox::loadParams_ and, after the game's own code has run,
// logs what the randomizer would key on, so it can be compared with the
// offline table (datagen/out/chests_190.json):
//   - DropActor   : the map-unit parameter the game just read (this+0x40,
//                   a sead::SafeString; +0x48 is its char pointer). Same
//                   offset on 1.5.0 and 1.9.0 (loadParams_ disassembly).
//   - actor name  : BaseProc::mName, a FixedSafeString<64> at +0x08; it is
//                   only printed when its string pointer (+0x10) points at its
//                   own buffer (+0x1c), i.e. the layout is confirmed live.
//   - map HashId  : two candidates, both printed: PreActor::mHashId (+0x58 of
//                   Actor::mMapObject, +0x7c8 on 1.5.0, 78% vote on 1.9.0),
//                   read only when PreActor::mProc (+0x38) points back at the
//                   actor; and Actor+0x640 (1.5.0 Actor::mHashId).
// Every pointer is validated before it is followed. Logs the first 400 chests.
#include <cstdint>
#include <wiixlaunch.hpp>

namespace WiiXLaunch::BotW::Rando::ChestProbe {

namespace impl {

inline bool Plausible(uintptr_t p) {
    // Heap/module addresses on Switch are 8-aligned, user space, non-null.
    return p >= 0x1000000 && p < 0x8000000000ull && (p & 7) == 0;
}

inline const char* SafeStr(uintptr_t safeString) {
    if (!Plausible(safeString)) return "?";
    const uintptr_t s = *reinterpret_cast<const uintptr_t*>(safeString + 8);
    if (!s || s < 0x1000000 || s >= 0x8000000000ull) return "?";
    return reinterpret_cast<const char*>(s);
}

WIIXL_HOOK_DEFINE_TRAMPOLINE(TreasureBoxLoadParamsHook) {
    static void Callback(void* self) {
        Orig(self);
        static unsigned s_Count = 0;
        if (s_Count >= 400) return;
        ++s_Count;

        const uintptr_t ai = reinterpret_cast<uintptr_t>(self);
        const char* drop = SafeStr(ai + 0x40);
        const uintptr_t actor = Plausible(ai) ? *reinterpret_cast<const uintptr_t*>(ai + 8) : 0;

        const char* name = "?";
        unsigned preHash = 0, actorHash = 0, preOk = 0;
        if (Plausible(actor)) {
            const uintptr_t top = *reinterpret_cast<const uintptr_t*>(actor + 0x10);
            if (top == actor + 0x1c) name = reinterpret_cast<const char*>(top);
            actorHash = *reinterpret_cast<const uint32_t*>(actor + 0x640);
            const uintptr_t pre = *reinterpret_cast<const uintptr_t*>(actor + 0x7c8);
            if (Plausible(pre) && *reinterpret_cast<const uintptr_t*>(pre + 0x38) == actor) {
                preOk = 1;
                preHash = *reinterpret_cast<const uint32_t*>(pre + 0x58);
            }
        }
        WIIXL_LOG("ChestProbe #%u: %s drop=%s pre=%u hash=%u a640=%u",
                  s_Count, name, drop, preOk, preHash, actorHash);
    }
};

}  // namespace impl

inline void Init() {
#if WIIXL_SWITCH
    // 1.5.0 reference offset; module_port.hpp maps it per build.
    impl::TreasureBoxLoadParamsHook::Install(0x005ce4a0, 0);
    WIIXL_LOG("ChestProbe: TreasureBox::loadParams_ hook requested");
#endif
}

}  // namespace WiiXLaunch::BotW::Rando::ChestProbe
