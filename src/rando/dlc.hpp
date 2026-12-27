#pragma once
// Does the player have the DLC, and all of it?
//
// ksys::aoc::Manager reads the DLC's System/AocVersion.txt when the game starts. Its version
// is at +0xd8 in 1.9.0: 0 without the DLC, 0x300 for 3.0, the last one. From 0x300 on the
// game takes the overworld from the DLC (Manager::loadAocMainFieldPack, 0x10cc4c4), which is
// where the chests and enemies in our tables come from. The title screen reads it the same
// way (Title::titleShowDlcWindowAndRecordAocVersion, 0xd6011c).
#include "settings.hpp"
#if SWITCH_BUILD
#include "base/game_module.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_places.hpp"
#include "chests.hpp"
#endif

namespace Rando::DlcCheck {

inline constexpr unsigned kNeeded = 0x300;

// Asked before a run is made or loaded: settings.hpp's g_DlcInstalled.
inline void Update() {
#if SWITCH_BUILD
    unsigned version = 0;
    const uintptr_t mgr = game::Has(game::slot_AocManager) ? GameCalls::Instance(game::slot_AocManager) : 0;
    if (mgr) version = *reinterpret_cast<const uint32_t*>(mgr + game::in::dlc::version);
    static unsigned s_Version = ~0u;
    if (version != s_Version) base::Log("DLC: version %x, %s", version, version >= kNeeded ? "complete" : "not there");
    s_Version = version;
    g_DlcInstalled = version >= kNeeded;
#endif
}

}  // namespace Rando::DlcCheck
