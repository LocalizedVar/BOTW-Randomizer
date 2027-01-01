#pragma once
// The randomizer. Everything is in every build and asks the current run (run_state.hpp) whether it is on; a save without randomizer data plays as
// the original game.
#include "game/version.hpp"
#include "abilities.hpp"
#include "challenges.hpp"
#include "champions.hpp"
#include "chests.hpp"
#include "enemy_hooks.hpp"
#include "debug_host.hpp"
#include "effect_hooks.hpp"
#include "entrance_hooks.hpp"
#include "hint_host.hpp"
#include "events.hpp"
#include "inlined.hpp"
#include "intro_text.hpp"
#include "own_item_hooks.hpp"
#include "pickups.hpp"
#include "pos_hud.hpp"
#include "save_file.hpp"
#include "shop_hooks.hpp"
#include "skip.hpp"
#include "slots.hpp"
#include "slot_seed.hpp"
#include "stats_hooks.hpp"
#include "sword.hpp"
#include "title_menu.hpp"
#include "tracker_host.hpp"
#include "welcome_host.hpp"
#include "watermark.hpp"
#include "win.hpp"

namespace Rando {

inline void Init() {
    g_FirstVersion = game::g_Column == game::k100;
    ClearRun(g_Runs[0]);
    ClearRun(g_Runs[1]);
    base::Log("Randomizer %u.%u.%u (logic %u, save format %u)", kRandomizerVersion.major, kRandomizerVersion.minor,
              kRandomizerVersion.patch, kLogicVersion, kSaveFormat);
    Chests::Init();
    EnemyHooks::Init();
    ShopHooks::Init();
    Pickups::Init();
    Events::Init();
    Champions::Init();
    Entrances::Init();
    IntroText::Init();
    Skip::Init();
    Challenges::Init();
    PosHud::Init();
    Tracker::Init();               // before the menus, so they cover it
    TitleMenu::Init();
    DebugHost::Init();
    HintHost::Init();
    OwnItems::Init();
    Abilities::Init();
    Win::Init();
    PosHud::impl::g_OnTick.Add(Slots::impl::OnTick);         // here, because pos_hud.hpp needs slots.hpp
    Sword::Init();
    Welcome::Init();
    Stats::Init();
    Effects::Init();
    SaveFile::Init();
    SlotSeed::Init();
#if SWITCH_BUILD
    Inlined::Init();
#endif
    Watermark::Init();             // the last draw callback, so nothing covers it
}

}  // namespace Rando
