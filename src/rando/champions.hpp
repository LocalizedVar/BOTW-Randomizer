#pragma once
// Keeps the game from handing out a Champion's ability that is somewhere else in this run.
//
// When a save is loaded the game repairs the inventory: for every Divine Beast that is free it adds the ability of
// its Champion, if Link doesn't have it. With the abilities shuffled he may well not have it yet, so loading
// the save gave it to him. (1.0.0 doesn't repair anything.)
//
// All of that goes through addToPouch. Its last argument is true only while a save is loaded, and then the
// items of the save come with text that was read from it, the repair with text of the game's own code.
#include <cstdint>
#include "common.hpp"
#include "run_state.hpp"
#if CONSOLE_BUILD
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_calls.hpp"
#endif

namespace Rando::Champions {

// The Champion whose ability this is, as placement.hpp counts them, -1: it is something else.
inline int Of(const char* item) {
    static constexpr const char* kAbilities[kBeastCount] = {"Obj_HeroSoul_Rito", "Obj_HeroSoul_Zora", "Obj_HeroSoul_Goron", "Obj_HeroSoul_Gerudo"};
    for (unsigned i = 0; i < kBeastCount; ++i) if (Eq(item, kAbilities[i])) return static_cast<int>(i);
    return -1;
}
// This run has that ability somewhere else than with its Champion.
inline bool IsElsewhere(const Run& r, const char* item) {
    const int c = Of(item);
    return c >= 0 && r.active && r.placement.spot[kFirstChampion + static_cast<unsigned>(c)] < kItemCount;
}

#if CONSOLE_BUILD

namespace impl {

// Is it a text of the game's own program?
inline bool IsBuiltIn(const char* text) {
    const uintptr_t at = reinterpret_cast<uintptr_t>(text);
#if WIIU_BUILD
    return at - 0x10000000 < 0x462bc0;         // its constants
#else
    return at - base::g_Main < 0x3000000;      // no version's `main` is bigger
#endif
}

inline base::Hook<void(uintptr_t pouch, const GameCalls::PlainSafeString* name, int type, void* lists, int value, int worn, const void* bonus, int loading)> AddHook;
inline void OnAdd(uintptr_t pouch, const GameCalls::PlainSafeString* name, int type, void* lists, int value, int worn, const void* bonus, int loading) {
    if ((loading & 1) && name && IsBuiltIn(name->top)) {
        const char* item = name->top;
        if (IsElsewhere(CurrentRun(), item)) {
            base::Log("Champions: the game wanted to add %s while loading: it is still to be found", item);
            return;
        }
    }
    AddHook.original(pouch, name, type, lists, value, worn, bonus, loading);
}

}  // namespace impl

inline void Init() { impl::AddHook.Set(game::PauseMenuDataMgr_addToPouch, impl::OnAdd); }

#else
inline void Init() {}
#endif

}  // namespace Rando::Champions
