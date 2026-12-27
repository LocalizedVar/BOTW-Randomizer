#pragma once
// Reads and writes botw_rando.sav (run_state.hpp) next to each save slot.
//
// ksys::gdt::SaveMgr::openSaveFile(this, device, path, mode, create) (1.5.0
// 0xe05560, 1.9.0 0x1152edc) opens every file of a save, on the save thread;
// path is "<slot>/<file>". Mode 1 = write, 0 = read, and it reads game_data.sav
// only to load a game (doLoad_). So when it opens <slot>/game_data.sav:
//   - for writing: the current run is written beside it. The game commits the
//     save afterwards, so both files land together or not at all.
//   - for reading: the run is loaded from beside it, before the world is.
// The title screen's list opens every slot's caption.sav for reading; that is
// when the slot's seed is read for display (slot_seed.hpp).
//
// A plain-game run saved over a slot that has an old randomizer file empties
// that file, so the slot can't pick up someone else's run. A file this build
// can't use is kept and written back as it was.
#include <cstdint>
#include "base/files.hpp"
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "common.hpp"
#include "run_state.hpp"
#include "dlc.hpp"
#include "events.hpp"
#include "slot_seed.hpp"
#include "title_menu.hpp"
#include "tracker_host.hpp"
#include "welcome_host.hpp"

namespace Rando::SaveFile {

#if SWITCH_BUILD

namespace impl {

using Chests::impl::PlainSafeString;

inline uint8_t g_Buffer[kRunFileMax];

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

// Not base::ReadWhole and WriteWhole: those are for the SD card. This file is a part of the game's save, which the system keeps or drops as a whole
// when the game commits it; a second file to be safe would only be in the way.
inline uint32_t Read(const char* path) {
    nn::fs::FileHandle h{};
    if (nn::fs::OpenFile(&h, path, nn::fs::kOpenRead) != 0) return 0;
    long size = 0;
    uint32_t n = 0;
    if (nn::fs::GetFileSize(&size, h) == 0 && size > 0) {
        // Too big to be ours: hand over a full buffer, which fails its CRC.
        n = size > static_cast<long>(kRunFileMax) ? kRunFileMax : static_cast<uint32_t>(size);
        if (nn::fs::ReadFile(h, 0, g_Buffer, n) != 0) { g_Buffer[0] = 0; n = 1; }   // reads as damaged
    }
    nn::fs::CloseFile(h);
    return n;
}

inline bool Write(const char* path, uint32_t n) {
    nn::fs::FileHandle h{};
    if (nn::fs::OpenFile(&h, path, nn::fs::kOpenWrite) != 0) {
        if (!n) return true;                                    // nothing there to empty
        if (nn::fs::CreateFile(path, n) != 0 || nn::fs::OpenFile(&h, path, nn::fs::kOpenWrite) != 0) return false;
    }
    bool ok = nn::fs::SetFileSize(h, n) == 0;
    if (ok && n) ok = nn::fs::WriteFile(h, 0, g_Buffer, n, nn::fs::kFlush) == 0;
    ok = nn::fs::FlushFile(h) == 0 && ok;
    nn::fs::CloseFile(h);
    return ok;
}

inline void OnSave(const char* path, unsigned slot) {
    using namespace TitleMenu::impl;
    Tracker::BeforeSave();
    const Run& r = CurrentRun();
    uint32_t n = r.active ? SerializeRun(r, g_Buffer, kRunFileMax) : 0;
    if (!r.active && g_OpaqueSize) {
        n = g_OpaqueSize;
        for (uint32_t i = 0; i < n; ++i) g_Buffer[i] = g_Opaque[i];
    }
    g_NewGame = false;
    const bool ok = Write(path, n) && (n || !r.active);
    base::Log("Save: %s %s (%u bytes)", path, ok ? "written" : "FAILED", n);
    SlotSeed::Set(slot, ok && r.active ? r.seedText : "");
    if (!ok) Toast("Randomizer data was not saved", "Loading this save will play the original game.", true);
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
    const uint32_t n = Read(path);
    Run& spare = SpareRun();
    const LoadResult res = DeserializeRun(g_Buffer, n, spare);
    const bool ok = res == LoadResult::Ok || res == LoadResult::OkOlder || res == LoadResult::OkNewer;
    g_OpaqueSize = 0;
    if (!ok) {
        ClearRun(spare);
        if (res != LoadResult::NoFile) {
            for (uint32_t i = 0; i < n; ++i) g_Opaque[i] = g_Buffer[i];
            g_OpaqueSize = n;
        }
    }
    Enemies::Prepare(spare.values, spare.seed);
    Stats::Prepare(spare.values, spare.seed, spare.logic);
    PublishRun();
    Events::Refresh();
    Entrances::Reset();
    const Run& r = CurrentRun();
    Tracker::OnRun();
    Welcome::OnLoad();
    if (ok) AskSpoiler();
    const bool over = Challenges::OnLoaded();
    base::Log("Save: %s: %u bytes, result %u, RandomizerVersion %s (this build %s), seed '%s'", path, n, static_cast<unsigned>(res),
              VersionText(Unpack(r.version)).s, VersionText(kRandomizerVersion).s, r.seedText);
    if (over) {
        Toast("This run is over", "Link has fallen. Start a new game to play again.", true);
        return;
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
    } else {
        Toast(res == LoadResult::TooNew ? "This save needs a newer Randomizer" : "Randomizer data is damaged",
              "Playing as the original game for now.", true);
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
        const uint32_t n = Read(side.s);
        const uint32_t id = SlotSeed::RunIdOf(g_Buffer, n);
        SlotSeed::Set(slot, SlotSeed::SeedOf(g_Buffer, n).s, id && Challenges::Ended(id));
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
