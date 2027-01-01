#pragma once
// Reads and writes botw_rando.sav (run_state.hpp) next to each save slot.
//
// ksys::gdt::SaveMgr::openSaveFile(this, device, path, mode, create)
// opens every file of a save, on the save thread;
// path is "<slot>/<file>". Mode 1 = write, 0 = read, and it reads game_data.sav
// only to load a game (doLoad_). So when it opens <slot>/game_data.sav:
//   - for writing: the current run is written beside it. The game commits the
//     save afterwards, so both files land together or not at all.
//   - for reading: the run is loaded from beside it, before the world is.
// The title screen's list opens every slot's caption.sav for reading; that is
// when the slot's seed is read for display (slot_seed.hpp).
//
// A plain-game run saved over a slot that has an old randomizer file empties
// that file, so the slot can't pick up someone else's run. What happens to a
// file this build can't use or read: slot_file.hpp.
#include <cstdint>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "common.hpp"
#include "run_state.hpp"
#include "dlc.hpp"
#include "effect_hooks.hpp"
#include "events.hpp"
#include "hint_host.hpp"
#include "slot_file.hpp"
#include "slot_seed.hpp"
#include "title_menu.hpp"
#include "tracker_host.hpp"
#include "welcome_host.hpp"

namespace Rando::SaveFile {

#if CONSOLE_BUILD

namespace impl {

using Chests::impl::PlainSafeString;

// "3/game_data.sav" -> "save:/3/botw_rando.sav", 3
inline bool SidecarPath(const char* path, const char* file, Str<64>& out, unsigned& slot) {
    while (*path == '/') ++path;
    unsigned n = 0;
    slot = 0;
    while (path[n] >= '0' && path[n] <= '9' && n < 3) slot = slot * 10 + static_cast<unsigned>(path[n++] - '0');
    if (!n || path[n] != '/' || !Eq(path + n + 1, file)) return false;
    out.Clear().Add("save:/").Num(slot).Add("/botw_rando.sav");
    return true;
}

inline void OnSave(const char* path, unsigned slot) {
    using namespace TitleMenu::impl;
    Tracker::BeforeSave();
    const Run& r = CurrentRun();
    g_NewGame = false;
    const bool ok = g_SlotFile.Save(path, r);
    base::Log("Save: %s %s (%u bytes)", path, ok ? "written" : "FAILED", g_SlotFile.Size());
    SlotSeed::Set(slot, ok && r.active ? r.seedText : "");
    if (ok) return;
    if (g_SlotFile.Unread()) Toast("Randomizer data still can't be read", "Close the game, then load the save you began with again.", true);
    else Toast("Randomizer data was not saved", "Loading this save will play the original game.", true);
}

inline void OnLoad(const char* path) {
    using namespace TitleMenu::impl;
    if (g_NewGame && g_NewGameSeq == PosHud::impl::g_TickSeq) {
        base::Log("Save: %s opened while a new game starts - keeping the new run", path);
        return;
    }
    const bool fromTitle = g_AtTitle;
    g_AtTitle = g_NewGame = false;
    const bool wasActive = CurrentRun().active;
    const uint64_t wasSeed = CurrentRun().seed;
    Run& spare = SpareRun();
    const LoadResult res = g_SlotFile.Load(path, spare);
    const bool ok = res == LoadResult::Ok || res == LoadResult::OkOlder || res == LoadResult::OkNewer;
    const uint32_t owed = ok ? HintHost::AddBought(spare) : 0;
    Enemies::Prepare(spare.values, spare.seed);
    Stats::Prepare(spare.values, spare.seed, spare.logic);
    Effects::Prepare(spare.values, spare.seed);
    PublishRun();
    Events::Refresh();
    Entrances::Reset();
    const Run& r = CurrentRun();
    Tracker::OnRun();
    Welcome::OnLoad();
    if (ok) AskSpoiler();
    const bool over = Challenges::OnLoaded();
    base::Log("Save: %s: %u bytes, result %u, RandomizerVersion %s (this build %s), seed '%s'", path, g_SlotFile.Size(), static_cast<unsigned>(res),
              VersionText(Unpack(r.version)).s, VersionText(kRandomizerVersion).s, r.seedText);
    if (over) {
        Toast("This run is over", "Link has fallen. Start a new game to play again.", true);
        return;
    }
    if (owed) {
        Str<64> t; t.Add("Their price is due again: ").Num(static_cast<int>(owed)).Ch(' ').Add(Hints::CurrencyName(r.values[Id::HintCurrency], owed == 1));
        Toast("You keep the hints you have read", t.s, false);
    }
    // A reload of the same run (after a game over, say) needs no message.
    if (!fromTitle && r.active == wasActive && r.seed == wasSeed) return;
    DlcCheck::Update();
    if (ok && HasDlc(r.values) && !g_DlcInstalled) {
        Toast("This run was started with the DLC", "It isn't installed. You can still win, but some items can't be found.", true);
        return;
    }
    // The seed is on the save selection screen; only trouble is worth a message.
    if (res == LoadResult::Ok || res == LoadResult::OkOlder || res == LoadResult::NoFile) return;
    if (ok) {
        Str<64> t; t.Add("This save was made with Randomizer ").Add(VersionText(Unpack(r.version)).s);
        Toast(t.s, "It is newer than yours. Consider updating.", true);
    } else if (res == LoadResult::Unread) {
        Toast("Randomizer data could not be read", "Don't save: close the game and load this save again.", true);
    } else if (res == LoadResult::TooNew) {
        Toast("This save needs a newer Randomizer", "Playing as the original game for now.", true);
    } else {
        Toast("Randomizer data is damaged", "Playing as the original game for now.", true);
    }
}

inline base::Hook<bool(void* mgr, const void* device, const void* path, int mode, bool create)> OpenSaveFileHook;
inline bool OnOpenSaveFile(void* mgr, const void* device, const void* path, int mode, bool create) {
    static int s_Depth = 0;      // it calls itself after making the folder
    ++s_Depth;
    const bool ok = OpenSaveFileHook.original(mgr, device, path, mode, create);
    --s_Depth;
    if (!ok || s_Depth || (mode != 0 && mode != 1)) return ok;
    const uintptr_t d = reinterpret_cast<uintptr_t>(device), p = reinterpret_cast<uintptr_t>(path);
    if (!Plausible(d) || !Plausible(p)) return ok;
    const char* dev = *reinterpret_cast<const char* const*>(d + 8);
    const char* file = *reinterpret_cast<const char* const*>(p + 8);
    if (!dev || !file) return ok;
    static unsigned s_Logged = 0;
    if (s_Logged < 60) { ++s_Logged; base::Log("Save: open '%s' '%s' mode %d", dev, file, mode); }
    Str<64> side;
    unsigned slot = 0;
    if (!StartsWith(dev, "save")) return ok;
    if (mode == 0 && SidecarPath(file, "caption.sav", side, slot)) {
        static uint8_t s_File[kRunFileMax];
        uint32_t n = 0;
        SaveDisk().Read(side.s, s_File, sizeof(s_File), n);
        const uint32_t id = SlotSeed::RunIdOf(s_File, n);
        SlotSeed::Set(slot, SlotSeed::SeedOf(s_File, n).s, id && Challenges::Ended(id));
        return ok;
    }
    if (!SidecarPath(file, "game_data.sav", side, slot)) return ok;
    if (mode == 1) OnSave(side.s, slot); else OnLoad(side.s);
    return ok;
}

}  // namespace impl

inline void Init() { impl::OpenSaveFileHook.Set(game::SaveMgr_openSaveFile, impl::OnOpenSaveFile); }

#else
inline void Init() {}
#endif

}  // namespace Rando::SaveFile
