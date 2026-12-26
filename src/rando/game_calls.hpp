#pragma once
// Things the game is asked to do, or asked for, that aren't one and the same function in every version.
//
// Most versions have a function for each of them. Version 1.6.0's compiler put many of those into their
// callers, so what they do is done here instead, with the functions below them that are left.
// (What the game does by itself, and is hooked: inlined.hpp.)
#if SWITCH_BUILD
#include <cstdint>
#include "../base/game_module.hpp"
#include "../game/addresses.hpp"

namespace Rando::GameCalls {

using game::Has;

struct PlainSafeString { uintptr_t vtable; const char* top; };
inline bool Ptr(uintptr_t p) { return p >= 0x1000000 && p < 0x8000000000ull && (p & 7) == 0; }

// The instance a slot_* of game::at leads to, 0: not made yet.
inline uintptr_t Instance(uint32_t slot) {
    uintptr_t at = base::At(slot);
    if (!Has(game::in->instances.direct)) at = *reinterpret_cast<const uintptr_t*>(at);
    const uintptr_t p = Ptr(at) ? *reinterpret_cast<const uintptr_t*>(at) : 0;
    return Ptr(p) ? p : 0;
}
// Where the functions of a sead::SafeString are. (A vtable's functions start at +0x10.)
inline uintptr_t StringVtable() {
    const uintptr_t at = base::At(game::at->slot_SafeStringVtable);
    return (Has(game::in->instances.direct) ? at : *reinterpret_cast<const uintptr_t*>(at)) + 0x10;
}
inline PlainSafeString String(const char* s) { return {StringVtable(), s}; }

// ---- the flags of a save (gdt) --------------------------------------------

namespace impl {

struct Flags { uintptr_t mgr = 0; uint8_t how = 0; bool both = false, locked = true; };
inline Flags TheFlags() {
    Flags f;
    const uintptr_t mgr = base::Variable<uintptr_t>(game::at->var_GdtManager);
    if (!Ptr(mgr)) return f;
    const uint8_t* b = reinterpret_cast<const uint8_t*>(mgr + game::in->gdt.full);
    f = {mgr, b[0], b[1] != 0, b[2] != 0 || (b[0x32] & 4)};          // 1.6.0 0x104bd00 and all that write
    return f;
}
inline uintptr_t Set(const Flags& f, unsigned n) {
    const uintptr_t p = f.mgr ? *reinterpret_cast<const uintptr_t*>(f.mgr + game::in->gdt.sets + 8 * n) : 0;
    const uintptr_t set = Ptr(p) ? *reinterpret_cast<const uintptr_t*>(p) : 0;
    return Ptr(set) ? set : 0;
}

}  // namespace impl

inline bool GetBool(const char* name) {
    const PlainSafeString key = String(name);
    if (Has(game::at->getBoolByKey)) return base::Call<bool(const PlainSafeString*, bool)>(game::at->getBoolByKey)(&key, false);
    const impl::Flags f = impl::TheFlags();
    const uintptr_t set = impl::Set(f, 1);
    bool value = false;
    return set && base::Call<bool(uintptr_t, bool*, const PlainSafeString*, bool)>(game::at->TriggerParam_getBool)(set, &value, &key, f.how) && value;
}
inline int GetS32(const char* name) {
    const PlainSafeString key = String(name);
    if (Has(game::at->getS32ByKey)) return base::Call<int(const PlainSafeString*, bool)>(game::at->getS32ByKey)(&key, false);
    const impl::Flags f = impl::TheFlags();
    const uintptr_t set = impl::Set(f, 1);
    int value = 0;
    return set && base::Call<bool(uintptr_t, int*, const PlainSafeString*, bool)>(game::at->TriggerParam_getS32)(set, &value, &key, f.how) ? value : 0;
}
inline void SetBool(const char* name, bool value) {
    const PlainSafeString key = String(name);
    if (Has(game::at->setBoolByKey)) { base::Call<bool(bool, const PlainSafeString*, bool)>(game::at->setBoolByKey)(value, &key, false); return; }
    const impl::Flags f = impl::TheFlags();
    for (unsigned n = 0; n < (f.both ? 2u : 1u) && !f.locked; ++n)
        if (const uintptr_t set = impl::Set(f, n)) base::Call<bool(uintptr_t, bool, const PlainSafeString*, bool, bool)>(game::at->TriggerParam_setBool)(set, value, &key, f.how, false);
}
inline void SetS32(const char* name, int value) {
    const PlainSafeString key = String(name);
    if (Has(game::at->setS32ByKey)) { base::Call<bool(int, const PlainSafeString*, bool)>(game::at->setS32ByKey)(value, &key, false); return; }
    const impl::Flags f = impl::TheFlags();
    for (unsigned n = 0; n < (f.both ? 2u : 1u) && !f.locked; ++n)
        if (const uintptr_t set = impl::Set(f, n)) base::Call<bool(uintptr_t, int, const PlainSafeString*, bool)>(game::at->TriggerParam_setS32)(set, value, &key, f.how);
}

// ---- where Link is --------------------------------------------------------

// ksys::StageInfo: "MainField", "CDungeon"... and "Dungeon012", "RemainsWater"... Null: unknown.
inline const char* MapText(uint32_t function, uint32_t variable) {
    const uintptr_t s = Has(function) ? base::Call<uintptr_t()>(function)() : base::At(variable);
    return Ptr(s) ? *reinterpret_cast<const char* const*>(s + 8) : nullptr;
}
inline const char* MapType() { return MapText(game::at->StageInfo_getCurrentMapType, game::at->var_MapType); }
inline const char* MapName() { return MapText(game::at->StageInfo_getCurrentMapName, game::at->var_MapName); }

// ---- Link himself (PlayerInfo) --------------------------------------------

inline int* LifeOf(uintptr_t info) {               // 1.9.0 0xcc7150: his actor's own number
    const uintptr_t link = *reinterpret_cast<const uintptr_t*>(info + 0x60);
    if (!Ptr(link)) return nullptr;
    const uintptr_t table = *reinterpret_cast<const uintptr_t*>(link);
    return reinterpret_cast<int* (*)(uintptr_t)>(*reinterpret_cast<const uintptr_t*>(table + 0x2b8))(link);
}
inline int Life(uintptr_t info) {
    if (Has(game::at->PlayerInfo_getLifeFromPlayerActor)) return base::Call<int(uintptr_t)>(game::at->PlayerInfo_getLifeFromPlayerActor)(info);
    const int* life = LifeOf(info);
    return life ? *life : 0;
}
inline void SetLife(uintptr_t info, int quarters) {
    if (Has(game::at->PlayerInfo_setLifeForPlayerActor)) { base::Call<void(uintptr_t, int)>(game::at->PlayerInfo_setLifeForPlayerActor)(info, quarters); return; }
    if (int* life = LifeOf(info)) *life = quarters;
}
inline void SetMaxLife(uintptr_t info, int quarters) {
    if (Has(game::at->PlayerInfo_setMaxHeartValue)) { base::Call<void(uintptr_t, int)>(game::at->PlayerInfo_setMaxHeartValue)(info, quarters); return; }
    SetS32("MaxHartValue", quarters);              // 1.9.0 0xcc70e4
    *reinterpret_cast<float*>(info + game::in->playerInfo.maxLife) = static_cast<float>(quarters);
}

// One of it into the inventory, without an extra power, as events hand things over.
inline void GiveItem(const char* name) {
    const PlainSafeString item = String(name);
    if (Has(game::at->act_giveItem)) {
        const struct { uint32_t kind, value; } plain = {};
        base::Call<void(const PlainSafeString*, const void*)>(game::at->act_giveItem)(&item, &plain);
    } else {
        base::Call<void(uintptr_t, uintptr_t, const PlainSafeString*)>(game::at->act_giveItemToo)(0, 0, &item);
    }
}

// ---- events and sounds ----------------------------------------------------

// evt::Manager::start of a flow from its entry of the same name, without an actor.
inline bool StartEvent(uintptr_t mgr, const char* flow) {
    alignas(16) uint8_t meta[0x200] = {};
    if (Has(game::at->EventMgr_start)) {
        base::Call<void(void*)>(game::at->EventMetadata_construct)(meta);
        base::Call<void(void*, const char*, const char*, const char*)>(game::at->EventMetadata_setNames)(meta, flow, flow, "");
        const bool ok = base::Call<bool(uintptr_t, void*, void*, void*)>(game::at->EventMgr_start)(mgr, meta, nullptr, nullptr);
        base::Call<void(void*)>(game::at->EventMetadata_destruct)(meta);
        return ok;
    }
    // 1.6.0 0x4b1ab0
    base::Call<void(void*, const char*, const char*, const char*)>(game::at->EventMetadata_constructNamed)(meta, flow, flow, "");
    struct { uint64_t room[6]; uint32_t kind; void* meta; uintptr_t x3, actor; } args = {};
    args.meta = meta;
    int result = 0x1ff;
    const bool ok = base::Call<bool(uintptr_t, void*, int*)>(game::at->EventMgr_startEvent)(mgr, &args, &result);
    if (ok && result != 0x1f4) *reinterpret_cast<uint32_t*>(mgr + game::in->eventMgr.state) |= 0x100;
    if (const uintptr_t part = *reinterpret_cast<const uintptr_t*>(meta + 0x148); Ptr(part))
        reinterpret_cast<void (*)(uintptr_t)>((*reinterpret_cast<const uintptr_t* const*>(part))[1])(part);
    return ok;
}

struct SoundHandle { void* event; uint32_t id; ~SoundHandle() {} };   // returned through x8, as the game's is
inline bool EmitSound(uintptr_t user, const char* name) {
    if (Has(game::at->UiSoundMgr_playSound)) return base::Call<SoundHandle(uintptr_t, const char*)>(game::at->emitUiSound)(user, name).event != nullptr;
    uintptr_t handle[2] = {};
    base::Call<void(uintptr_t, const char*, void*)>(game::at->emitUiSound)(user, name, handle);
    return handle[0] != 0;
}
// By the names the game's own code uses (UiSoundMgr).
inline bool SystemSound(const char* name) {
    const uintptr_t inst = base::Variable<uintptr_t>(game::at->var_UiSoundMgr);
    const uintptr_t player = Ptr(inst) ? *reinterpret_cast<const uintptr_t*>(inst + game::in->soundMgr.player) : 0;
    if (!Ptr(player)) return false;
    const PlainSafeString s = String(name);
    if (Has(game::at->UiSoundMgr_playSound)) return base::Call<bool(uintptr_t, const PlainSafeString*, void*)>(game::at->UiSoundMgr_playSound)(player, &s, nullptr);
    const uintptr_t user = *reinterpret_cast<const uintptr_t*>(player + 0x20);
    return Ptr(user) && EmitSound(user, name);
}

}  // namespace Rando::GameCalls
#endif
