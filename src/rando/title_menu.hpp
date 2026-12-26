#pragma once
// The settings menu in the game: opens when the player commits to New Game on
// the title screen, holds the new game back until "Start Game", and is
// reachable from nowhere else.
//
// HOLDING NEW GAME. uking::ui::ScreenTitle::onUpdate (1.5.0 0xa6a3f0, 1.9.0
// 0xe5f070) ends a New Game choice by calling resetSaveSystemForNewGame(hard)
// (0xa6b178 / 0xe5f8bc), then slot = 0 and done = 1. "done" lasts one frame:
// onUpdate clears it on entry, and Title::stateFileSelect_run (0x92e8e8 /
// 0xd602d8), its only reader, leaves the title screen when it sees it. So:
//   - the reset hook, when called from onUpdate, keeps the argument and skips
//     the reset; when onUpdate returns, done and slot are put back;
//   - while the menu is open onUpdate does not run and the game gets no input;
//   - Start Game: reset(kept argument), slot = 0, done = 1, as the game does;
//   - Back: the game's own "New Game was cancelled" path (0xe5e7c0 on 1.9.0).
//
// THREADS. The draw callback runs the menu; the title hook only acts on its
// result. They hand over through g_Phase, so neither touches the other's data.
// If drawing isn't possible the menu never opens and the game starts with the
// last used settings, rather than leaving the player at a frozen title.
//
// SOUNDS are the game's, by name, through the UI screens' sound user
// (Screen+0xf0, xlink2 searchAndEmit), the way eui::Screen::
// invokeSoundLink2Event_ does it. A name that doesn't resolve there is tried
// through ksys::snd::UiSoundMgr::playSound under its system sound name.
#include <cstdint>
#include "../base/files.hpp"
#include "../base/game_module.hpp"
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#include "../base/pad.hpp"
#include "../base/screen.hpp"
#include "../base/system.hpp"
#include "challenges.hpp"
#include "dlc.hpp"
#include "enemies.hpp"
#include "events.hpp"
#include "menu.hpp"
#include "pos_hud.hpp"
#include "run_state.hpp"
#include "spoiler.hpp"
#include "stats_hooks.hpp"

