#pragma once
// Puts effects.hpp into the game.
//
// The game keeps each effect twice. Cooking and the menus read ActorInfo, one large file in memory: there the values themselves are changed, after what
// was in them has been noted. What Link wears goes by the parameters of that piece's actor, which are looked at while he wears it.
#include <cstdint>
#include "common.hpp"
#include "effects.hpp"
#include "run_state.hpp"
#if SWITCH_BUILD
#include "base/log.hpp"
#include "botw/actors.hpp"
#include "botw/table.hpp"
#include "game_places.hpp"
#include "pos_hud.hpp"
#endif

namespace Rando::Effects {

#if SWITCH_BUILD

namespace impl {

struct Value { uint8_t* at; uint32_t was; };               // in ActorInfo; at null: this version hasn't got it
struct FoodValues { Value effect, level, time; };
inline FoodValues g_Food[kFoodCount][2];                   // as Link has it, and as it grows
inline Value g_Worn[kWornCount];
inline uint32_t g_Text[kEffectCount];                      // the number ActorInfo has for the name of each effect
inline bool g_Read = false;
inline uint8_t g_Piece[kPieceCount];                       // the effect each piece has now

inline Value Find(uintptr_t info, const char* actor, const char* key) {
    using botw::Field;
    namespace table = botw::table;
    const int row = table::Find(Field<const uint32_t*>(info, game::InfoData_hashes), Field<int>(info, game::InfoData_count), table::Crc32(actor));
    if (row < 0) return {};
    const uint8_t* const at = table::ValueOf(Field<uint8_t*>(info, game::InfoData_file), Field<const uint32_t*>(info, game::InfoData_places)[row], key);
    return {const_cast<uint8_t*>(at), at ? table::U32(at) : 0};
}
inline void Put(const Value& v, uint32_t now) { if (v.at) __atomic_store_n(reinterpret_cast<uint32_t*>(v.at), now, __ATOMIC_RELAXED); }

// Once, while everything is still as the game has it. False: ActorInfo isn't loaded yet.
inline bool ReadTable() {
    if (g_Read) return true;
    const uintptr_t info = *base::Slot<uintptr_t>(game::slot_InfoData);
    if (!info || !botw::Field<uintptr_t>(info, game::InfoData_file)) return false;
    unsigned found = 0;
    for (unsigned i = 0; i < kFoodCount; ++i) {
        const Food& f = kFoods[i];
        for (unsigned k = 0; k < 2; ++k) {
            const char* const name = k ? f.grows : f.name;
            if (!name) continue;
            g_Food[i][k] = {Find(info, name, "cureItemEffectType"), Find(info, name, "cureItemEffectLevel"), Find(info, name, "cureItemEffectiveTime")};
            if (!g_Food[i][k].effect.at) continue;
            g_Text[f.effect] = g_Food[i][k].effect.was;
            ++found;
        }
    }
    for (unsigned i = 0; i < kWornCount; ++i) {
        g_Worn[i] = Find(info, kWorn[i].name, "armorEffectEffectType");
        if (!g_Worn[i].at) continue;
        g_Text[kPieces[kWorn[i].piece].effect] = g_Worn[i].was;
        ++found;
    }
    base::Log("Effects: %u of %u values are where they should be", found, kFoodCount * 2 + kWornCount);
    return g_Read = true;
}

// The piece's actor: a text and a number in its parameters. They are shared and stay loaded, also from one save to the next, so they are always set.
inline void Wear(uintptr_t actor) {
    const int piece = PieceOf(*reinterpret_cast<const char* const*>(actor + game::in::actor::name + 8));
    if (piece < 0) return;
    namespace in = game::in::params;
    const uintptr_t all = *reinterpret_cast<const uintptr_t*>(actor + game::in::actor::params);
    const uintptr_t params = Plausible(all) ? *reinterpret_cast<const uintptr_t*>(all + in::list) : 0;
    if (!Plausible(params) || *reinterpret_cast<const uint32_t*>(params + in::count) <= in::armorEffect) return;
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(params + in::objects);
    const uintptr_t object = Plausible(list) ? reinterpret_cast<const uintptr_t*>(list)[in::armorEffect] : 0;
    if (!Plausible(object)) return;
    const char*& effect = *reinterpret_cast<const char**>(object + in::armorEffectType);
    const char* const want = kGameNames[__atomic_load_n(&g_Piece[piece], __ATOMIC_RELAXED)];
    if (!InMemory(reinterpret_cast<uintptr_t>(effect)) || effect == want || Eq(effect, want)) return;
    bool known = false;                                    // or it isn't what we think it is
    for (const char* name : kGameNames) known = known || Eq(effect, name);
    static uint32_t s_Logged = 0;
    if (s_Logged < 20) {
        ++s_Logged;
        base::Log("Effects: %s has %s, %s %s", kPieces[piece].name, known ? effect : "something else", known ? "now" : "left alone, not", want);
    }
    if (known) effect = want;
}
inline void OnTick(uintptr_t) {
    static unsigned s_Frames = 0;
    if (++s_Frames % 8 == 0) botw::EachActor([](uintptr_t actor) { Wear(actor); });
}

}  // namespace impl

// When a run is made current (PublishRun).
inline void Prepare(const Values& v, uint64_t seed) {
    using namespace impl;
    const Table t = Build(v, seed);
    for (unsigned i = 0; i < kPieceCount; ++i) __atomic_store_n(&g_Piece[i], static_cast<uint8_t>(kPieces[t.piece[i]].effect), __ATOMIC_RELAXED);
    if (!ReadTable()) return;
    for (unsigned i = 0; i < kFoodCount; ++i) {
        const Food& now = kFoods[t.food[i]];
        const bool same = t.food[i] == i;
        for (const FoodValues& f : g_Food[i]) {
            Put(f.effect, same ? f.effect.was : g_Text[now.effect]);
            Put(f.level, same ? f.level.was : now.level);
            Put(f.time, same ? f.time.was : now.time);
        }
    }
    for (unsigned i = 0; i < kWornCount; ++i) {
        const unsigned piece = kWorn[i].piece;
        Put(g_Worn[i], t.piece[piece] == piece ? g_Worn[i].was : g_Text[g_Piece[piece]]);
    }
}
inline void Init() {
    for (unsigned i = 0; i < kPieceCount; ++i) impl::g_Piece[i] = static_cast<uint8_t>(kPieces[i].effect);
    PosHud::impl::g_OnTick.Add(impl::OnTick);
}

#else
inline void Prepare(const Values&, uint64_t) {}
inline void Init() {}
#endif

}  // namespace Rando::Effects
