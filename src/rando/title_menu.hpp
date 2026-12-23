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
#include <wiixlaunch.hpp>
#include <wiixlaunch/time.hpp>
#include "../game/controller.hpp"
#include "../graphics/nvn.hpp"
#include "challenges.hpp"
#include "dlc.hpp"
#include "enemies.hpp"
#include "events.hpp"
#include "menu.hpp"
#include "pos_hud.hpp"
#include "run_state.hpp"
#include "spoiler.hpp"
#include "stats_hooks.hpp"

namespace WiiXLaunch::BotW::Rando::TitleMenu {

#if WIIXL_SWITCH

namespace impl {

using Chests::impl::PlainSafeString;
using Chests::impl::Plausible;
using Chests::impl::kSafeStringVtableSlot;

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
inline NVN::TextureHandle g_Texture = 0;

// The menus opened while playing share the canvas: only one at a time.
inline uint32_t g_ScreenTaken = 0;
inline bool ClaimScreen() { return !__atomic_exchange_n(&g_ScreenTaken, 1u, __ATOMIC_ACQ_REL); }
inline void ReleaseScreen() { __atomic_store_n(&g_ScreenTaken, 0u, __ATOMIC_RELEASE); }

inline uint64_t Tick() { return static_cast<uint64_t>(WiiXLaunch::Time::GetMonotonicTicks()); }
inline bool Is190() {
    const char* n = WiiXLaunch::GameVersion::Name();
    return n && __builtin_strcmp(n, "1.9.0") == 0;
}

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

// ---- presets file ---------------------------------------------------------

inline char g_FileText[kPresetFileMax];

inline void LoadPresets() {
    size_t n = 0;
    const bool ok = FS::ReadFile(kPresetPath, g_FileText, sizeof(g_FileText) - 1, &n) ||
                    FS::ReadFile(kOldPresetPath, g_FileText, sizeof(g_FileText) - 1, &n);
    ParsePresets(g_FileText, ok ? static_cast<unsigned>(n) : 0, g_Menu.presets);
    WIIXL_LOG("Menu: %u preset(s) read from %s%s", g_Menu.presets.count, kPresetPath, ok ? "" : " (no file yet)");
}
inline void SavePresets() {
    const unsigned n = WritePresets(g_Menu.presets, g_FileText, sizeof(g_FileText));
    FS::MakeDir(kFolder);
    const bool ok = n && FS::WriteFile(kPresetPath, g_FileText, n);
    if (!ok) g_Menu.Note("Could not save presets to the SD card", true);
    WIIXL_LOG("Menu: presets %s (%u bytes)", ok ? "saved" : "NOT saved", n);
}

// ---- spoiler log ----------------------------------------------------------

// Asked for when a run starts or is loaded; written by the draw callback, once
// per seed and settings. That stalls one frame of the loading screen.
inline uint32_t g_SpoilerAsked = 0;
inline void AskSpoiler() { __atomic_store_n(&g_SpoilerAsked, 1u, __ATOMIC_RELEASE); }

// The game's English names, read once. They point into the same scratch memory
// as the font (OnNvnReady), which nothing else uses after that; its first part
// holds the game's file while they are read, later the spoiler log.
inline Spoiler::Names g_Names;
inline bool ScratchFree() { return !NVN::impl::g_MeshDepthTextureReady; }
inline void EnsureNames() {
    static bool s_Tried = false;
    if (s_Tried || !ScratchFree()) return;
    s_Tried = true;
    uint8_t* pack = NVN::impl::g_MeshDepthPoolMemory;
    for (const auto& p : Spoiler::kPacks) {
        size_t n = 0;
        if (!FS::ReadFile(p[0], pack, Spoiler::kPackMax, &n) || n <= 16 || n >= Spoiler::kPackMax) continue;
        if (Spoiler::LoadNames(g_Names, {pack, static_cast<uint32_t>(n)}, p[1], pack + Spoiler::kPackMax, Spoiler::kMessageMax)) break;
    }
}

inline void WriteSpoiler() {
    static Str<128> s_Last;
    const Run& r = CurrentRun();
    if (!r.active) return;
    const Str<128> file = Spoiler::FileName(r);
    if (Eq(file.s, s_Last.s)) return;
    namespace N = NVN::impl;
    if (!ScratchFree()) { WIIXL_LOG("Spoiler: no scratch memory - not written"); return; }
    EnsureNames();
    // The names are read; what they were unpacked from makes room for the text.
    char* text = reinterpret_cast<char*>(N::g_MeshDepthPoolMemory);
    const uint32_t n = Spoiler::Write(r, g_Names, text, Spoiler::kPackMax);
    Str<192> path; path.Add(kSpoilerFolder);
    FS::MakeDir(kFolder); FS::MakeDir(path.s);
    path.Ch('/').Add(file.s);
    const bool ok = n && FS::WriteFile(path.s, text, n);
    if (ok) s_Last = file;
    WIIXL_LOG("Spoiler: %s %s (%u bytes, names %s)", path.s, ok ? "written" : "NOT written", n, g_Names.ok ? "from the game" : "internal");
}

// ---- drawing --------------------------------------------------------------

inline void OnNvnReady() {
    // The 10 MB behind NVN::DrawMesh's depth buffer is scratch until the first
    // mesh is drawn (this build draws none): file, archive, then atlas.
    namespace N = NVN::impl;
    constexpr uint32_t kFileMax = 1u << 20, kArcMax = 5u << 20;
    if (N::g_MeshDepthTextureReady) { WIIXL_LOG("Menu: no scratch memory for the font - menu off"); return; }
    uint8_t* mem = N::g_MeshDepthPoolMemory;
    static_assert(sizeof(N::g_MeshDepthPoolMemory) >= kFileMax + kArcMax + Ui::kAtlasW * Ui::kAtlasH * 4);
    size_t n = 0;
    const char* files[2] = {"Font/Font_US.sbfarc", "Font/Font_EU.sbfarc"};
    bool ok = false;
    for (int i = 0; i < 2 && !ok; ++i) ok = FS::ReadFile(files[i], mem, kFileMax, &n) && n > 16 && n < kFileMax;
    uint8_t* atlas = mem + kFileMax + kArcMax;
    Ui::BuildAtlas(g_Fonts, atlas, mem, ok ? static_cast<uint32_t>(n) : 0, mem + kFileMax, kArcMax);
    g_Texture = NVN::CreateTextureRaw(atlas, Ui::kAtlasW * Ui::kAtlasH * 4, Ui::kAtlasW, Ui::kAtlasH, NVN::Format::RGBA8,
                                      NVN::Filter::Linear, NVN::Filter::Linear);
    WIIXL_LOG("Menu: font %s (%u bytes), icons %u, texture %s", g_Fonts.fromGame ? "from the game" : "BUILT-IN FALLBACK",
              static_cast<unsigned>(n), g_Fonts.icons ? 1u : 0u, g_Texture ? "ready" : "FAILED");
}

inline Ui::Pad ReadPad() {
    float x, y; Controller::GetLeftStick(x, y);
    auto b = [](Button k) { return Controller::IsPressed(k); };
    Ui::Pad p{};
    p.up = b(Button::DUp) || y > 0.6f; p.down = b(Button::DDown) || y < -0.6f;
    p.left = b(Button::DLeft) || x < -0.6f; p.right = b(Button::DRight) || x > 0.6f;
    p.a = b(Button::A); p.b = b(Button::B); p.x = b(Button::X); p.y = b(Button::Y);
    p.l = b(Button::L) || b(Button::ZL); p.r = b(Button::R) || b(Button::ZR);
    p.plus = b(Button::Plus); p.minus = b(Button::Minus);
    return p;
}

inline void Flush(NVN::CommandBuffer* cmd, void* dst) {
    constexpr unsigned kChunk = 1800 * 6;  // DrawQuads takes at most a quarter of its ring
    static_assert(sizeof(Ui::Vertex) == sizeof(NVN::TextureVertex));
    static_assert(kChunk * sizeof(Ui::Vertex) <= sizeof(NVN::impl::g_SpriteDataMemory) / 4);
    const NVN::TextureVertex* v = reinterpret_cast<const NVN::TextureVertex*>(g_Canvas.Data());
    for (unsigned i = 0; i < g_Canvas.Count(); i += kChunk) {
        const unsigned left = g_Canvas.Count() - i;
        NVN::DrawQuads(cmd, dst, g_Texture, v + i, left < kChunk ? left : kChunk);
    }
}

inline void OnDraw(NVN::CommandBuffer* cmd, void* dst, int, int) {
    g_DrawTicks = g_DrawTicks + 1;
    if (!g_Texture) return;
    if (Phase() == kOpen) {
        Controller::HoldInputCapture(16);
        const Ui::Result r = g_Menu.Tick(ReadPad(), Tick());
        const Ui::Sfx s = g_Menu.TakeSound();
        if (s != Ui::Sfx::None) __atomic_store_n(&g_Sound, static_cast<uint32_t>(s), __ATOMIC_RELEASE);
        if (g_Menu.presetsDirty) { g_Menu.presetsDirty = false; SavePresets(); }
        g_Canvas.Begin(&g_Fonts);
        g_Menu.Draw(g_Canvas);
        Flush(cmd, dst);
        if (r != Ui::Result::Open) SetPhase(r == Ui::Result::Start ? kStart : kBack);
        return;
    }
    if (__atomic_exchange_n(&g_SpoilerAsked, 0u, __ATOMIC_ACQ_REL)) WriteSpoiler();
    if (Challenges::GameOverShown()) {
        g_Canvas.Begin(&g_Fonts);
        Ui::DrawToast(g_Canvas, "Permadeath", "This run is over. Both choices lead to the title screen.", 1.0f, true);
        Flush(cmd, dst);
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
    Flush(cmd, dst);
    uint32_t expect = left;                // a new message may have replaced this one
    __atomic_compare_exchange_n(&g_ToastLeft, &expect, left - 1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

// ---- sounds (game thread) -------------------------------------------------

struct SoundHandle { void* event; uint32_t id; ~SoundHandle() {} };   // returned through x8, as the game's is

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
    if (Is190()) {
        // eui::Screen::invokeSoundLink2Event_ (0xde0888): user = *(*(screen+0xf0) + 8).
        const uintptr_t link = screen ? *reinterpret_cast<const uintptr_t*>(screen + 0xf0) : 0;
        const uintptr_t user = Plausible(link) ? *reinterpret_cast<const uintptr_t*>(link + 8) : 0;
        if (Plausible(user)) {
            using EmitFn = SoundHandle (*)(uintptr_t, const char*);
            const SoundHandle h = reinterpret_cast<EmitFn>(WiiXLaunch::ResolveTargetRaw(0xf4405c))(user, kNames[i].ui);
            ui = h.event != nullptr;
        }
        const uintptr_t fn = WiiXLaunch::ResolveTarget(0x0105d330), slot = WiiXLaunch::ResolveTarget(kSafeStringVtableSlot);
        if (!ui && fn && slot) {
            const uintptr_t inst = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x1e95920));
            const uintptr_t mgr = Plausible(inst) ? *reinterpret_cast<const uintptr_t*>(inst + 0x40) : 0;
            const PlainSafeString name{*reinterpret_cast<const uintptr_t*>(slot) + 0x10, kNames[i].system};
            using PlayFn = bool (*)(uintptr_t, const PlainSafeString*, void*);
            if (Plausible(mgr)) sys = reinterpret_cast<PlayFn>(fn)(mgr, &name, nullptr);
        }
    }
    if (!s_Logged[i]) {
        s_Logged[i] = true;
        WIIXL_LOG("Menu: sound '%s' %s", ui ? kNames[i].ui : kNames[i].system, ui ? "ok" : sys ? "ok (system)" : "did not resolve");
    }
}

// ---- the title screen -----------------------------------------------------

struct TitleLayout { uint32_t done, state, slot, state2; };
inline const TitleLayout* Layout() {
    static constexpr TitleLayout k150{0x3638, 0x363c, 0x3640, 0x3680};
    static constexpr TitleLayout k190{0x3650, 0x3654, 0x3658, 0x3698};
    if (WiiXLaunch::Port::IsReferenceBuild()) return &k150;
    return Is190() ? &k190 : nullptr;
}

// The windows New Game is chosen in. After "Yes" the game leaves them open,
// invisible under the loading screen, still taking the buttons:
// ScreenSystemWindow00::onButtonDownEnd (0xe59948) returns without closing in
// mode 7, and ScreenHardMode goes to a state that does nothing. "No" closes
// them first and then hands control back to the title; Back has to do the same.
struct NewGameWindow { uint32_t index, result, mayClose; const char* name; };
inline constexpr NewGameWindow kNewGameWindows[] = {
    {0x39, 0, 0, "New Game question"},     // its result was already taken by the title
    // Its "No" stores result 7 (0xe14378), read by the title as cancelled. Its close (0xe136e8)
    // does nothing unless +0x3739 is set: by a finished button press, cleared on every page change.
    {0x31, 0x371c, 0x3739, "Master Mode window"},
};
inline uintptr_t WindowScreen(uint32_t index) {
    // As ScreenTitle::onUpdate finds them (0xe5f4a0): ScreenMgr count +0x28, screens +0x30.
    const uintptr_t mgr = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x1e374b8));
    if (!Plausible(mgr) || *reinterpret_cast<const uint32_t*>(mgr + 0x28) <= index) return 0;
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(mgr + 0x30);
    const uintptr_t screen = Plausible(list) ? reinterpret_cast<const uintptr_t*>(list)[index] : 0;
    return Plausible(screen) ? screen : 0;
}
// eui::Screen +0xfe: 0 closed, 1 opening, 2 open, 3 closing (isOpened 0xf6e08c, isOpening 0xf6e0a4).
inline uint32_t WindowState(uintptr_t screen) { return *reinterpret_cast<const uint8_t*>(screen + 0xfe); }