namespace Rando::TitleMenu {

#if SWITCH_BUILD

namespace impl {

using Chests::impl::PlainSafeString;
using Chests::impl::Plausible;
using base::pad::Button;

// ---- shared ---------------------------------------------------------------

enum : uint32_t { kClosed, kOpen, kStart, kBack };
inline uint32_t g_Phase = kClosed;
inline uint32_t Phase() { return __atomic_load_n(&g_Phase, __ATOMIC_ACQUIRE); }
inline void SetPhase(uint32_t p) { __atomic_store_n(&g_Phase, p, __ATOMIC_RELEASE); }

inline uint32_t g_Sound = 0;               // Ui::Sfx, taken by the title hook
inline volatile uint32_t g_DrawTicks = 0;  // proves the draw callback runs
inline Ui::Menu g_Menu;
inline Ui::Canvas g_Canvas;
inline Ui::Fonts g_Fonts;
inline bool g_Texture = false;              // the letters are there, so menus can be drawn

// The menus opened while playing share the canvas: only one at a time.
inline uint32_t g_ScreenTaken = 0;
inline bool ClaimScreen() { return !__atomic_exchange_n(&g_ScreenTaken, 1u, __ATOMIC_ACQ_REL); }
inline void ReleaseScreen() { __atomic_store_n(&g_ScreenTaken, 0u, __ATOMIC_RELEASE); }

inline uint64_t Tick() { return base::Ticks(); }

// The randomizer file of the loaded save when this build can't use it (damaged,
// or from a newer format). Saving writes it back unchanged, so opening a save
// in an older build never destroys its run.
inline uint8_t g_Opaque[kRunFileMax];
inline uint32_t g_OpaqueSize = 0;

// ---- messages over the game -----------------------------------------------

struct ToastText { Str<64> title, line; bool warn; };
inline ToastText g_Toast;
inline uint32_t g_ToastLeft = 0;           // frames, counted once Link exists

inline void Toast(const char* title, const char* line, bool warn) {
    __atomic_store_n(&g_ToastLeft, 0u, __ATOMIC_RELEASE);
    g_Toast.title.Clear().Add(title); g_Toast.line.Clear().Add(line); g_Toast.warn = warn;
    __atomic_store_n(&g_ToastLeft, warn ? 420u : 240u, __ATOMIC_RELEASE);
}
inline Str<24> VersionText(uint32_t v) {
    const Version k = Unpack(v);
    Str<24> s; s.Num(k.major).Ch('.').Num(k.minor).Ch('.').Num(k.patch);
    return s;
}

// ---- preset files ---------------------------------------------------------

struct SdCard {
    bool Read(const char* path, char* to, size_t most, size_t& n) { return base::ReadWhole(path, to, most, n); }
    bool Write(const char* path, const char* from, size_t n) { return base::WriteWhole(path, from, n); }
    bool Move(const char* from, const char* to) { return base::MoveFile(from, to); }
    bool Remove(const char* path) { return base::RemoveFile(path); }
    void Folder(const char* path) { base::MakeFolder(path); }
    template <typename F> void List(const char* folder, F&& f) {
        base::ListFiles(folder, [](void* to, const char* name) { (*static_cast<F*>(to))(name); }, &f);
    }
};

inline void LoadPresets() {
    SdCard sd;
    PresetFiles<SdCard>(sd).Load(g_Menu.presets);
    base::Log("Menu: %u preset(s) in %s, last used settings %s", g_Menu.presets.count, kPresetFolder, g_Menu.presets.hasLast ? "read" : "not there yet");
}
inline void SavePresets() {
    SdCard sd;
    const PresetChange c = g_Menu.TakeChange();
    if (c.kind == PresetChange::None) return;
    const bool ok = PresetFiles<SdCard>(sd).Follow(c);
    if (!ok) g_Menu.Note("Could not write to the SD card", true);
    base::Log("Menu: preset change %u '%s' %s", static_cast<unsigned>(c.kind), c.name, ok ? "done" : "FAILED");
}

// ---- spoiler log ----------------------------------------------------------

// Asked for when a run starts or is loaded; written by the draw callback, once
// per seed and settings. That stalls one frame of the loading screen.
inline uint32_t g_SpoilerAsked = 0;
inline void AskSpoiler() { __atomic_store_n(&g_SpoilerAsked, 1u, __ATOMIC_RELEASE); }

// The game's English names, read once. They point into the same scratch memory
// as the font (LoadFont), which nothing else uses after that; its first part
// holds the game's file while they are read, later the spoiler log.
inline Spoiler::Names g_Names;
// One of the game's own files; path as the game names it, from the top.
inline bool ReadGameFile(const char* path, uint8_t* to, uint32_t most, size_t& n) {
    return base::ReadWhole(Str<128>().Add("content:/").Add(path).s, to, most, n);
}
inline void EnsureNames() {
    static bool s_Tried = false;
    if (s_Tried) return;
    s_Tried = true;
    uint8_t* pack = base::screen::Scratch();
    for (const auto& p : Spoiler::kPacks) {
        size_t n = 0;
        if (!ReadGameFile(p[0], pack, Spoiler::kPackMax, n) || n <= 16 || n >= Spoiler::kPackMax) continue;
        if (Spoiler::LoadNames(g_Names, {pack, static_cast<uint32_t>(n)}, p[1], pack + Spoiler::kPackMax, Spoiler::kMessageMax)) break;
    }
}

inline void WriteSpoiler() {
    static Str<128> s_Last;
    const Run& r = CurrentRun();
    if (!r.active) return;
    const Str<128> file = Spoiler::FileName(r);
    if (Eq(file.s, s_Last.s)) return;
    EnsureNames();
    // The names are read; what they were unpacked from makes room for the text.
    char* text = reinterpret_cast<char*>(base::screen::Scratch());
    const uint32_t n = Spoiler::Write(r, g_Names, text, Spoiler::kPackMax);
    Str<192> path; path.Add(kSpoilerFolder);
    base::MakeFolder(kFolder); base::MakeFolder(path.s);
    path.Ch('/').Add(file.s);
    const bool ok = n && base::WriteWhole(path.s, text, n);
    if (ok) s_Last = file;
    base::Log("Spoiler: %s %s (%u bytes, names %s)", path.s, ok ? "written" : "NOT written", n, g_Names.ok ? "from the game" : "internal");
}

// ---- drawing --------------------------------------------------------------

// As soon as the game's files can be read: file, archive and atlas are unpacked in the scratch memory.
inline void LoadFont() {
    constexpr uint32_t kFileMax = 1u << 20, kArcMax = 5u << 20;
    static_assert(base::screen::kScratchSize >= kFileMax + kArcMax + Ui::kAtlasW * Ui::kAtlasH * 4);
    static_assert(base::screen::kTextureWidth == Ui::kAtlasW && base::screen::kTextureHeight == Ui::kAtlasH);
    uint8_t* mem = base::screen::Scratch();
    size_t n = 0;
    const char* files[2] = {"Font/Font_US.sbfarc", "Font/Font_EU.sbfarc"};
    bool ok = false;
    for (int i = 0; i < 2 && !ok; ++i) ok = ReadGameFile(files[i], mem, kFileMax, n) && n > 16 && n < kFileMax;
    uint8_t* atlas = mem + kFileMax + kArcMax;
    Ui::BuildAtlas(g_Fonts, atlas, mem, ok ? static_cast<uint32_t>(n) : 0, mem + kFileMax, kArcMax);
    g_Texture = base::screen::SetTexture(atlas);
    base::Log("Menu: font %s (%u bytes), icons %u, texture %s", g_Fonts.fromGame ? "from the game" : "BUILT-IN FALLBACK",
              static_cast<unsigned>(n), g_Fonts.icons ? 1u : 0u, g_Texture ? "ready" : "FAILED");
}

inline Ui::Pad ReadPad() {
    float x, y; base::pad::LeftStick(x, y);
    auto b = [](Button k) { return base::pad::Held(k); };
    Ui::Pad p{};
    p.up = b(Button::Up) || y > 0.6f; p.down = b(Button::Down) || y < -0.6f;
    p.left = b(Button::Left) || x < -0.6f; p.right = b(Button::Right) || x > 0.6f;
    p.a = b(Button::A); p.b = b(Button::B); p.x = b(Button::X); p.y = b(Button::Y);
    p.l = b(Button::L) || b(Button::ZL); p.r = b(Button::R) || b(Button::ZR);
    p.plus = b(Button::Plus); p.minus = b(Button::Minus);
    return p;
}

inline void Flush() { base::screen::Draw(g_Canvas.Data(), g_Canvas.Count()); }

inline void OnDraw(base::screen::Size) {
    g_DrawTicks = g_DrawTicks + 1;
    static bool s_FontTried = false;
    if (!s_FontTried && base::FilesReady()) { s_FontTried = true; LoadFont(); }
    if (!g_Texture) return;
    if (Phase() == kOpen) {
        base::pad::HideAll(16);
        const Ui::Result r = g_Menu.Tick(ReadPad(), Tick());
        const Ui::Sfx s = g_Menu.TakeSound();
        if (s != Ui::Sfx::None) __atomic_store_n(&g_Sound, static_cast<uint32_t>(s), __ATOMIC_RELEASE);
        SavePresets();
        g_Canvas.Begin(&g_Fonts);
        g_Menu.Draw(g_Canvas);
        Flush();
        if (r != Ui::Result::Open) SetPhase(r == Ui::Result::Start ? kStart : kBack);
        return;
    }
    if (__atomic_exchange_n(&g_SpoilerAsked, 0u, __ATOMIC_ACQ_REL)) WriteSpoiler();
    if (Challenges::GameOverShown()) {
        g_Canvas.Begin(&g_Fonts);
        Ui::DrawToast(g_Canvas, "Permadeath", "This run is over. Both choices lead to the title screen.", 1.0f, true);
        Flush();
        return;
    }
    const uint32_t left = __atomic_load_n(&g_ToastLeft, __ATOMIC_ACQUIRE);
    if (!left) return;
    static uint32_t s_LastSeq = 0;
    const uint32_t seq = PosHud::impl::g_TickSeq;
    if (seq == s_LastSeq) return;          // no Link yet: still loading
    s_LastSeq = seq;
    g_Canvas.Begin(&g_Fonts);
    Ui::DrawToast(g_Canvas, g_Toast.title.s, g_Toast.line.s, left < 30 ? static_cast<float>(left) / 30.0f : 1.0f, g_Toast.warn);
    Flush();
    uint32_t expect = left;                // a new message may have replaced this one
    __atomic_compare_exchange_n(&g_ToastLeft, &expect, left - 1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

// ---- sounds (game thread) -------------------------------------------------


// screen: a UI screen to play it through, or 0 for the system sounds only.
inline void PlaySound(uintptr_t screen, Ui::Sfx s) {
    struct Names { const char* ui; const char* system; };
    static constexpr Names kNames[] = {
        {nullptr, nullptr},
        {"mc_CursorMove", "TitleCursorMove"}, {"mc_Decide", "TitleCursorDecide"}, {"mc_Cancel", "TitleCursorDecide"},
        {"mc_PageSlide", "TitleCursorMove"}, {"mc_GameStart", "GameStart"}, {"mc_WindowClose", "TitleCursorMove"},
        {"mc_CursorMove", "TitleCursorMove"},
    };
    const unsigned i = static_cast<unsigned>(s);
    if (!i || i >= sizeof(kNames) / sizeof(kNames[0])) return;
    static bool s_Logged[sizeof(kNames) / sizeof(kNames[0])] = {};
    bool ui = false, sys = false;
    // eui::Screen::invokeSoundLink2Event_ (0xde0888): user = *(*(screen+0xf0) + 8).
    const uintptr_t link = screen ? *reinterpret_cast<const uintptr_t*>(screen + game::in->screen.sound) : 0;
    const uintptr_t user = Plausible(link) ? *reinterpret_cast<const uintptr_t*>(link + 8) : 0;
    if (Plausible(user)) ui = GameCalls::EmitSound(user, kNames[i].ui);
    if (!ui) sys = GameCalls::SystemSound(kNames[i].system);
    if (!s_Logged[i]) {
        s_Logged[i] = true;
        base::Log("Menu: sound '%s' %s", ui ? kNames[i].ui : kNames[i].system, ui ? "ok" : sys ? "ok (system)" : "did not resolve");
    }
}

// ---- the title screen -----------------------------------------------------

// The windows New Game is chosen in. After "Yes" the game leaves them open,
// invisible under the loading screen, still taking the buttons:
// ScreenSystemWindow00::onButtonDownEnd (0xe59948) returns without closing in
// mode 7, and ScreenHardMode goes to a state that does nothing. "No" closes
// them first and then hands control back to the title; Back has to do the same.
struct NewGameWindow { uint32_t index, result, mayClose; const char* name; };
struct NewGameWindows { NewGameWindow all[2]; };
inline NewGameWindows AllNewGameWindows() { return {{
    {game::in->screenMgr.window, 0, 0, "New Game question"},     // its result was already taken by the title
    // Its "No" stores result 7 (0xe14378), read by the title as cancelled. Its close (0xe136e8)
    // does nothing unless mayClose is set: by a finished button press, cleared on every page change.
    {game::in->screenMgr.masterMode, game::in->masterMode.result, game::in->masterMode.mayClose, "Master Mode window"},
}}; }
inline uintptr_t WindowScreen(uint32_t index) {
    // As ScreenTitle::onUpdate finds them (0xe5f4a0): in ScreenMgr's list.
    const uintptr_t mgr = *reinterpret_cast<const uintptr_t*>(base::At(game::at->var_ScreenMgr));
    if (!Plausible(mgr) || *reinterpret_cast<const uint32_t*>(mgr + game::in->screenMgr.count) <= index) return 0;
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(mgr + game::in->screenMgr.screens);
    const uintptr_t screen = Plausible(list) ? reinterpret_cast<const uintptr_t*>(list)[index] : 0;
    return Plausible(screen) ? screen : 0;
}
// eui::Screen: 0 closed, 1 opening, 2 open, 3 closing (isOpened 0xf6e08c, isOpening 0xf6e0a4).
inline uint32_t WindowState(uintptr_t screen) { return *reinterpret_cast<const uint8_t*>(screen + game::in->screen.state); }

inline void CloseNewGameWindows() {
    const NewGameWindows windows = AllNewGameWindows();
    for (const NewGameWindow& w : windows.all) {
        const uintptr_t screen = WindowScreen(w.index);
        const uint32_t state = screen ? WindowState(screen) : 0;
        if (state != 1 && state != 2) continue;
        if (w.result) *reinterpret_cast<int32_t*>(screen + w.result) = 7;
        if (w.mayClose) *reinterpret_cast<uint8_t*>(screen + w.mayClose) = 1;
        using CloseFn = void (*)(uintptr_t, int);      // called with -1 as for "No"
        reinterpret_cast<CloseFn>((*reinterpret_cast<const uintptr_t* const*>(screen))[game::in->screen.close / 8])(screen, -1);
        base::Log("Menu: closing the %s (state %u)", w.name, state);
    }
}
inline bool NewGameWindowsClosed() {
    const NewGameWindows windows = AllNewGameWindows();
    for (const NewGameWindow& w : windows.all) {
        const uintptr_t screen = WindowScreen(w.index);
        if (screen && WindowState(screen) != 0) return false;
    }
    return true;
}

inline bool g_InTitle = false, g_Caught = false, g_HardMode = false;
inline bool g_AtTitle = false;             // no save loaded since the title screen
inline uint64_t g_TitleSeen = 0;           // when it was last there. It goes on for a moment after a save is loaded
inline bool g_NewGame = false;             // started from the menu, nothing saved yet ...
inline uint32_t g_NewGameSeq = 0;          // ... and Link's tick count at that moment
inline uint32_t g_DrawSeen = 0, g_NoDraw = 0;

// Counts title updates since the last drawn frame. A few are normal (the two
// run on different threads); a long run of them means drawing has stopped.
inline void WatchDrawing() {
    const uint32_t t = g_DrawTicks;
    if (t == g_DrawSeen) ++g_NoDraw; else { g_NoDraw = 0; g_DrawSeen = t; }
}
inline bool CanShow() { return g_Texture && g_DrawTicks && g_NoDraw < 60; }

inline void (*g_OnNewRun)() = nullptr;     // welcome_host.hpp

inline void StartRun(const Values& v, const char* seed) {
    BuildRun(SpareRun(), v, seed, static_cast<uint32_t>(Mix64(Tick() ^ Fnv64(seed))));
    Enemies::Prepare(SpareRun().values, SpareRun().seed);
    Stats::Prepare(SpareRun().values, SpareRun().seed, SpareRun().logic);
    PublishRun();
    Events::Refresh();
    Entrances::Reset();
    Challenges::OnNewRun();
    if (g_OnNewRun) g_OnNewRun();
    g_NewGame = true; g_AtTitle = false;
    g_NewGameSeq = PosHud::impl::g_TickSeq;
    g_OpaqueSize = 0;
    const Run& r = CurrentRun();
    AskSpoiler();
    const int p = r.placement.paragliderChest;
    base::Log("Run: NEW GAME version %s, seed '%s', race code %s", VersionText(r.version).s, r.seedText, RaceCode(r.values, r.seed).s);
    base::Log("Run: Paraglider %s (chest %u), Old Man gives %s", p >= 0 ? "in a chest" : "with the Old Man",
              p >= 0 ? kChests[p].hash : 0u, r.placement.oldMan < kItemCount ? kItemNames[r.placement.oldMan] : "(vanilla)");
    for (unsigned i = 0; i < kSettingCount; ++i) base::Log("Run:   %s = %d", kSettings[i].key, r.values.v[i]);
}

inline void OpenMenu() {
    static bool s_Loaded = false;
    if (!s_Loaded) { s_Loaded = true; LoadPresets(); }
    DlcCheck::Update();
    g_Menu.Open(Tick());
    SetPhase(kOpen);
}

inline base::Hook<void(bool hard)> ResetForNewGameHook;
inline void OnResetForNewGame(bool hard) {
    if (g_InTitle && CanShow()) { g_Caught = true; g_HardMode = hard; return; }
    if (g_InTitle) {
        base::Log("Menu: can't be shown (texture %u) - starting with the last used settings", g_Texture ? 1u : 0u);
        LoadPresets();
        DlcCheck::Update();
        g_Menu.Open(Tick());
        StartRun(g_Menu.edit, g_Menu.seed.s);
    }
    if (ResetForNewGameHook.original) ResetForNewGameHook.original(hard);
}

// 1.0.0: onUpdate has the reset in itself, SaveSystem::reset and then "what it does next" = 6 (0x97d1a4). So the
// first is hooked and the second put back when onUpdate is done. resetSaveSystemForNewGame has both, for Start Game.
inline base::Hook<void(uintptr_t saves, bool b)> SaveResetHook;
inline uintptr_t g_Saves = 0;                  // set while the second has to be put back
inline uint32_t g_SavesNext = 0;
inline void OnSaveReset(uintptr_t saves, bool b) {
    if (g_InTitle && !b) {
        g_Saves = saves;
        g_SavesNext = *reinterpret_cast<const uint32_t*>(saves + game::in->saves.next);
        OnResetForNewGame(false);
        if (g_Caught) return;
        g_Saves = 0;
    }
    SaveResetHook.original(saves, b);
}
inline void ResetForNewGame() {
    if (ResetForNewGameHook.original) ResetForNewGameHook.original(g_HardMode);
    else base::Call<void()>(game::at->resetSaveSystemForNewGame)();
}
// What the title does when it hears "No".
inline void NewGameCancelled(uintptr_t s) {
    if (game::Has(game::at->ScreenTitle_newGameCancelled)) { base::Call<void(uintptr_t)>(game::at->ScreenTitle_newGameCancelled)(s); return; }
    const uintptr_t root = *reinterpret_cast<const uintptr_t*>(s + 0x38);        // 1.0.0 0x97d184: it takes the buttons again
    if (Plausible(root)) *reinterpret_cast<uint32_t*>(root + 0x38) |= 2;
    *reinterpret_cast<int32_t*>(s + game::in->title.step) = -1;
    *reinterpret_cast<int32_t*>(s + game::in->title.stepToo) = -1;
}

inline base::Hook<void(void* screen)> TitleUpdateHook;
inline void OnTitleUpdate(void* screen) {
    const uintptr_t s = reinterpret_cast<uintptr_t>(screen);
    const uint32_t phase = Phase();
    static unsigned s_Release = 0;
    WatchDrawing();

    const uint32_t snd = __atomic_exchange_n(&g_Sound, 0u, __ATOMIC_ACQ_REL);
    if (snd) PlaySound(s, static_cast<Ui::Sfx>(snd));

    if (phase == kOpen) {
        base::pad::HideAll(16);
        if (g_NoDraw < 180) return;
        base::Log("Menu: drawing stopped - closing");
        SetPhase(kBack);
        return;
    }
    if (phase == kStart) {
        SetPhase(kClosed);
        StartRun(g_Menu.edit, g_Menu.seed.s);
        ResetForNewGame();
        *reinterpret_cast<int32_t*>(s + game::in->title.slot) = 0;
        *reinterpret_cast<uint8_t*>(s + game::in->title.done) = 1;   // seen by the title state before the next onUpdate
        return;
    }
    if (phase == kBack) {
        SetPhase(kClosed);
        s_Release = 120;
        CloseNewGameWindows();
        NewGameCancelled(s);
        base::Log("Menu: closed, back to the title screen");
    }
    if (s_Release) {                   // no input for the title until the press and the window are gone
        const Ui::Pad p = ReadPad();
        const bool closed = NewGameWindowsClosed();
        const bool wait = p.a || p.b || p.plus || !closed;
        if (!wait || s_Release == 1) base::Log("Menu: title screen has control again (window %s)", closed ? "closed" : "STILL OPEN");
        s_Release = wait ? s_Release - 1 : 0;
        if (s_Release) base::pad::HideAll(4);
    }

    g_NewGame = false; g_AtTitle = true;   // whatever ran before is over
    __atomic_store_n(&g_TitleSeen, Tick(), __ATOMIC_RELAXED);
    Challenges::OnTitle();
    g_InTitle = true; g_Caught = false;
    TitleUpdateHook.original(screen);
    g_InTitle = false;
    if (g_Caught) {
        if (g_Saves) *reinterpret_cast<uint32_t*>(g_Saves + game::in->saves.next) = g_SavesNext;
        g_Saves = 0;
        *reinterpret_cast<uint8_t*>(s + game::in->title.done) = 0;
        *reinterpret_cast<int32_t*>(s + game::in->title.slot) = -1;
        base::Log("Menu: New Game chosen (master mode %u) - holding it, menu open", g_HardMode ? 1u : 0u);
        OpenMenu();
    }
}

}  // namespace impl

inline void Init() {
    base::screen::OnFrame(impl::OnDraw);
    if (game::Has(game::at->SaveSystem_reset)) impl::SaveResetHook.Set(game::at->SaveSystem_reset, impl::OnSaveReset);
    else impl::ResetForNewGameHook.Set(game::at->resetSaveSystemForNewGame, impl::OnResetForNewGame);
    impl::TitleUpdateHook.Set(game::at->ScreenTitle_onUpdate, impl::OnTitleUpdate);
}

#else
inline void Init() {}
#endif

}  // namespace Rando::TitleMenu
