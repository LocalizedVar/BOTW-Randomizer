#pragma once
// Does the player have the DLC, and all of it?
//
// ksys::aoc::Manager reads the DLC's System/AocVersion.txt when the game starts. Its version
// is at +0xd8 in 1.9.0: 0 without the DLC, 0x300 for 3.0, the last one. From 0x300 on the
// game takes the overworld from the DLC (Manager::loadAocMainFieldPack, 0x10cc4c4), which is
// where the chests and enemies in our tables come from. The title screen reads it the same
// way (Title::titleShowDlcWindowAndRecordAocVersion, 0xd6011c).
#include "settings.hpp"
#if WIIXL_SWITCH
#include <wiixlaunch.hpp>
#include "chests.hpp"
#endif

namespace WiiXLaunch::BotW::Rando::DlcCheck {

inline constexpr unsigned kNeeded = 0x300;

// Asked before a run is made or loaded: settings.hpp's g_DlcInstalled.
inline void Update() {
#if WIIXL_SWITCH
    const char* build = WiiXLaunch::GameVersion::Name();
    unsigned version = 0;
    if (build && __builtin_strcmp(build, "1.9.0") == 0) {
        const uintptr_t at = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x1d6a2a0));
        const uintptr_t mgr = Chests::impl::Plausible(at) ? *reinterpret_cast<const uintptr_t*>(at) : 0;
        if (Chests::impl::Plausible(mgr)) version = *reinterpret_cast<const uint32_t*>(mgr + 0xd8);
    }
    static unsigned s_Version = ~0u;
    if (version != s_Version) WIIXL_LOG("DLC: version %x, %s", version, version >= kNeeded ? "complete" : "not there");
    s_Version = version;
    g_DlcInstalled = version >= kNeeded;
#endif
}

}  // namespace WiiXLaunch::BotW::Rando::DlcCheck
