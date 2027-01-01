#pragma once
// Puts the numbers of stats.hpp into the game.
//
// The game keeps every stat twice, and the two must agree: the menus and shops read ActorInfo (OnGetInt, OnGetIntByKey), fights go by the parameters
// of the actor (OnWeaponInit), and by a function of its own for armor (OnArmor).
#include <cstdint>
#include "common.hpp"
#include "run_state.hpp"
#include "stats.hpp"
#if CONSOLE_BUILD
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "game_places.hpp"
#include "chests.hpp"
#endif

namespace Rando::Stats {

#if CONSOLE_BUILD

namespace impl {

// Two of them, as for runs: filled in the spare one, then made current.
inline Table g_Tables[2];
inline std::atomic<uint32_t> g_Current{0};
inline const Table& Now() { return g_Tables[g_Current.load(std::memory_order_acquire)]; }
// Built at start-up, before the hooks. Not a static inside a function: its guard would
// link the C++ exception code, which reads registers the emulator does not have.
inline const Index g_Rows;

// What a key of ActorInfo is worth for this item, or `was`.
inline int Shown(const char* name, const char* key, int was) {
    const Table& t = Now();
    if (!t.on || was <= 0) return was;
    int stat = -1;
    bool glow = false;
    switch (key[0]) {
        case 'a': if (Eq(key, "attackPower")) stat = Attack; else if (Eq(key, "armorDefenceAddLevel")) stat = Defence; break;
        case 'g': if (Eq(key, "generalLife")) stat = Life; break;
        case 'w': if (Eq(key, "weaponCommonGuardPower")) stat = Guard; break;
        case 'm': glow = Eq(key, "masterSwordTrueFormAttackPower"); break;
        default: break;
    }
    if (stat < 0 && !glow) return was;
    const int row = g_Rows.Find(name);
    if (row < 0) return was;
    if (glow) return row == static_cast<int>(GearTable::kMasterSword) ? MasterSwordGlow(t) : was;
    return t.now[row][stat] > 0 ? t.now[row][stat] : was;
}

// Inventory, shops, new items' durability. The game's data itself stays as it is.
inline base::Hook<int(uintptr_t info, const char* name, const char* key, int def, bool log)> GetIntHook;
inline int OnGetInt(uintptr_t info, const char* name, const char* key, int def, bool log) {
    const int was = GetIntHook.original(info, name, key, def, log);
    return name && key ? Shown(name, key, was) : was;
}
// The same for a row already looked up.
inline base::Hook<int(const void* row, const char* key, int def, uintptr_t x3)> GetIntByKeyHook;
inline int OnGetIntByKey(const void* row, const char* key, int def, uintptr_t x3) {
    const int was = GetIntByKeyHook.original(row, key, def, x3);
    if (!Now().on || !key || (!Eq(key, "generalLife") && !Eq(key, "armorDefenceAddLevel"))) return was;
    const char* name = nullptr;             // al::ByamlIter: tryGetStringByKey(row, &out, key)
    using StringFn = bool (*)(const void*, const char**, const char*);
    const bool ok = reinterpret_cast<StringFn>(base::At(game::ByamlIter_tryGetStringByKey))(row, &name, "name");
    return ok && name ? Shown(name, key, was) : was;
}

inline int16_t g_Put[kRowCount][kStatCount];    // what we last wrote, by the row that owns the parameters
inline uint32_t g_Unknown = 0;

inline void Set(uintptr_t params, uint32_t object, uint32_t offset, int was, int now, int16_t& put, const char* name) {
    if (was <= 0 || *reinterpret_cast<const uint32_t*>(params + game::in::params::count) <= object) return;
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(params + game::in::params::objects);
    const uintptr_t at = Plausible(list) ? reinterpret_cast<const uintptr_t*>(list)[object] : 0;
    if (!Plausible(at)) return;
    int32_t& value = *reinterpret_cast<int32_t*>(at + offset);
    if (value == now) { put = static_cast<int16_t>(now); return; }
    if (value != was && value != put) {
        if (!g_Unknown++) base::Log("Stats: %s has %d at object %u, expected %d - left alone", name, value, object, was);
        return;
    }
    value = now;
    put = static_cast<int16_t>(now);
}

// Runs for every weapon, bow and shield made. Actors share their parameters and the game keeps them loaded, also from one save to the next, so they
// are always set, to the original numbers too, and only if what is there is known to us.
inline base::Hook<bool(uintptr_t weapon, void* heap, void* x2)> WeaponInitHook;
inline bool OnWeaponInit(uintptr_t weapon, void* heap, void* x2) {
    const char* name = *reinterpret_cast<const char* const*>(weapon + game::in::actor::name + 8);
    const int row = g_Rows.Find(name);
    const uintptr_t actor = *reinterpret_cast<const uintptr_t*>(weapon + game::in::actor::params);
    const uintptr_t params = Plausible(actor) ? *reinterpret_cast<const uintptr_t*>(actor + game::in::params::list) : 0;
    if (row >= 0 && Plausible(params)) {
        namespace in = game::in::params;
        const Table& t = Now();
        const GearTable::Row& r = kRows[row];
        int16_t (&put)[kStatCount] = g_Put[r.like];
        Set(params, in::general, in::generalLife, r.life, t.now[row][Life], put[Life], name);
        Set(params, in::attack, in::attackPower, r.attack, t.now[row][Attack], put[Attack], name);
        Set(params, in::guard, in::guardPower, r.guard, t.now[row][Guard], put[Guard], name);
        if (row == static_cast<int>(GearTable::kMasterSword)) {
            static int16_t s_Glow = 0;
            Set(params, in::masterSword, in::masterSwordPower, r.attack + GearTable::kMasterSwordGlow, MasterSwordGlow(t), s_Glow, name);
        }
        static uint32_t s_Logged = 0;
        if (t.on && s_Logged < 5) {
            ++s_Logged;
            base::Log("Stats: %s: attack %d, guard %d, durability %d", name, t.now[row][Attack], t.now[row][Guard], t.now[row][Life]);
        }
    }
    return WeaponInitHook.original(weapon, heap, x2);
}

// The one place where a worn piece's defence is read.
inline base::Hook<int(uintptr_t link)> ArmorHook;
inline int OnArmor(uintptr_t link) {
    const int was = ArmorHook.original(link);
    if (was <= 0 || !Now().on) return was;  // 0 also if the actor is gone
    const uintptr_t actor = *reinterpret_cast<const uintptr_t*>(link + game::in::ai::actor);
    return Plausible(actor) ? Shown(*reinterpret_cast<const char* const*>(actor + game::in::actor::name + 8), "armorDefenceAddLevel", was) : was;
}

}  // namespace impl

// Before a run is made current (PublishRun).
inline void Prepare(const Values& v, uint64_t seed, uint32_t logic) {
    const uint32_t spare = impl::g_Current.load(std::memory_order_relaxed) ^ 1u;
    Fill(impl::g_Tables[spare], v, seed, logic);
    impl::g_Current.store(spare, std::memory_order_release);
}

inline void Init() {
    Prepare(VanillaValues(), 0, kLogicVersion);
    impl::GetIntHook.Set(game::InfoData_getInt, impl::OnGetInt);
    impl::GetIntByKeyHook.Set(game::InfoData_getIntByKey, impl::OnGetIntByKey);
    impl::WeaponInitHook.Set(game::Weapon_prepareInit, impl::OnWeaponInit);
    impl::ArmorHook.Set(game::act_getArmorDefenceAddLevelForActor, impl::OnArmor);
}

#else
inline void Prepare(const Values&, uint64_t, uint32_t) {}
inline void Init() {}
#endif

}  // namespace Rando::Stats