inline void CloseNewGameWindows() {
    for (const NewGameWindow& w : kNewGameWindows) {
        const uintptr_t screen = WindowScreen(w.index);
        const uint32_t state = screen ? WindowState(screen) : 0;
        if (state != 1 && state != 2) continue;
        if (w.result) *reinterpret_cast<int32_t*>(screen + w.result) = 7;
        if (w.mayClose) *reinterpret_cast<uint8_t*>(screen + w.mayClose) = 1;
        using CloseFn = void (*)(uintptr_t, int);      // vtable +0x30, called with -1 as for "No"
        reinterpret_cast<CloseFn>((*reinterpret_cast<const uintptr_t* const*>(screen))[0x30 / 8])(screen, -1);
        WIIXL_LOG("Menu: closing the %s (state %u)", w.name, state);
    }
}
inline bool NewGameWindowsClosed() {
    for (const NewGameWindow& w : kNewGameWindows) {
        const uintptr_t screen = WindowScreen(w.index);
        if (screen && WindowState(screen) != 0) return false;
    }
    return true;
}

inline bool g_InTitle = false, g_Caught = false, g_HardMode = false;
inline bool g_AtTitle = false;             // no save loaded since the title screen
inline bool g_NewGame = false;             // started from the menu, nothing saved yet ...
inline uint32_t g_NewGameSeq = 0;          // ... and Link's tick count at that moment
inline uint32_t g_DrawSeen = 0, g_NoDraw = 0;

