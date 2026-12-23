#pragma once
// Room for weapons, bows and shields: how much there is follows from the Slot Up items Link has.
//
// The game keeps the three numbers in its save (WeaponPorchStockNum, BowPorchStockNum,
// ShieldPorchStockNum); Hestu's flow is the only thing that raises them. With Slot Up items in the
// world (settings: SlotItems) they are, all the time, what Link starts with plus the items of that
// kind in his inventory, so they are right in any save, whatever happened to it. More of them than
// there is use for (placement.hpp SlotsToFind) do nothing, and Link is told so.
//
// Without such items (chests and progression as in the original game) Hestu does as he always did.
// Then Inventory Slots only lowers the numbers of a new game.
#include <cstdint>
#include <initializer_list>
#include "../base/game_module.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#include "notice.hpp"
#include "pouch.hpp"
#include "run_state.hpp"

namespace Rando::Slots {

inline constexpr const char* kFlags[kSlotCount] = {"WeaponPorchStockNum", "BowPorchStockNum", "ShieldPorchStockNum"};
inline constexpr const char* kFull[kSlotCount] = {"You can't carry any more weapons.", "You can't carry any more bows.", "You can't carry any more shields."};

#if SWITCH_BUILD

namespace impl {

inline int g_Had[kSlotCount] = {-1, -1, -1};     // Slot Up items he had last, -1: not known yet
inline bool g_Fresh = false;                     // a new game whose numbers still have to be lowered

inline int Get(unsigned kind) {
    Pouch::PlainSafeString key;
    return Pouch::MakeString(key, kFlags[kind]) ? base::Call<int(const Pouch::PlainSafeString*, bool)>(game::getS32ByKey)(&key, false) : 0;
}
// The game's data has a least and a greatest number for each (8 to 20, 5 to 14, 4 to 20) and puts what
// is set between them. The least one is lowered here, for Inventory Slots. gdt::Manager +0xbd8 and
// +0xbe0 lead to the two sets of flags, one of them full flags (+0x10 least, +0x14 greatest, +0x1c
// CRC32 of the name), in the other +8 leads to them.
inline void AllowFrom(unsigned kind, int least) {
    static constexpr uint32_t kHash[kSlotCount] = {0x8c270c56, 0xe7ce4453, 0x2fc0d2ab};
    static constexpr int kGreatest[kSlotCount] = {20, 14, 20};
    using Pouch::Plausible;
    auto ptr = [](uintptr_t at) { return Plausible(at) ? *reinterpret_cast<const uintptr_t*>(at) : 0; };
    Pouch::PlainSafeString key;
    if (!Pouch::MakeString(key, kFlags[kind])) return;
    const uintptr_t mgr = *reinterpret_cast<const uintptr_t*>(base::At(game::var_GdtManager));
    for (unsigned set = 0; set < 2; ++set) {
        const uintptr_t flags = ptr(ptr(mgr + 0xbd8 + 8 * set));
        if (!Plausible(flags)) continue;
        const int i = base::Call<int(uintptr_t, const Pouch::PlainSafeString*)>(game::TriggerParam_findS32)(flags + 0x18, &key);
        if (i < 0 || i >= *reinterpret_cast<const int*>(flags + 0x18)) continue;
        const uintptr_t flag = ptr(ptr(flags + 0x20) + 8 * static_cast<uintptr_t>(i));
        for (const uintptr_t at : {flag, ptr(flag + 8)}) {
            if (!Plausible(at) || at % 8 || *reinterpret_cast<const uint32_t*>(at + 0x1c) != kHash[kind]) continue;
            int* range = reinterpret_cast<int*>(at + 0x10);
            if (range[1] == kGreatest[kind] && (range[0] == kSlotKinds[kind].usual || range[0] == 1)) range[0] = least;
            break;
        }
    }
}
inline void Set(unsigned kind, int n) {
    AllowFrom(kind, n < kSlotKinds[kind].usual ? 1 : kSlotKinds[kind].usual);
    Pouch::PlainSafeString key;
    if (!Pouch::MakeString(key, kFlags[kind])) return;
    base::Call<bool(int, const Pouch::PlainSafeString*, bool)>(game::setS32ByKey)(n, &key, false);
    static unsigned s_Logged = 0;
    if (s_Logged++ < 60) base::Log("Slots: %s from %d to %d", kFlags[kind], Get(kind), n);
}

inline void OnTick(uintptr_t) {
    static unsigned s_Frame = 0;
    const Run& r = CurrentRun();
    if (++s_Frame % 15 || !r.active) return;
    if (!r.values[Id::SlotItems]) {
        if (!g_Fresh || r.values[Id::InventorySlots] != Val::SlotsOne) return;
        for (unsigned k = 0; k < kSlotCount; ++k) if (Get(k) != kSlotKinds[k].usual) return;      // not there yet, or he has been to Hestu
        for (unsigned k = 0; k < kSlotCount; ++k) Set(k, 1);
        g_Fresh = false;
        return;
    }
    if (!Pouch::Mgr()) return;
    for (unsigned k = 0; k < kSlotCount; ++k) {
        const int have = Pouch::Count(kItemNames[kFirstSlot + k]), use = SlotsUseful(r.values, k);
        const int want = SlotStart(r.values, k) + (have < use ? have : use);
        if (Get(k) != want) Set(k, want);
        if (g_Had[k] >= 0 && have > g_Had[k] && have > use) Notice::Show(kFull[k], "You have all the room there is.", 240);
        g_Had[k] = have;
    }
}

}  // namespace impl

// Another run, or another save of it.
inline void Reset(bool fresh) { for (int& n : impl::g_Had) n = -1; impl::g_Fresh = fresh; }
inline void Init(void (*&onTick)(uintptr_t)) { onTick = impl::OnTick; }     // a place on the game's own frame (pos_hud.hpp, which needs this file)

#else
inline void Reset(bool) {}
#endif

}  // namespace Rando::Slots
