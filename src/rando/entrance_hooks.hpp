#pragma once
// Shuffled entrances in the game (the map itself is in entrances.hpp).
//
// The game changes scenes through three event actions (offsets 1.5.0 / 1.9.0):
//   ToCDungeon (0x29aa98 / 0x770ac0)       a shrine's lift going down. Names the
//       nearest shrine, "CDungeon/Dungeon012", and "Entrance_1".
//   FromCDungeonToMainField (0x17042c / 0x688d08)   a shrine's lift going up, or its
//       monk: changeSceneForCDungeonToMainField (0x7be43c / 0xc4e394) works out where
//       that shrine is, changes the scene and hands the names back.
//   ChangeScene (0xd8774 / 0x616cf4)       everything else, map and position being
//       parameters: entering a Divine Beast, fast travel, leaving from the map screen.
// All three then call ChangeSceneBase::initWarpEventFlow (0xd8d70 / 0x6171f0), which
// chooses the event that plays on arrival, and ToCDungeon and ChangeScene go on with
// changeSceneImpl (0x7bbd98 / 0xc4d468) and the same two strings.
//
// So here: ChangeScene gets other parameters while it runs, ToCDungeon other strings
// inside initWarpEventFlow, and the way out of a shrine is answered in full.
//
// Members of the actions (both builds): +0x20 int* StartType, +0x28 SafeString
// EvflName, +0x38 SafeString EntryPointName, +0x48 int StartType as read;
// ChangeScene: +0x58 SafeString map, +0x68 SafeString position. SafeString = {vtable, char*}.
//
// DIVINE BEASTS. A beast's icon on the map screen takes Link back inside it. Once
// its own entrance has been used it stands for that entrance, wherever it leads;
// before that (Link got in through another gate) it stands for the beast itself.
// Hidden setting beast_gates remembers which entrances were used.
// Clearing one plays its scenes outside at the beast's own place, as they are made
// for it; after them Link is taken to the gate he came in by.
#include <cstdint>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_places.hpp"
#include "chests.hpp"
#include "entrances.hpp"
#include "events.hpp"
#include "run_state.hpp"

