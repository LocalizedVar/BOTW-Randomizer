#pragma once
// Win conditions (setting win_conditions): Ganon can't be fought until all the
// chosen ones are met. Until then, whoever comes near his Sanctum is sent back to the
// Shrine of Resurrection by fast travel.
//
// The fight starts when Link gets within 25 m of the middle of the Sanctum, near its
// floor (EventTag HyruleCastle<BossRoom0>), or by falling into the arena below, which
// opens during that event. No chest and no Korok is inside the closed off area.
#include <cstdint>
#include "entrances.hpp"
#include "notice.hpp"
#include "run_state.hpp"

namespace Rando::Win {

inline constexpr unsigned kConditions = 4;
struct Condition { int bit; const char* name; int need; };
inline constexpr Condition kList[kConditions] = {
    {Val::WinBeasts, "Divine Beasts", static_cast<int>(kBeastCount)},
    {Val::WinChampions, "Champion Abilities", static_cast<int>(kBeastCount)},
    {Val::WinMemories, "Memories", 13},
    {Val::WinSword, "Master Sword", 1},
};
struct Progress { int have[kConditions]; };

inline bool Needs(const Values& v, unsigned i) { return (v[Id::WinConditions] & kList[i].bit) != 0; }
inline bool Any(const Values& v) { return v[Id::WinConditions] != 0; }
inline bool Met(const Values& v, const Progress& p) {
    for (unsigned i = 0; i < kConditions; ++i) if (Needs(v, i) && p.have[i] < kList[i].need) return false;
    return true;
}
// "Divine Beasts 2/4     Memories 5/13"
inline Str<112> Describe(const Values& v, const Progress& p) {
    Str<112> s;
    for (unsigned i = 0; i < kConditions; ++i) {
        if (!Needs(v, i)) continue;
        if (s.n) s.Add(Notice::kPart);
        s.Add(kList[i].name).Ch(' ').Num(p.have[i]).Ch('/').Num(kList[i].need);
    }
    return s;
}

inline constexpr float kSanctum[3] = {-254, 297, -1061};
inline float AwayFrom(const float* at) {               // the distance on the map, squared
    const float x = at[0] - kSanctum[0], z = at[2] - kSanctum[2];
    return x * x + z * z;
}
inline bool Forbidden(const float* at) {
    const float d2 = AwayFrom(at), y = at[1] - kSanctum[1];
    return (y > -11 && y < 33 && d2 < 38.0f * 38.0f) || (y > -117 && y <= -11 && d2 < 55.0f * 55.0f);
}
// In front of the Shrine of Resurrection, where the game's own map point StartPoint_Start is.
inline constexpr float kOutside[3] = {-1102.17f, 235.49f, 1880.04f};

}  // namespace Rando::Win

#if SWITCH_BUILD
#include "../base/log.hpp"
#include "../base/pad.hpp"
#include "debug_host.hpp"
#include "pouch.hpp"
#endif

namespace Rando::Win {

#if SWITCH_BUILD

namespace impl {

inline bool HasAbilityOf(unsigned beast) {                       // its Champion's
    static constexpr const char* kStronger[kBeastCount] = {      // what the DLC turns the abilities into
        "Obj_DLC_HeroSoul_Rito", "Obj_DLC_HeroSoul_Zora", "Obj_DLC_HeroSoul_Goron", "Obj_DLC_HeroSoul_Gerudo"};
    return Pouch::Has(kItemNames[kSpecials[3 + beast]]) || Pouch::Has(kStronger[beast]);
}
inline Progress Look() {
    Progress p{};
    const unsigned cleared = Entrances::ClearedBeasts();
    for (unsigned b = 0; b < kBeastCount; ++b) {
        p.have[0] += (cleared >> b & 1) != 0 || Pouch::Has(kItemNames[kFirstSoul + b]);
        p.have[1] += HasAbilityOf(b);
    }
    for (unsigned m = 126; m <= 138; ++m) p.have[2] += Entrances::impl::Flag(Str<32>().Add("IsPlayed_Demo").Num(m).Add("_0").s);
    // It never leaves the inventory again; the flag stays, should it be out of power.
    p.have[3] = Pouch::Has("Weapon_Sword_070") || Entrances::impl::Flag("IsGet_Weapon_Sword_070");
    return p;
}

inline void SendAway(uintptr_t player, bool travel) {
    base::pad::HideAll(20);
    if (!travel || !DebugHost::impl::Travel(kOutside)) DebugHost::impl::MoveAndHold(player, kOutside, 90);
}

// Once per frame while Link exists and the game isn't paused.
inline void OnTick(uintptr_t player) {
    static uint32_t s_Run = ~0u;
    static unsigned s_Look = 0, s_Quiet = 0, s_Tell = 0;
    static float s_From = 0;
    static Progress s_Now = {};
    const Run& r = CurrentRun();
    if (!r.active || !Any(r.values)) { s_Run = ~0u; s_Tell = 0; return; }

    const uint32_t index = g_RunIndex.load(std::memory_order_acquire);
    if (index != s_Run || ++s_Look >= 30) {
        const Progress p = Look();
        bool more = false;
        for (unsigned i = 0; i < kConditions; ++i) more |= Needs(r.values, i) && p.have[i] > s_Now.have[i];
        if (more && index == s_Run) {
            Notice::Show(Met(r.values, p) ? "The way to Ganon is open." : "You are one step closer to Ganon.", Describe(r.values, p).s, 240);
            base::Log("Win: %d %d %d %d", p.have[0], p.have[1], p.have[2], p.have[3]);
        }
        s_Run = index; s_Look = 0; s_Now = p;
    }

    if (s_Quiet) --s_Quiet;
    // He is told once he is there: what is said while he travels, nobody sees.
    if (s_Tell && AwayFrom(PosHud::impl::g_Pos) > 200.0f * 200.0f && --s_Tell == 0)
        Notice::Show("You are not yet ready to face Ganon.", Describe(r.values, s_Now).s, 600);
    if (Met(r.values, s_Now) || !Forbidden(PosHud::impl::g_Pos) || !DebugHost::impl::Overworld()) return;
    const float d2 = AwayFrom(PosHud::impl::g_Pos);
    // Fast travel takes a moment. Should he walk on, it didn't work: move him by hand.
    const bool again = s_Quiet && d2 + 150 < s_From;
    if (s_Quiet && !again) return;
    s_Quiet = 240;
    s_From = d2;
    s_Tell = 45;
    base::Log("Win: sent away from the Sanctum (%d %d %d %d of what is needed)", s_Now.have[0], s_Now.have[1], s_Now.have[2], s_Now.have[3]);
    SendAway(player, !again);
}

}  // namespace impl

inline void Init() {
    PosHud::impl::g_OnTick[3] = impl::OnTick;
}

#else
inline void Init() {}
#endif

}  // namespace Rando::Win
