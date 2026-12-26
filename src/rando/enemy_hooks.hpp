#pragma once
// Enemy and loose item randomizer in the game: asks enemies.hpp and
// loose_items.hpp at the places where the game decides what an enemy is, holds
// and drops, and what lies on the ground. Included by chests.hpp, whose
// hook on the map parameters it shares. Does nothing while no run is active.
//
// WHICH ENEMY. ksys::map::PreActorMgr::spawnActor asks ksys::eco::LevelSensor::
// scaleActor (1.5.0 0xe42ce4, 1.9.0 0x1186770) for every map object: "should
// this one be another, stronger actor?". The answer is an actor name, and the
// game does everything else: loads it, places it and gives it the object's own
// links, flags and respawn rules. So the swap is made there. The new base name
// goes through the original function, so enemies still get stronger over time.
//
// The enemies that turn up around Link have no map object: uking::AutoPlacementMgr::
// doSpawn (0x65714c / 0xb1711c) asks a request (1.9.0 0xb0fd20, nobody else does)
// for the actor's name, arms and place, and everything after that follows the name.
//
// LOOSE ITEMS go through the same function under the name the map gives them, so
// they are swapped there too. A new weapon also goes through the original: the
// game makes some of them stronger over time.
//
// The map can also pin a thing where it is: IsFixedPlace for weapons, InitMotionStatus
// 0 for everything else (also when the object has none, like a weapon's). Both are
// read through getMapUnitParam<bool> / <int> (0xd66694 / 0x10c9c9c, 0xd665a4 /
// 0x10c9bb8; <float>, which a Guardian asks how far it chases: 0xd665f4 / 0x10c9c04). What no longer fits there is let go, and the physics drop it.
// Weapons that replace a plant: see Loose::WildWeapon. The lift is made as the
// weapon's AI starts (WeaponRootAI::enter_, 0xe1ef0c / 0x116a2f4), which is
// after it got its place and before it moves.
//
// WHAT IT HOLDS. Enemies read EquipItem1-5 and ArrowName from their map object
// through RootAi::getMapUnitParam (chests.hpp). They drop what they hold, so
// that needs nothing more.
//
// WHAT IT DROPS. uking::act::DropData::init (0x6db324 / 0xb91134) rolls an
// enemy's drops when it appears. Layout, same in both builds:
//   +0x0c u16 flags, 0x100 = something drops    +0x0e u16 which tables exist
//   +0x10 table 0, 16 entries of 0x18: { u16 count, u8 approach type, u8 speed
//         type, SafeString name at +8 }; six more tables for special deaths,
//         used only when their bit in +0x0e is set
// Our items replace table 0 and the other tables are switched off.
#include <cstdint>
#include "../base/game_module.hpp"
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../base/system.hpp"
#include "../game/addresses.hpp"
#include "enemies.hpp"
#include "loose_items.hpp"
#include "run_state.hpp"

