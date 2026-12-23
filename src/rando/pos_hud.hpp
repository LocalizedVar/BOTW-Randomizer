#pragma once
// Player position readout (setting position_hud), top-left of the screen.
//
// Position: the translation column of ksys::act::Actor::mMtx (0x398 on 1.5.0,
// so +0x3a4 / +0x3b4 / +0x3c4). On 1.9.0 the aligned-use vote keeps all three
// (64% / 79% / 66%, exefs-work/tools/fieldmap.py), as Actor+0x640 was kept.
// The player pointer comes from the per-frame Player::updateMtxFromPhysics hook
// (player.hpp, port row 0x873374): it is read on the game thread inside that
// hook and copied out; the draw callback only reads the copy. If the hook has
// not run for a while (loading, title screen) the readout hides itself.
//
// Also here, for the debug menu: reading map markers and moving Link.
// Markers (pins and stamps) are the GameData flag
// MapApp_MapIconPos (vector3f array, hash 0xea9def3f; an empty slot holds
// x = -100000), read straight from ksys::gdt::TriggerParam: Vec3f array flags
// at +0x108 (count) / +0x110 (Buffer* list, Buffer = {u32 n; Flag** at +8}),
// the same on 1.5.0 and 1.9.0 (getVec3fFlag(int,int) 0xdf266c / 0x1144ae8 is
// byte-identical). Flag vtable: +0x10 getHash, +0x98 getValueRef (both builds'
// save code use these slots). The TriggerParam is *(*(gdt::Manager + 0xbe0));
// Manager::sInstance is reached through the GOT slot 0x2578fe0 on 1.5.0, and
// is the variable at 0x1e3b188 on 1.9.0 (getF32ByKey 0x8ff2d4 / 0xd3a170).
// The move is the player's own setMtx (uking::act::Player::setMtx, 1.5.0
// 0x867838, 1.9.0 0xcd6014: vtable slot 85 in both, all 7 callees matched)
// with (mtx, true, true), the arguments Player::respawnAtRestartPos uses; it is
// called through the vtable and only if that slot is the ported address.
#include <cstdint>
#include <wiixlaunch.hpp>
#include "../graphics/text.hpp"
#include "../game/player.hpp"
#include "../game/controller.hpp"
#include "challenges.hpp"
#include "entrance_hooks.hpp"
#include "events.hpp"
#include "settings.hpp"