// Counts title updates since the last drawn frame. A few are normal (the two
// run on different threads); a long run of them means drawing has stopped.
inline void WatchDrawing() {
    const uint32_t t = g_DrawTicks;
    if (t == g_DrawSeen) ++g_NoDraw; else { g_NoDraw = 0; g_DrawSeen = t; }
}
inline bool CanShow() { return g_Texture && Layout() && g_DrawTicks && g_NoDraw < 60; }

inline void StartRun(const Values& v, const char* seed) {
    BuildRun(SpareRun(), v, seed, static_cast<uint32_t>(Mix64(Tick() ^ Fnv64(seed))));
    Enemies::Prepare(SpareRun().values, SpareRun().seed);
    Stats::Prepare(SpareRun().values, SpareRun().seed, SpareRun().logic);
    PublishRun();
    Events::Refresh();
    Entrances::Reset();
    Challenges::OnNewRun();
    g_NewGame = true; g_AtTitle = false;
    g_NewGameSeq = PosHud::impl::g_TickSeq;
    g_OpaqueSize = 0;
    const Run& r = CurrentRun();
    AskSpoiler();
    const int p = r.placement.paragliderChest;
    WIIXL_LOG("Run: NEW GAME version %s, seed '%s', race code %s", VersionText(r.version).s, r.seedText, RaceCode(r.values, r.seed).s);
    WIIXL_LOG("Run: Paraglider %s (chest %u), Old Man gives %s", p >= 0 ? "in a chest" : "with the Old Man",
              p >= 0 ? kChests[p].hash : 0u, r.placement.oldMan < kItemCount ? kItemNames[r.placement.oldMan] : "(vanilla)");
    for (unsigned i = 0; i < kSettingCount; ++i) WIIXL_LOG("Run:   %s = %d", kSettings[i].key, r.values.v[i]);
}

