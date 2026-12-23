#pragma once
// The randomizer (build with -DWIIXL_RANDO). Everything is in every build and
// asks the current run (run_state.hpp) whether it is on; a save without
// randomizer data plays as the original game.
#include "abilities.hpp"
#include "challenges.hpp"
#include "chests.hpp"
#include "enemy_hooks.hpp"
#include "debug_host.hpp"
#include "entrance_hooks.hpp"
#include "hint_host.hpp"
#include "events.hpp"
#include "intro_text.hpp"
#include "own_item_hooks.hpp"
#include "pickups.hpp"
#include "pos_hud.hpp"
#include "save_file.hpp"
#include "skip.hpp"
#include "slot_seed.hpp"
#include "stats_hooks.hpp"
#include "title_menu.hpp"
#include "watermark.hpp"
#include "win.hpp"

namespace WiiXLaunch::BotW::Rando {

inline void Init() {
    ClearRun(g_Runs[0]);
    ClearRun(g_Runs[1]);
    WIIXL_LOG("Randomizer %u.%u.%u (logic %u, save format %u)", kRandomizerVersion.major, kRandomizerVersion.minor,
              kRandomizerVersion.patch, kLogicVersion, kSaveFormat);
    Chests::Init();
    EnemyHooks::Init();
    Pickups::Init();
    Events::Init();
    Entrances::Init();
    IntroText::Init();
    Skip::Init();
    Challenges::Init();
    PosHud::Init();
    TitleMenu::Init();
    DebugHost::Init();
    HintHost::Init();
    OwnItems::Init();
    Abilities::Init();
    Win::Init();
    Stats::Init();
    SaveFile::Init();
    SlotSeed::Init();
    Watermark::Init();             // the last draw callback, so nothing covers it
}

}  // namespace WiiXLaunch::BotW::Rando
