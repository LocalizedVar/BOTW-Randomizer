#pragma once
// Things the game is asked to do, or asked for, that aren't one and the same function in every version.
//
// Most versions have a function for each of them. Version 1.6.0's compiler put many of those into their
// callers, so what they do is done here instead, with the functions below them that are left.
// (What the game does by itself, and is hooked: inlined.hpp.)
#if CONSOLE_BUILD
#include <cstdint>
#include "base/game_module.hpp"
#include "game/addresses.hpp"
#include "game/objects.hpp"
#include "common.hpp"
#include "game_places.hpp"

namespace Rando::GameCalls {

using game::Has;

#if WIIU_BUILD
struct PlainSafeString { const char* top; uintptr_t vtable; };
#else
struct PlainSafeString { uintptr_t vtable; const char* top; };
#endif

// The text of a sead::SafeString, and of one that is a member of something.
inline const char*& TextOf(uintptr_t string) { return *reinterpret_cast<const char**>(string + game::kTextAt); }
inline constexpr uint32_t kPointer = sizeof(uintptr_t);                // in the game's lists, too

// The instance a slot_* of the SDK leads to, 0: not made yet.
inline uintptr_t Instance(uint32_t slot) {
    uintptr_t at = base::At(slot);
    if (!Has(game::in::instances::direct)) at = *reinterpret_cast<const uintptr_t*>(at);
    const uintptr_t p = Plausible(at) ? *reinterpret_cast<const uintptr_t*>(at) : 0;
    return Plausible(p) ? p : 0;
}
// Where the functions of a sead::SafeString are.
inline uintptr_t StringVtable() {
    const uintptr_t at = base::At(game::slot_SafeStringVtable);
    return (Has(game::in::instances::direct) ? at : *reinterpret_cast<const uintptr_t*>(at)) + game::kTableStart;
}
inline PlainSafeString String(const char* s) { PlainSafeString t; t.vtable = StringVtable(); t.top = s; return t; }

// ---- the flags of a save (gdt) --------------------------------------------

namespace impl {

struct Flags { uintptr_t mgr = 0; uint8_t how = 0; bool both = false, locked = true; };
inline Flags TheFlags() {
    Flags f;
    const uintptr_t mgr = base::Variable<uintptr_t>(game::var_GdtManager);
    if (!Plausible(mgr)) return f;
    f.mgr = mgr;
    if (!Has(game::in::gdt::full)) return f;                         // the others have functions that write
    const uint8_t* b = reinterpret_cast<const uint8_t*>(mgr + game::in::gdt::full);
    f = {mgr, b[0], b[1] != 0, b[2] != 0 || (b[0x32] & 4)};          // 1.6.0 0x104bd00 and all that write
    return f;
}
inline uintptr_t Set(const Flags& f, unsigned n) {
    const uintptr_t p = f.mgr ? *reinterpret_cast<const uintptr_t*>(f.mgr + game::in::gdt::sets + sizeof(uintptr_t) * n) : 0;
    const uintptr_t set = Plausible(p) ? *reinterpret_cast<const uintptr_t*>(p) : 0;
    return Plausible(set) ? set : 0;
}

}  // namespace impl

// Unchecked: the game's own function says no to every flag it calls unreadable for programs, such as "<quest>_Finish".
inline bool GetBool(const char* name) {
    const PlainSafeString key = String(name);
    const impl::Flags f = impl::TheFlags();
    const uintptr_t set = impl::Set(f, 1);
    bool value = false;
    return set && base::Call<bool(uintptr_t, bool*, const PlainSafeString*, bool)>(game::TriggerParam_getBool)(set, &value, &key, false) && value;
}
inline int GetS32(const char* name) {
    const PlainSafeString key = String(name);
    const impl::Flags f = impl::TheFlags();
    const uintptr_t set = impl::Set(f, 1);
    int value = 0;
    return set && base::Call<bool(uintptr_t, int*, const PlainSafeString*, bool)>(game::TriggerParam_getS32)(set, &value, &key, false) ? value : 0;
}
inline void SetBool(const char* name, bool value) {
    const PlainSafeString key = String(name);
    if (Has(game::setBoolByKey)) { base::Call<bool(bool, const PlainSafeString*, bool)>(game::setBoolByKey)(value, &key, false); return; }
    const impl::Flags f = impl::TheFlags();
    for (unsigned n = 0; n < (f.both ? 2u : 1u) && !f.locked; ++n)
        if (const uintptr_t set = impl::Set(f, n))
            base::Call<bool(uintptr_t, bool, const PlainSafeString*, bool, bool)>(game::TriggerParam_setBool)(set, value, &key, f.how, false);
}
inline void SetS32(const char* name, int value) {
    const PlainSafeString key = String(name);
    if (Has(game::setS32ByKey)) { base::Call<bool(int, const PlainSafeString*, bool)>(game::setS32ByKey)(value, &key, false); return; }
    const impl::Flags f = impl::TheFlags();
    for (unsigned n = 0; n < (f.both ? 2u : 1u) && !f.locked; ++n)
        if (const uintptr_t set = impl::Set(f, n))
            base::Call<bool(uintptr_t, int, const PlainSafeString*, bool)>(game::TriggerParam_setS32)(set, value, &key, f.how);
}

// ---- where Link is --------------------------------------------------------

// ksys::StageInfo: "MainField", "CDungeon"... and "Dungeon012", "RemainsWater"... Null: unknown.
inline const char* MapText(uint32_t function, uint32_t variable) {
    const uintptr_t s = Has(function) ? base::Call<uintptr_t()>(function)() : base::At(variable);
    return Plausible(s) ? TextOf(s) : nullptr;
}
inline const char* MapType() { return MapText(game::StageInfo_getCurrentMapType, game::text_CurrentMapType); }
inline const char* MapName() { return MapText(game::StageInfo_getCurrentMapName, game::text_CurrentMapName); }

// ---- Link himself (PlayerInfo) --------------------------------------------

inline int* LifeOf(uintptr_t info) {               // his actor's own number
    const uintptr_t link = *reinterpret_cast<const uintptr_t*>(info + 0x60);
    if (!Plausible(link)) return nullptr;
    return base::Virtual<int*(uintptr_t)>(link, game::Actor_getLife)(link);
}
inline int Life(uintptr_t info) {
    if (Has(game::PlayerInfo_getLifeFromPlayerActor)) return base::Call<int(uintptr_t)>(game::PlayerInfo_getLifeFromPlayerActor)(info);
    const int* life = LifeOf(info);
    return life ? *life : 0;
}
inline void SetLife(uintptr_t info, int quarters) {
    if (Has(game::PlayerInfo_setLifeForPlayerActor)) { base::Call<void(uintptr_t, int)>(game::PlayerInfo_setLifeForPlayerActor)(info, quarters); return; }
    if (int* life = LifeOf(info)) *life = quarters;
}
inline void SetMaxLife(uintptr_t info, int quarters) {
    if (Has(game::PlayerInfo_setMaxHeartValue)) { base::Call<void(uintptr_t, int)>(game::PlayerInfo_setMaxHeartValue)(info, quarters); return; }
    SetS32("MaxHartValue", quarters);
    *reinterpret_cast<float*>(info + game::in::playerInfo::maxLife) = static_cast<float>(quarters);
}

// One of the game's screens, 0: not made yet. As ScreenTitle::onUpdate finds them.
inline uintptr_t Screen(uint32_t index) {
    const uintptr_t mgr = *reinterpret_cast<const uintptr_t*>(base::At(game::var_ScreenMgr));
    if (!Plausible(mgr) || *reinterpret_cast<const uint32_t*>(mgr + game::in::screenMgr::count) <= index) return 0;
    const uintptr_t list = *reinterpret_cast<const uintptr_t*>(mgr + game::in::screenMgr::screens);
    const uintptr_t screen = Plausible(list) ? reinterpret_cast<const uintptr_t*>(list)[index] : 0;
    return Plausible(screen) ? screen : 0;
}

// One of it into the inventory, without an extra power, as events hand things over.
inline void GiveItem(const char* name) {
    const PlainSafeString item = String(name);
    if (Has(game::act_giveItem)) {
        const struct { uint32_t kind, value; } plain = {};
        base::Call<void(const PlainSafeString*, const void*)>(game::act_giveItem)(&item, &plain);
    } else {
        base::Call<void(uintptr_t, uintptr_t, const PlainSafeString*)>(game::act_giveItemToo)(0, 0, &item);
    }
}

// ---- events and sounds ----------------------------------------------------

// evt::Manager::start of a flow from its entry of the same name, without an actor.
inline bool StartEvent(uintptr_t mgr, const char* flow) {
    alignas(16) uint8_t meta[0x200] = {};
    if (Has(game::EventMgr_start)) {
        base::Call<void(void*)>(game::EventMetadata_construct)(meta);
        base::Call<void(void*, const char*, const char*, const char*)>(game::EventMetadata_setNames)(meta, flow, flow, "");
        const bool ok = base::Call<bool(uintptr_t, void*, void*, void*)>(game::EventMgr_start)(mgr, meta, nullptr, nullptr);
        base::Call<void(void*, int)>(game::EventMetadata_destruct)(meta, 0);      // (the Wii U's asks: was it allocated?)
        return ok;
    }
    // 1.6.0 0x4b1ab0
    base::Call<void(void*, const char*, const char*, const char*)>(game::EventMetadata_constructNamed)(meta, flow, flow, "");
    struct { uint64_t room[6]; uint32_t kind; void* meta; uintptr_t x3, actor; } args = {};
    args.meta = meta;
    int result = 0x1ff;
    const bool ok = base::Call<bool(uintptr_t, void*, int*)>(game::EventMgr_startEvent)(mgr, &args, &result);
    if (ok && result != 0x1f4) *reinterpret_cast<uint32_t*>(mgr + game::in::eventMgr::state) |= 0x100;
    if (const uintptr_t part = *reinterpret_cast<const uintptr_t*>(meta + 0x148); Plausible(part))
        reinterpret_cast<void (*)(uintptr_t)>((*reinterpret_cast<const uintptr_t* const*>(part))[1])(part);
    return ok;
}

struct SoundHandle { void* event; uint32_t id; ~SoundHandle() {} };   // returned through x8, as the game's is
inline bool EmitSound(uintptr_t user, const char* name) {
#if WIIU_BUILD                                                                             // there both come back in registers
    return base::Call<uint64_t(uintptr_t, const char*)>(game::emitUiSound)(user, name) >> 32 != 0;
#endif
    if (Has(game::UiSoundMgr_playSound)) return base::Call<SoundHandle(uintptr_t, const char*)>(game::emitUiSound)(user, name).event != nullptr;
    uintptr_t handle[2] = {};
    base::Call<void(uintptr_t, const char*, void*)>(game::emitUiSound)(user, name, handle);
    return handle[0] != 0;
}
// By the names the game's own code uses (UiSoundMgr).
inline bool SystemSound(const char* name) {
    const uintptr_t inst = base::Variable<uintptr_t>(game::var_UiSoundMgr);
    const uintptr_t player = Plausible(inst) ? *reinterpret_cast<const uintptr_t*>(inst + game::in::soundMgr::player) : 0;
    if (!Plausible(player)) return false;
    const PlainSafeString s = String(name);
    if (Has(game::UiSoundMgr_playSound)) return base::Call<bool(uintptr_t, const PlainSafeString*, void*)>(game::UiSoundMgr_playSound)(player, &s, nullptr);
    const uintptr_t user = *reinterpret_cast<const uintptr_t*>(player + 0x20);
    return Plausible(user) && EmitSound(user, name);
}

}  // namespace Rando::GameCalls
#endif