inline void OpenMenu() {
    static bool s_Loaded = false;
    if (!s_Loaded) { s_Loaded = true; LoadPresets(); }
    DlcCheck::Update();
    g_Menu.Open(Tick());
    SetPhase(kOpen);
}

WIIXL_HOOK_DEFINE_TRAMPOLINE(ResetForNewGameHook) {
    static void Callback(bool hard) {
        if (g_InTitle && CanShow()) { g_Caught = true; g_HardMode = hard; return; }
        if (g_InTitle) {
            WIIXL_LOG("Menu: can't be shown (texture %u) - starting with the last used settings", g_Texture ? 1u : 0u);
            LoadPresets();
            DlcCheck::Update();
            g_Menu.Open(Tick());
            StartRun(g_Menu.edit, g_Menu.seed.s);
        }
        Orig(hard);
    }
};

WIIXL_HOOK_DEFINE_TRAMPOLINE(TitleUpdateHook) {
    static void Callback(void* screen) {
        const uintptr_t s = reinterpret_cast<uintptr_t>(screen);
        const TitleLayout* L = Layout();
        const uint32_t phase = Phase();
        static unsigned s_Release = 0;
        WatchDrawing();

        const uint32_t snd = __atomic_exchange_n(&g_Sound, 0u, __ATOMIC_ACQ_REL);
        if (snd) PlaySound(s, static_cast<Ui::Sfx>(snd));

        if (phase == kOpen) {
            Controller::HoldInputCapture(16);
            if (g_NoDraw < 180) return;
            WIIXL_LOG("Menu: drawing stopped - closing");
            SetPhase(kBack);
            return;
        }
        if (phase == kStart && L) {
            SetPhase(kClosed);
            StartRun(g_Menu.edit, g_Menu.seed.s);
            ResetForNewGameHook::Orig(g_HardMode);
            *reinterpret_cast<int32_t*>(s + L->slot) = 0;
            *reinterpret_cast<uint8_t*>(s + L->done) = 1;   // seen by the title state before the next onUpdate
            return;
        }
        if (phase == kBack && L) {
            SetPhase(kClosed);
            s_Release = 120;
            if (Is190()) {
                CloseNewGameWindows();
                reinterpret_cast<void (*)(void*)>(WiiXLaunch::ResolveTargetRaw(0xe5e7c0))(screen);
            } else {
                const uintptr_t group = *reinterpret_cast<const uintptr_t*>(s + 0x38);
                if (Plausible(group)) *reinterpret_cast<uint32_t*>(group + 0x38) |= 2;
                *reinterpret_cast<int32_t*>(s + L->state) = -1;
                *reinterpret_cast<int32_t*>(s + L->state2) = -1;
            }
            WIIXL_LOG("Menu: closed, back to the title screen");
        }
        if (s_Release) {                   // no input for the title until the press and the window are gone
            const Ui::Pad p = ReadPad();
            const bool closed = !Is190() || NewGameWindowsClosed();
            const bool wait = p.a || p.b || p.plus || !closed;
            if (!wait || s_Release == 1) WIIXL_LOG("Menu: title screen has control again (window %s)", closed ? "closed" : "STILL OPEN");
            s_Release = wait ? s_Release - 1 : 0;
            if (s_Release) Controller::HoldInputCapture(4);
        }

        g_NewGame = false; g_AtTitle = true;   // whatever ran before is over
        Challenges::OnTitle();
        g_InTitle = true; g_Caught = false;
        Orig(screen);
        g_InTitle = false;
        if (g_Caught && L) {
            *reinterpret_cast<uint8_t*>(s + L->done) = 0;
            *reinterpret_cast<int32_t*>(s + L->slot) = -1;
            WIIXL_LOG("Menu: New Game chosen (master mode %u) - holding it, menu open", g_HardMode ? 1u : 0u);
            OpenMenu();
        }
    }
};

}  // namespace impl

inline void Init() {
    Controller::Init();
    NVN::OnInitialized(impl::OnNvnReady);
    NVN::RegisterDrawCallback(impl::OnDraw);
    impl::ResetForNewGameHook::Install(0x00a6b178, 0);
    impl::TitleUpdateHook::Install(0x00a6a3f0, 0);
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::TitleMenu