namespace Rando::EnemyHooks {

#if SWITCH_BUILD

namespace impl {

using namespace Chests::impl;

// How many of a kind of message go into the log. A test build (self_test.cpp) writes them all.
#if defined(SELF_TEST) && SELF_TEST
inline constexpr unsigned kLogAll = 100000;
#else
inline constexpr unsigned kLogAll = 0;
#endif

inline bool Wanted(Id id) { const Run& r = CurrentRun(); return r.active && r.values[id] != 0; }
inline const char* NameAt(uintptr_t safeString) { return *reinterpret_cast<const char* const*>(safeString + 8); }

// "HashId" from a map object's data: ksys::map::MubinIter::tryGetParamUIntByKey(
// this, uint*, const SafeString&), as PreActor::getHashIdStringDebug reads it.
inline uint32_t ReadHash(uintptr_t iter) {
    const uintptr_t get = base::At(game::at->MubinIter_tryGetParamUIntByKey);
    PlainSafeString key;
    uint32_t hash = 0;
    if (!get || !MakeString(key, "HashId")) return 0;
    return reinterpret_cast<bool (*)(uintptr_t, uint32_t*, const PlainSafeString*)>(get)(iter, &hash, &key) ? hash : 0;
}
// An actor's map id, also while it is still being created: DropData::init reads
// the same map data (+0x648) just before. 0 for one the map didn't place.
inline uint32_t MapId(uintptr_t actor) {
    if (const uint32_t h = HashOf(actor)) return h;
    return Plausible(*reinterpret_cast<const uintptr_t*>(actor + game::in->actor.mapData)) ? ReadHash(actor + game::in->actor.mapData) : 0;
}

template <class Original> inline bool LooseItem(Original original, const PlainSafeString* name, uintptr_t obj, const char** out) {
    const Run& run = CurrentRun();
    PlainSafeString vt;
    const uint32_t hash = ReadHash(obj + game::in->mapObject.data);
    const Loose::Spot* s = hash ? Loose::FindSpot(hash) : nullptr;
    if (!s && hash) s = Loose::FindPatch(hash);
    const int thing = s ? Loose::Pick(run.values, run.seed, *s) : -1;
    if (thing < 0 || !MakeString(vt, "")) return original(name);
    const PlainSafeString mine{vt.vtable, Loose::ThingName(static_cast<unsigned>(thing))};
    if (!StartsWith(mine.top, "Weapon_") || !original(&mine)) *out = mine.top;
    static unsigned s_Logged[2] = {};
    unsigned& n = s_Logged[(s->flags & Loose::kWild) != 0];
    if (n < 80) { ++n; base::Log("%s: %u %s -> %s", s->flags & Loose::kWild ? "Wild" : "Loose", hash, name->top, *out); }
    return true;
}
// What stands on a shop's counter (shop_hooks.hpp), null: that isn't ours.
inline const char* (*g_OnCounter)(uint32_t hash) = nullptr;
template <class Original> inline bool Scaled(Original original, const PlainSafeString* name, uintptr_t obj, const char** out) {
    const Run& run = CurrentRun();
    if (g_OnCounter && Wanted(Id::Shops) && name && name->top && Plausible(obj) &&
        (StartsWith(name->top, "Item_") || StartsWith(name->top, "Obj_") || StartsWith(name->top, "Mannequin_"))) {
        const uint32_t hash = ReadHash(obj + game::in->mapObject.data);
        if (const char* now = g_OnCounter(hash)) {
            static unsigned s_Logged = 0;
            if (s_Logged++ < 80) base::Log("Shops: %u %s -> %s", hash, name->top, now);
            *out = now;
            return true;
        }
    }
    if ((Wanted(Id::LooseItems) || Wanted(Id::WildItems)) && name && name->top && Plausible(obj) &&
        (StartsWith(name->top, "Weapon_") || StartsWith(name->top, "Item_") || StartsWith(name->top, "Obj_")))
        return LooseItem(original, name, obj, out);
    if (!Wanted(Id::EnemySpawns) || !name || !name->top || !StartsWith(name->top, "Enemy_") || !Plausible(obj))
        return original(name);
    PlainSafeString vt;
    const uint32_t hash = ReadHash(obj + game::in->mapObject.data);
    if (!hash || !MakeString(vt, "")) return original(name);
    const Enemies::Who to = Enemies::At(run.values, run.seed, hash);
    if (!to) return original(name);
    const PlainSafeString mine{vt.vtable, to.Name()};
    const bool scaled = original(&mine);
    if (!scaled) *out = mine.top;
    static unsigned s_Logged = 0;
    if (s_Logged < 80 + kLogAll) { ++s_Logged; base::Log("Enemy: %u %s -> %s", hash, name->top, *out); }
    return true;
}

inline base::Hook<bool(void* sensor, const PlainSafeString* name, uintptr_t obj, const char** out, void* params, const float* pos)> ScaleActorHook;
inline bool OnScaleActor(void* sensor, const PlainSafeString* name, uintptr_t obj, const char** out, void* params, const float* pos) {
    return Scaled([=](const PlainSafeString* n) { return ScaleActorHook.original(sensor, n, obj, out, params, pos); }, name, obj, out);
}
// Version 1.6.0 hands over the place itself.
inline base::Hook<bool(void* sensor, const PlainSafeString* name, uintptr_t obj, const char** out, void* params, float x, float z)> ScaleActorAtHook;
inline bool OnScaleActorAt(void* sensor, const PlainSafeString* name, uintptr_t obj, const char** out, void* params, float x, float z) {
    return Scaled([=](const PlainSafeString* n) { return ScaleActorAtHook.original(sensor, n, obj, out, params, x, z); }, name, obj, out);
}

// The request's name is a SafeString of doSpawn's, which only reads it: ours can stand in it.
inline void Ambient(PlainSafeString& name, int count) {
    if (!name.top || !Wanted(Id::EnemySpawns)) return;
    const Run& run = CurrentRun();
    const char* now = Enemies::Ambient(run.values, name.top, Mix64(base::Ticks()) ^ run.seed);
    if (!now) return;
    static unsigned s_Logged = 0;
    if (s_Logged < 40 + kLogAll) { ++s_Logged; base::Log("Enemy: around Link %d %s -> %s", count, name.top, now); }
#ifndef KEEP_AMBIENT                           // to compare how many come without this
    name.top = now;
#endif
}
inline base::Hook<bool(void* request, PlainSafeString* name, float* mtx, PlainSafeString* arms, int* type, int* a, bool* b, int* count, bool* c, int* d)> AmbientHook;
inline bool OnAmbient(void* request, PlainSafeString* name, float* mtx, PlainSafeString* arms, int* type, int* a, bool* b, int* count, bool* c, int* d) {
    const bool found = AmbientHook.original(request, name, mtx, arms, type, a, b, count, c, d);
    if (found && name) Ambient(*name, count ? *count : 0);
    return found;
}

// Does this AI belong to a loose item that must not stay pinned?
inline bool Falls(uintptr_t actor, const char* key) {
    const uint32_t hash = actor ? MapId(actor) : 0;
    const Loose::Spot* s = hash ? Loose::FindSpot(hash) : nullptr;
    const Run& run = CurrentRun();
    if (!s || !Loose::Falls(run.values, run.seed, *s)) return false;
    static unsigned s_Logged = 0;
    if (s_Logged < 40) { ++s_Logged; base::Log("Loose: %u let go (%s)", hash, key); }
    return true;
}
inline Loose::Wield WieldOf(uintptr_t actor) {
    const uint32_t hash = Plausible(actor) ? MapId(actor) : 0;
    const Loose::Spot* s = hash ? Loose::FindPatch(hash) : nullptr;
    const Run& run = CurrentRun();
    return s ? Loose::WildWeapon(run.values, run.seed, *s) : Loose::Wield::No;
}
inline base::Hook<void(uintptr_t ai, void* params)> WeaponEnterHook;
inline void OnWeaponEnter(uintptr_t ai, void* params) {
    const uintptr_t actor = Wanted(Id::WildItems) && Plausible(ai) ? *reinterpret_cast<const uintptr_t*>(ai + game::in->ai.actor) : 0;
    const uintptr_t setMtx = base::At(game::at->Actor_setMtx);      // Actor::setMtx(const Matrix34f&, bool, bool)
    if (actor && setMtx && WieldOf(actor) == Loose::Wield::Lift) {
        float mtx[12];
        for (int i = 0; i < 12; ++i) mtx[i] = *reinterpret_cast<const float*>(actor + game::in->actor.matrix + 4 * i);
        mtx[7] += 0.4f;
        reinterpret_cast<void (*)(uintptr_t, const float*, bool, bool)>(setMtx)(actor, mtx, true, false);
        static unsigned s_Logged = 0;
        if (s_Logged < 40) { ++s_Logged; base::Log("Wild: %u starts at %d %d %d", MapId(actor), static_cast<int>(mtx[3]), static_cast<int>(mtx[7]), static_cast<int>(mtx[11])); }
    }
    WeaponEnterHook.original(ai, params);
}
inline base::Hook<bool(uintptr_t ai, const bool** out, const PlainSafeString* key)> MapBoolHook;
inline bool OnMapBool(uintptr_t ai, const bool** out, const PlainSafeString* key) {
    const bool found = MapBoolHook.original(ai, out, key);
    static constexpr bool kNo = false, kYes = true;
    if (found && Wanted(Id::LooseItems) && key && key->top && Eq(key->top, "IsFixedPlace") && **out && Falls(ActorOf(ai), key->top)) *out = &kNo;
    if (Wanted(Id::WildItems) && key && key->top && Eq(key->top, "IsFixedPlace") && !**out && WieldOf(ActorOf(ai)) == Loose::Wield::Pin) {
        *out = &kYes;
        return true;
    }
    return found;
}
inline base::Hook<bool(uintptr_t ai, const int** out, const PlainSafeString* key)> MapIntHook;
inline bool OnMapInt(uintptr_t ai, const int** out, const PlainSafeString* key) {
    const bool found = MapIntHook.original(ai, out, key);
    static constexpr int kFree = 1;
    if (!Wanted(Id::LooseItems) || !key || !key->top || !Eq(key->top, "InitMotionStatus") || **out || !Falls(ActorOf(ai), key->top)) return found;
    *out = &kFree;
    return true;
}

inline base::Hook<bool(uintptr_t ai, const float** out, const PlainSafeString* key)> MapFloatHook;
inline bool OnMapFloat(uintptr_t ai, const float** out, const PlainSafeString* key) {
    const bool found = MapFloatHook.original(ai, out, key);
    if (!Wanted(Id::EnemySpawns) || !key || !key->top || !Eq(key->top, "ChaseRange")) return found;
    const uintptr_t actor = ActorOf(ai);
    const Run& run = CurrentRun();
    const float* now = actor ? Enemies::MapNumber(run.values, run.seed, MapId(actor), key->top) : nullptr;
    if (!now) return found;
    *out = now;
    return true;
}

inline base::Hook<void(uintptr_t data, uintptr_t actor, uintptr_t dropActor)> DropDataInitHook;
inline void OnDropDataInit(uintptr_t data, uintptr_t actor, uintptr_t dropActor) {
    DropDataInitHook.original(data, actor, dropActor);
    if ((!Wanted(Id::EnemyDrops) && !Wanted(Id::EnemySpawns)) || !Plausible(data) || !Plausible(actor) || !Plausible(dropActor)) return;
    const char* only = NameAt(dropActor);
    const char* name = NameAt(actor + game::in->actor.name);
    const Run& run = CurrentRun();
    if (!only || *only || !name || !Enemies::IsDropper(name, run.values[Id::AllEnemies] != 0)) return;      // the map asked for one certain item
    const uint32_t hash = MapId(actor);
    const bool zora = Enemies::KeepsDrops(hash);
    if (zora ? !Enemies::At(run.values, run.seed, hash) : !Wanted(Id::EnemyDrops) || Enemies::LeftAlone(run.values, hash)) return;
    unsigned pick[Enemies::kMaxDrops] = {};
    const unsigned n = zora ? 1 : Enemies::PickDrops(run.seed, hash ? hash : Fnv32(name), pick);
    auto item = [&](unsigned i) { return zora ? Enemies::kZoraDrop : EnemyTable::kDrops[pick[i]].name; };
    // How the items fly out: as the enemy's own would, else as the game
    // does for a single item (type 2, speed 0).
    uint8_t* e = reinterpret_cast<uint8_t*>(data + game::in->drops.first);
    const bool had = *reinterpret_cast<const uint16_t*>(e) != 0;
    const uint8_t approach = had ? e[2] : 2, speed = had ? e[3] : 0;
    for (unsigned i = 0; i < 16; ++i, e += game::in->drops.entry) {
        *reinterpret_cast<uint16_t*>(e) = i < n ? 1 : 0;
        if (i >= n) continue;
        e[2] = approach; e[3] = speed;
        *reinterpret_cast<const char**>(e + game::in->drops.entryItem) = item(i);
    }
    *reinterpret_cast<uint16_t*>(data + game::in->drops.tables) = 1;
    *reinterpret_cast<uint16_t*>(data + game::in->drops.flags) |= 0x100;
    static unsigned s_Logged = 0;
    if (s_Logged < 40 + kLogAll) { ++s_Logged; base::Log("Drops: %u %s leaves %u, first %s", hash, name, n, item(0)); }
}

}  // namespace impl

// For the hook on RootAi::getMapUnitParam. -1: not ours, else its new result.
// `whose` tells the actor, asked only if it matters.
template <class Whose> inline int OnMapText(Whose whose, uintptr_t value, const char* k, bool found) {
    using namespace impl;
    if (!Wanted(Id::EnemySpawns) && !Wanted(Id::EnemyWeapons)) return -1;
    if (!Plausible(value) || !k) return -1;
    unsigned slot = 0;
    if (Enemies::IsMapText(k)) {
        const uintptr_t actor = whose();
        const char* now = actor ? Enemies::MapText(CurrentRun().values, CurrentRun().seed, MapId(actor), k) : nullptr;
        return now && Assign(value, now) ? 1 : -1;
    }
    if (StartsWith(k, "EquipItem") && k[9] >= '1' && k[9] <= '5' && !k[10]) slot = static_cast<unsigned>(k[9] - '0');
    else if (!Eq(k, "ArrowName")) return -1;
    const uintptr_t actor = whose();
    const char* name = actor ? NameAt(actor + game::in->actor.name) : nullptr;
    const Run& run = CurrentRun();
    if (!name || !StartsWith(name, "Enemy_") || Enemies::KeepsArms(name, run.values[Id::AllEnemies] != 0)) return -1;
    const uint32_t hash = MapId(actor);
    if (Enemies::LeftAlone(run.values, hash)) return -1;
    const char* was = found && NameAt(value) ? NameAt(value) : "";
    const char* now = hash || !run.values[Id::AllEnemies] ? Enemies::Equipment(run.values, run.seed, hash, slot, was)
                                                          : Enemies::AmbientArms(run.values, run.seed, name, static_cast<uint32_t>(actor >> 4), slot, was);
    if (!now || !Assign(value, now)) return -1;
    static unsigned s_Logged = 0;
    if (slot && !Eq(now, Enemies::kEmpty) && s_Logged < 60) { ++s_Logged; base::Log("Enemy: %u %s slot %u holds %s", hash, name, slot, now); }
    return 1;
}
inline int OnMapParam(uintptr_t ai, uintptr_t value, uintptr_t key, bool found) {
    return Chests::impl::Plausible(key) ? OnMapText([ai] { return Chests::impl::ActorOf(ai); }, value, impl::NameAt(key), found) : -1;
}

inline void Init() {
    if (game::running->content == game::Content::k160) impl::ScaleActorAtHook.Set(game::at->LevelSensor_scaleActor, impl::OnScaleActorAt);
    else impl::ScaleActorHook.Set(game::at->LevelSensor_scaleActor, impl::OnScaleActor);
    impl::AmbientHook.Set(game::at->PlacementRequest_get, impl::OnAmbient);
    impl::DropDataInitHook.Set(game::at->DropData_init, impl::OnDropDataInit);
    impl::MapBoolHook.Set(game::at->RootAi_getMapUnitParam_bool, impl::OnMapBool);
    impl::MapFloatHook.Set(game::at->RootAi_getMapUnitParam_float, impl::OnMapFloat);
    impl::MapIntHook.Set(game::at->RootAi_getMapUnitParam_int, impl::OnMapInt);
    impl::WeaponEnterHook.Set(game::at->WeaponRootAI_enter, impl::OnWeaponEnter);
}

#else
inline int OnMapParam(uintptr_t, uintptr_t, uintptr_t, bool) { return -1; }
inline void Init() {}
#endif

}  // namespace Rando::EnemyHooks