namespace Rando::Entrances {

#if SWITCH_BUILD

namespace impl {

using Chests::impl::MakeString;
using Chests::impl::PlainSafeString;
using Chests::impl::Plausible;

inline const char*& Text(uintptr_t object, unsigned off) { return *reinterpret_cast<const char**>(object + off + 8); }
inline const char* Safe(const char* s) { return s ? s : ""; }

inline bool On() { const Run& r = CurrentRun(); return r.active && Shuffled(r.values); }

inline bool Flag(const char* name) { return GameCalls::GetBool(name); }
inline void SetFlag(const char* name) { GameCalls::SetBool(name, true); }
inline Str<40> BeastFlag(const char* what, unsigned beast) { Str<40> s; return s.Add(what).Add(EntranceTable::kBeastMaps[beast]); }

inline unsigned Cleared() {
    unsigned c = 0;
    for (unsigned b = 0; b < kBeastCount; ++b) c |= static_cast<unsigned>(Flag(BeastFlag("Clear_", b).s)) << b;
    return c;
}
inline unsigned In(unsigned gate) { const Run& r = CurrentRun(); return Build(r.values, r.seed).In(gate, Cleared()); }
inline unsigned Out(unsigned inside) { const Run& r = CurrentRun(); return Build(r.values, r.seed).Out(inside, Cleared()); }

// Where a scene change goes. The strings live here: the game copies them.
struct Target {
    Str<40> map, pos;
    const char* event; const char* entry;
    int startType;
};
inline Target g_Target;

inline const Target& Inside(unsigned n) {
    static constexpr const char* kFirst[kBeastCount][2] = {      // what the game plays the first time
        {"Demo704_0", "EnterRemainWind"}, {"Demo708_0", "EnterRemainWater"},
        {"Demo705_0", "EnterRemainFire"}, {"Demo706_0", "EnterRemainElectric"},
    };
    g_Target.map = InsideMap(n);
    g_Target.pos.Clear().Add("Entrance_1");
    if (!IsBeast(n)) {
        g_Target.event = g_Target.entry = "Demo008_2"; g_Target.startType = 0;
    } else if (!Flag(BeastFlag("FirstMessage_", n - kMonkCount).s)) {
        g_Target.pos.Clear().Add("StartDemoEnter");
        g_Target.event = kFirst[n - kMonkCount][0]; g_Target.entry = kFirst[n - kMonkCount][1]; g_Target.startType = -1;
    } else {
        g_Target.event = "Demo005_1"; g_Target.entry = ""; g_Target.startType = 2;       // as fast travel does it
    }
    return g_Target;
}
inline const Target& Outside(unsigned n, bool onLift) {
    g_Target.map = OutsideMap(n);
    g_Target.pos = OutsideSpot(n, onLift);
    g_Target.event = "Demo005_1"; g_Target.entry = ""; g_Target.startType = 2;
    return g_Target;
}

inline bool g_Changing = false;            // ChangeScene is running: its names are final
inline bool g_WarpIn = false;              // leaving a shrine by a beast's gate: arrive as after fast travel
inline int g_After = -1;                   // the gate to take Link to after a beast's last scenes
inline unsigned g_AfterQuiet = 0, g_AfterTicks = 0;

// For as long as it lives, `action` has the target's event.
class WithEvent {
public:
    WithEvent(uintptr_t action, const Target& t)
        : m_Action(action), m_Event(Text(action, game::in::changeScene::event)), m_Entry(Text(action, game::in::changeScene::entry)) {
        Text(action, game::in::changeScene::event) = t.event; Text(action, game::in::changeScene::entry) = t.entry;
    }
    ~WithEvent() { Text(m_Action, game::in::changeScene::event) = m_Event; Text(m_Action, game::in::changeScene::entry) = m_Entry; }
private:
    uintptr_t m_Action; const char* m_Event; const char* m_Entry;
};

// Which other place a ChangeScene leads to; false: leave it alone.
inline bool Redirect(const char* map, const char* pos, const char* event) {
    if (!BeastsShuffled(CurrentRun().values)) return false;
    if (StartsWith(map, "MainFieldDungeon/")) {
        const int gate = FromMapName(map + 17);
        const bool first = !*pos || Eq(pos, "StartDemoEnter");
        if (gate < 0 || (!first && !Eq(pos, "Entrance_1"))) return false;      // the DLC's rematches
        const unsigned bit = 1u << (gate - kMonkCount);
        int32_t& used = CurrentRun().values[Id::BeastGates];
        if (first) used = static_cast<int32_t>(static_cast<unsigned>(used) | bit);
        if (!(static_cast<unsigned>(used) & bit)) return false;
        const unsigned to = In(static_cast<unsigned>(gate));
        if (to == static_cast<unsigned>(gate)) return false;
        SetFlag(BeastFlag("Enter_", gate - kMonkCount).s);                     // so its icon can be used to come back
        base::Log("Entrances: gate %d leads to %u", gate, to);
        Inside(to);
        return true;
    }
    if (!StartsWith(map, "MainField/")) return false;
    const int inside = FromMapName(Events::impl::MapName());
    if (inside < 0 || !IsBeast(static_cast<unsigned>(inside))) return false;
    const char* name = EntranceTable::kBeastMaps[inside - kMonkCount];
    if (Eq(event, "ClearRemains")) {
        const unsigned gate = Out(static_cast<unsigned>(inside));
        g_After = gate == static_cast<unsigned>(inside) ? -1 : static_cast<int>(gate);
        g_AfterQuiet = g_AfterTicks = 0;
        base::Log("Entrances: %s cleared, back to gate %u after its scenes", name, gate);
        return false;
    }
    if (!Eq(pos, OutsideSpot(static_cast<unsigned>(inside), false).s)) return false;   // fast travel to elsewhere
    const unsigned gate = Out(static_cast<unsigned>(inside));
    if (gate == static_cast<unsigned>(inside)) return false;
    base::Log("Entrances: left %s by gate %u", name, gate);
    Outside(gate, false);
    return true;
}

inline base::Hook<void(uintptr_t action, void* params)> ChangeSceneHook;
inline void OnChangeScene(uintptr_t action, void* params) {
    if (!On() || !Redirect(Safe(Text(action, game::in::changeScene::map)), Safe(Text(action, game::in::changeScene::position)), Safe(Text(action, game::in::changeScene::event)))) {
        g_Changing = true;
        ChangeSceneHook.original(action, params);
        g_Changing = false;
        return;
    }
    static int s_StartType;
    s_StartType = g_Target.startType;
    const char* map = Text(action, game::in::changeScene::map); const char* pos = Text(action, game::in::changeScene::position);
    int*& type = *reinterpret_cast<int**>(action + game::in::changeScene::startType);
    int* const typeWas = type;
    {
        WithEvent event(action, g_Target);
        Text(action, game::in::changeScene::map) = g_Target.map.s; Text(action, game::in::changeScene::position) = g_Target.pos.s; type = &s_StartType;
        g_Changing = true;
        ChangeSceneHook.original(action, params);
        g_Changing = false;
    }
    Text(action, game::in::changeScene::map) = map; Text(action, game::in::changeScene::position) = pos; type = typeWas;
}

inline base::Hook<void(uintptr_t action, PlainSafeString* map, PlainSafeString* pos)> WarpEventHook;
inline void OnWarpEvent(uintptr_t action, PlainSafeString* map, PlainSafeString* pos) {
    if (g_WarpIn) {
        g_WarpIn = false;
        WithEvent event(action, g_Target);
        WarpEventHook.original(action, map, pos);
        return;
    }
    if (g_Changing || !On() || !Eq(Safe(Text(action, game::in::changeScene::event)), "Demo008_2") || !StartsWith(Safe(map->top), "CDungeon/")) return WarpEventHook.original(action, map, pos);
    const int gate = FromMapName(map->top + 9);
    const unsigned to = gate < 0 ? 0 : In(static_cast<unsigned>(gate));
    PlainSafeString newMap, newPos;
    if (gate < 0 || to == static_cast<unsigned>(gate)) return WarpEventHook.original(action, map, pos);
    const Target& t = Inside(to);
    if (!MakeString(newMap, t.map.s) || !MakeString(newPos, t.pos.s)) return WarpEventHook.original(action, map, pos);
    base::Log("Entrances: gate %d leads to %u", gate, to);
    *map = newMap; *pos = newPos;                     // the caller's own, which it changes the scene with next
    *reinterpret_cast<int*>(action + game::in::changeScene::startTypeNow) = t.startType;
    WithEvent event(action, t);
    WarpEventHook.original(action, map, pos);
}

// Writes to a string the caller owns, {vtable, char*, int capacity}.
inline void Put(uintptr_t out, const char* s) {
    if (!out) return;
    char* to = *reinterpret_cast<char* const*>(out + 8);
    const int cap = *reinterpret_cast<const int*>(out + 0x10);
    int i = 0;
    for (; to && s[i] && i + 1 < cap; ++i) to[i] = s[i];
    if (to && cap > 0) to[i] = '\0';
}

inline base::Hook<void(int startType, uintptr_t mapOut, uintptr_t posOut)> LeaveShrineHook;
inline void OnLeaveShrine(int startType, uintptr_t mapOut, uintptr_t posOut) {
    const int inside = On() ? FromMapName(Events::impl::MapName()) : -1;
    const unsigned gate = inside < 0 ? 0 : Out(static_cast<unsigned>(inside));
    const uintptr_t change = base::At(game::changeSceneImpl);      // uking::changeSceneImpl
    PlainSafeString map, pos;
    if (inside < 0 || IsBeast(static_cast<unsigned>(inside)) || gate == static_cast<unsigned>(inside) || !change) return LeaveShrineHook.original(startType, mapOut, posOut);
    const Target& t = Outside(gate, true);
    if (!MakeString(map, t.map.s) || !MakeString(pos, t.pos.s)) return LeaveShrineHook.original(startType, mapOut, posOut);
    base::Log("Entrances: left %d by gate %u", inside, gate);
    g_WarpIn = IsBeast(gate);
    Put(mapOut, t.map.s); Put(posOut, t.pos.s);
    reinterpret_cast<void (*)(const PlainSafeString*, const PlainSafeString*, int, bool)>(change)(&map, &pos, IsBeast(gate) ? t.startType : startType, false);
}

}  // namespace impl

// Once per frame while Link exists.
inline void Tick() {
    using namespace impl;
    if (g_After < 0) return;
    if (!On()) { g_After = -1; return; }
    const char* map = Events::impl::MapName();
    if (!map || FromMapName(map) >= 0) return;            // still loading
    // The event manager's "an event is running", as in pickups.hpp.
    const uintptr_t events = *reinterpret_cast<const uintptr_t*>(base::At(game::var_EventMgr));
    if (!Plausible(events)) return;
    ++g_AfterTicks;
    if (*reinterpret_cast<const uint8_t*>(events + game::in::eventMgr::running)) { g_AfterQuiet = 0; return; }
    if (++g_AfterQuiet < 90 || g_AfterTicks < 150) return;
    const unsigned gate = static_cast<unsigned>(g_After);
    g_After = -1;
    const uintptr_t warp = base::At(game::startWarpDemo);            // uking::ui::startWarpDemo(map, position, player or null)
    if (!warp) return;
    const Target& t = Outside(gate, false);
    base::Log("Entrances: back to gate %u (%s, %s)", gate, t.map.s, t.pos.s);
    reinterpret_cast<void (*)(const char*, const char*, void*)>(warp)(t.map.s, t.pos.s, nullptr);
}

// Another run is being played.
inline void Reset() { impl::g_After = -1; impl::g_WarpIn = false; }

// For the debug menu: which beasts are cleared, one bit each.
inline unsigned ClearedBeasts() { return impl::Cleared(); }

inline void Init() {
    impl::ChangeSceneHook.Set(game::ChangeScene_enter, impl::OnChangeScene);
    impl::WarpEventHook.Set(game::ChangeSceneBase_initWarpEventFlow, impl::OnWarpEvent);
    impl::LeaveShrineHook.Set(game::changeSceneForCDungeonToMainField, impl::OnLeaveShrine);
}

#else
inline void Tick() {}
inline void Reset() {}
inline unsigned ClearedBeasts() { return 0; }
inline void Init() {}
#endif

}  // namespace Rando::Entrances
