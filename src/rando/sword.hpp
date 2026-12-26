#pragma once
// The Master Sword's pedestal while the sword is in a chest (settings: MasterSword).
//
// The sword still stands there, but Link can't draw it. Holding on to it is an action of his,
// uking::action::PlayerPullSword, whose calc_ asks every frame whether the button is still down. It
// is told no, so he lets go at once and no heart is lost. The game then plays Get_MasterSword<
// NukiGameCancel>, where the Great Deku Tree says something that depends on Link's hearts
// (<NukiGameDekuHint>, event 57 on). That entry starts at the first of his lines instead (event 10),
// and talk.hpp (Answer) gives him other words.
#include <cstdint>
#include "../base/game_module.hpp"
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#include "events.hpp"

namespace Rando::Sword {

inline bool g_LetGo = false;                     // abilities.hpp: no button is held down

#if SWITCH_BUILD

namespace impl {

using Events::impl::Plausible;
using Events::impl::U64;

inline bool Away() { const Run& r = CurrentRun(); return r.active && r.values[Id::MasterSword] == Val::SwordChest; }

inline base::Hook<void(uintptr_t action)> PullHook;
inline void OnPull(uintptr_t action) {
    g_LetGo = Away();
    PullHook.original(action);
    g_LetGo = false;
}

// datagen/check_events.py compares these with the RomFS.
inline constexpr const char* kFlow = "Get_MasterSword";
inline constexpr uint16_t kFlowEvents = 98, kEntry = 4, kFrom = 57, kTo = 10;
inline uintptr_t g_File = 0;
inline uint16_t* g_Entry = nullptr;

inline void OnLoad(uintptr_t file) {
    if (g_File == file) g_File = 0;              // of a file freed without Unrelocate
    if (!Away() || !Plausible(file) || __builtin_memcmp(reinterpret_cast<const void*>(file), "BFEVFL", 6) != 0) return;
    const uintptr_t list = U64(file + 0x28), fc = Plausible(list) && *reinterpret_cast<const uint16_t*>(file + 0x20) ? U64(list) : 0;
    if (!Plausible(fc) || __builtin_memcmp(reinterpret_cast<const void*>(fc), "EVFL", 4) != 0 || !Events::impl::ResStrEq(U64(fc + 0x20), kFlow)) return;
    const uintptr_t entries = U64(fc + 0x40);
    uint16_t* entry = Plausible(entries) ? reinterpret_cast<uint16_t*>(entries + 0x20 * kEntry + 0x1c) : nullptr;
    if (!entry || *reinterpret_cast<const uint16_t*>(fc + 0x16) != kFlowEvents || *reinterpret_cast<const uint16_t*>(fc + 0x18) <= kEntry || *entry != kFrom) {
        base::Log("Sword: %s is not what was expected - left alone", kFlow);
        return;
    }
    *entry = kTo;
    g_File = file;
    g_Entry = entry;
    base::Log("Sword: the pedestal keeps what it has");
}
inline void OnUnload(uintptr_t file) {
    if (g_File != file) return;
    *g_Entry = kFrom;
    g_File = 0;
}

}  // namespace impl

inline void Init() {
    Events::impl::g_OnLoad[2] = impl::OnLoad;
    Events::impl::g_OnUnload[2] = impl::OnUnload;
    impl::PullHook.Set(game::at->PlayerPullSword_calc, impl::OnPull);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::Sword