namespace WiiXLaunch::BotW::Rando::PosHud {

#if WIIXL_SWITCH

namespace impl {

inline float g_Pos[3] = {};
inline volatile uint32_t g_TickSeq = 0;
inline bool g_Valid = false;

inline bool Sane(float v) { return v == v && v > -20000.0f && v < 20000.0f; }

// ---- debug warp -----------------------------------------------------------

constexpr uint32_t kMapIconPosHash = 0xea9def3fu;
inline char g_Status[64] = {};
inline volatile uint32_t g_StatusFrames = 0;

inline bool Ptr(uintptr_t p) { return p >= 0x1000000 && p < 0x8000000000ull && (p & 7) == 0; }

inline uintptr_t TriggerParam() {
    uintptr_t mgr = 0;
    if (WiiXLaunch::Port::IsReferenceBuild()) {
        const uintptr_t got = WiiXLaunch::ResolveTargetRaw(0x2578fe0);
        const uintptr_t var = *reinterpret_cast<const uintptr_t*>(got);
        if (!Ptr(var)) return 0;
        mgr = *reinterpret_cast<const uintptr_t*>(var);
    } else {
        const char* n = WiiXLaunch::GameVersion::Name();
        if (!n || __builtin_strcmp(n, "1.9.0") != 0) return 0;
        mgr = *reinterpret_cast<const uintptr_t*>(WiiXLaunch::ResolveTargetRaw(0x1e3b188));
    }
    if (!Ptr(mgr)) return 0;
    const uintptr_t ref = *reinterpret_cast<const uintptr_t*>(mgr + 0xbe0);
    if (!Ptr(ref)) return 0;
    const uintptr_t tp = *reinterpret_cast<const uintptr_t*>(ref);
    return Ptr(tp) ? tp : 0;
}

using GetHashFn = uint32_t (*)(void*);
using GetVec3RefFn = float* (*)(void*);

// Fills out[] with the markers' positions; returns how many.
inline unsigned ReadMarkers(float (*out)[3], unsigned max) {
    const uintptr_t tp = TriggerParam();
    if (!tp) return 0;
    const int32_t count = *reinterpret_cast<const int32_t*>(tp + 0x108);
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(tp + 0x110);
    if (count <= 0 || count > 4096 || !Ptr(list)) return 0;
    for (int32_t i = 0; i < count; ++i) {
        const uintptr_t buf = *reinterpret_cast<const uintptr_t*>(list + 8 * i);
        if (!Ptr(buf)) continue;
        const uint32_t n = *reinterpret_cast<const uint32_t*>(buf);
        const uintptr_t flags = *reinterpret_cast<const uintptr_t*>(buf + 8);
        if (!n || n > 4096 || !Ptr(flags)) continue;
        void* f0 = *reinterpret_cast<void* const*>(flags);
        if (!Ptr(reinterpret_cast<uintptr_t>(f0))) continue;
        const uintptr_t vt = *reinterpret_cast<const uintptr_t*>(f0);
        if (!Ptr(vt) || reinterpret_cast<GetHashFn>(*reinterpret_cast<const uintptr_t*>(vt + 0x10))(f0) != kMapIconPosHash)
            continue;
        unsigned k = 0;
        for (uint32_t j = 0; j < n && k < max; ++j) {
            void* f = *reinterpret_cast<void* const*>(flags + 8 * j);
            if (!Ptr(reinterpret_cast<uintptr_t>(f))) continue;
            const uintptr_t fvt = *reinterpret_cast<const uintptr_t*>(f);
            const float* v = reinterpret_cast<GetVec3RefFn>(*reinterpret_cast<const uintptr_t*>(fvt + 0x98))(f);
            if (!v || !(v[0] > -90000.0f) || !Sane(v[0]) || !Sane(v[1]) || !Sane(v[2])) continue;
            out[k][0] = v[0]; out[k][1] = v[1]; out[k][2] = v[2];
            ++k;
        }
        return k;
    }
    return 0;
}

using PlayerSetMtxFn = void (*)(void* player, const float* mtx34, bool setActorMtx, bool resetPhysics);

inline bool SetPlayerMtx(void* player, const float* mtx, bool reset) {
    const uintptr_t want = WiiXLaunch::ResolveTarget(0x00867838);  // uking::act::Player::setMtx
    const uintptr_t vt = *reinterpret_cast<const uintptr_t*>(player);
    if (!want || !Ptr(vt)) return false;
    const uintptr_t fn = *reinterpret_cast<const uintptr_t*>(vt + 85 * 8);
    if (fn != want) return false;
    reinterpret_cast<PlayerSetMtxFn>(fn)(player, mtx, true, reset);
    return true;
}

inline void SetStatus(const char* msg) {
    unsigned i = 0;
    for (; msg[i] && i < sizeof(g_Status) - 1; ++i) g_Status[i] = msg[i];
    g_Status[i] = '\0';
    g_StatusFrames = 150;
}

// The in-game menus' share of the frame: debug_host.hpp, hint_host.hpp, abilities.hpp, win.hpp.
inline void (*g_OnTick[4])(uintptr_t player) = {};

inline void OnPlayerTick() {
    const uintptr_t p = reinterpret_cast<uintptr_t>(::WiiXLaunch::BotW::impl::RawPlayerRef());
    if (!p) return;
    const float x = *reinterpret_cast<const float*>(p + 0x3a4);
    const float y = *reinterpret_cast<const float*>(p + 0x3b4);
    const float z = *reinterpret_cast<const float*>(p + 0x3c4);
    g_Valid = Sane(x) && Sane(y) && Sane(z);
    if (g_Valid) { g_Pos[0] = x; g_Pos[1] = y; g_Pos[2] = z; }
    g_TickSeq = g_TickSeq + 1;
    Events::Tick();
    Challenges::Tick();
    Entrances::Tick();
    for (auto* f : g_OnTick) if (f && g_Valid) f(p);
}

// "-1032.4" style: sign, integer part, one decimal.
inline void AppendFixed1(char* buf, int& n, float v) {
    if (v < 0) { buf[n++] = '-'; v = -v; }
    unsigned tenths = static_cast<unsigned>(v * 10.0f + 0.5f);
    unsigned whole = tenths / 10;
    char digits[12]; int d = 0;
    do { digits[d++] = static_cast<char>('0' + whole % 10); whole /= 10; } while (whole);
    while (d) buf[n++] = digits[--d];
    buf[n++] = '.';
    buf[n++] = static_cast<char>('0' + tenths % 10);
}

inline void OnDraw(NVN::CommandBuffer* cmdBuf, void* dst, int width, int height) {
    static uint32_t s_LastSeq = 0, s_Stale = 0;
    const uint32_t seq = g_TickSeq;
    if (seq != s_LastSeq) { s_LastSeq = seq; s_Stale = 0; } else if (s_Stale < 1000) ++s_Stale;
    if (s_Stale > 30 || !g_Valid || !Text::Ready()) return;
    const bool showPos = Active(Id::PositionHud) != 0;
    if (!showPos && !g_StatusFrames) return;

    char line[64]; int n = 0;
    const char* labels[3] = {"X ", "  Y ", "  Z "};
    for (int i = 0; i < 3; ++i) {
        for (const char* l = labels[i]; *l; ++l) line[n++] = *l;
        AppendFixed1(line, n, g_Pos[i]);
    }
    line[n] = '\0';
    const float scale = height >= 1000 ? 4.0f : 3.0f;
    if (showPos) Text::DrawShadowed(cmdBuf, dst, width, height, 24.0f, 24.0f, line, scale, 1.0f, 0.92f, 0.45f);
    if (g_StatusFrames) {
        g_StatusFrames = g_StatusFrames - 1;
        Text::DrawShadowed(cmdBuf, dst, width, height, 24.0f, 24.0f + 11.0f * scale, g_Status, scale * 0.75f,
                           0.6f, 0.9f, 1.0f);
    }

    static bool s_Logged = false;
    if (!s_Logged) {
        s_Logged = true;
        WIIXL_LOG("PosHud: first readout '%s' (%dx%d)", line, width, height);
    }
}

}  // namespace impl

inline void Init() {
    Text::Init();
    Player::Init();
    Controller::Init();
    ::WiiXLaunch::BotW::impl::TickCallbackRef() = impl::OnPlayerTick;
    NVN::RegisterDrawCallback(impl::OnDraw);
    WIIXL_LOG("PosHud: player tick + draw callback registered");
}

#else
inline void Init() {}
#endif

}  // namespace WiiXLaunch::BotW::Rando::PosHud
