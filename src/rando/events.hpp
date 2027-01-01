#pragma once
// Event reward randomizer: rewrites what an event flow hands out, in memory, as each flow is loaded (OnResCast).
//
// Every scripted item we randomize is handed out by a subflow call GetDemo<GetItemByName>, whose parameter CheckTargetActorName names it.
// PatchFile finds that event by flowchart and number, checks that it still names the usual item, and points the text at one of ours. Nothing that
// doesn't match exactly is touched. Layout of the file: datagen/evfl.py reads the same.
//
// GetItemByName adds the actor straight to the inventory, so it must be an inventory item: Weapon_*, Armor_*, Item_*. Things that only come out
// of a chest (Obj_*Arrow*, PutRupee_*, Obj_*) give a blank item that crashes the inventory screen, so those are replaced.
#include <cstdint>
#include "base/game_module.hpp"
#include "base/hook.hpp"
#include "base/log.hpp"
#include "game/addresses.hpp"
#include "common.hpp"
#include "game_places.hpp"
#include "chests.hpp"

namespace Rando::Events {

#if CONSOLE_BUILD

namespace impl {

using namespace ChestTable;

// {u16 len; chars; NUL} copies of every item name, 2-aligned.
struct ResStr { uint16_t len; char s[62]; };
inline ResStr g_Names[kItemCount];

inline void BuildNames() {
    for (unsigned i = 0; i < kItemCount; ++i) {
        const char* n = kItemNames[i];
        uint16_t k = 0;
        while (n[k] && k < sizeof(g_Names[i].s) - 1) { g_Names[i].s[k] = n[k]; ++k; }
        g_Names[i].s[k] = '\0';
        g_Names[i].len = k;
    }
}

// The hand-outs we control. Item(): what the current run gives there, as an
// index into kItemNames, or -1 for the vanilla item.
struct Patch { const char* flowchart; uint16_t event; const char* key; const char* vanilla; };
// Which of kPatches gives what (Item).
enum : unsigned { kOldMan = 0, kFirstMonk = 1, kFirstTrade = 4, kFirstFreed = 6, kFirstFound = 10 };
inline constexpr Patch kPatches[] = {      // datagen/check_events.py compares these with the RomFS
    // The Old Man's Paraglider (Demo154_0), when it is in a chest instead.
    {"FindDungeon", 3, "CheckTargetActorName", "PlayerStole2"},
    // Shrine monks. One flow serves every shrine, so what it gives depends on
    // where Link is: Tick() keeps it right. Demo604_0 is the DLC's four with a Spirit Orb; the other
    // twelve (Demo611_0) give the Champions' emblems, which their quest needs.
    {"Npc_DungeonPriest001", 16, "CheckTargetActorName", "Obj_DungeonClearSeal"},
    {"Demo033_0", 2, "CheckTargetActorName", "Obj_DungeonClearSeal"},
    {"Demo604_0", 2, "CheckTargetActorName", "Obj_DungeonClearSeal"},
    // Goddess Statues: Demo034_0's own <GetMatome>, asked for a heart or a
    // stamina vessel. Only this parameter decides the item; the flow counts the
    // trade (Npc_Goddess_UtuwaSum += 4) after handing it over.
    {"Demo034_0", 84, "CheckTargetActorName", "Obj_HeartUtuwa_A_01"},
    {"Demo034_0", 77, "CheckTargetActorName", "Obj_StaminaUtuwa_A_01"},
    // The Champions, once their Divine Beast is free.
    {"ClearRemains", 0, "CheckTargetActorName", "Obj_HeroSoul_Rito"},
    {"ClearRemains", 1, "CheckTargetActorName", "Obj_HeroSoul_Zora"},
    {"ClearRemains", 2, "CheckTargetActorName", "Obj_HeroSoul_Goron"},
    {"ClearRemains", 5, "CheckTargetActorName", "Obj_HeroSoul_Gerudo"},
    // Hidden Koroks, on the ground and in the air. One flow, loaded from the
    // title screen on, serves all 900: KorokHook says which one it is.
    {"Demo017_0", 12, "CheckTargetActorName", "Obj_KorokNuts"},
    {"Demo017_0", 43, "CheckTargetActorName", "Obj_KorokNuts"},
};
// Where Hestu, and the scenes around him, look whether Link has a Korok Seed. With Slot Up items
// to find (slots.hpp) he looks for something Link never has, and so asks for nothing and gives nothing.
struct SeedCheck { const char* flowchart; uint16_t event; };
inline constexpr SeedCheck kSeedChecks[] = {
    // datagen/check_events.py compares these, too
    {"Npc_OldKorok", 12},   {"Npc_OldKorok", 83},   {"Npc_OldKorok", 103},  {"Npc_OldKorok", 125},      {"Npc_OldKorok", 142},   {"Npc_OldKorok", 208},
    {"Npc_OldKorok", 237},  {"OldKorok_Help", 33},  {"OldKorok_Help", 119}, {"OldKorok_Help", 121},     {"OldKorok_Help", 131},  {"OldKorok_Help", 145},
    {"OldKorok_Help", 152}, {"OldKorok_Help", 160}, {"OldKorok_Help", 162}, {"Npc_OldKorok_Forest", 0}, {"Npc_OldKorok_Rvs", 0}, {"Npc_OldKorok_WetLand", 0},
};
// All of them: those above, the side quests' rewards (quest_table.hpp), Hestu's.
inline constexpr unsigned kOwnCount = sizeof(kPatches) / sizeof(kPatches[0]), kFirstSeedCheck = kOwnCount + QuestTable::kCallCount,
                          kPatchCount = kFirstSeedCheck + sizeof(kSeedChecks) / sizeof(kSeedChecks[0]);
inline constexpr Patch PatchAt(unsigned i) {
    if (i < kOwnCount) return kPatches[i];
    if (i < kFirstSeedCheck) {
        const QuestTable::Call& c = QuestTable::kCalls[i - kOwnCount];
        return {c.flowchart, c.event, "CheckTargetActorName", c.vanilla};
    }
    return {kSeedChecks[i - kFirstSeedCheck].flowchart, kSeedChecks[i - kFirstSeedCheck].event, "PorchItemName", "Obj_KorokNuts"};
}

// Where Link is, as spot numbers (placement.hpp), or -1.
inline int g_Shrine = -1, g_Trade = -1;
inline int g_Korok = -1;                // the Korok found last, as a spot number

inline const char* MapName() { return GameCalls::MapName(); }     // "Dungeon012", "RemainsWater", ...; null if unknown
inline int CurrentShrine() {             // the spot of its monk
    const int n = ShrineNumber(MapName());
    return n < 0 ? -1 : MonkSpot(static_cast<unsigned>(n));
}
inline unsigned TradesMade() {           // with all Goddess Statues together
    const int sum = GameCalls::GetS32("Npc_Goddess_UtuwaSum");             // of Spirit Orbs
    return sum < 0 ? 0 : sum / 4 < static_cast<int>(kStatueCount) ? static_cast<unsigned>(sum) / 4 : kStatueCount;
}
inline int CurrentTrade() { return TradesMade() < kStatueCount ? static_cast<int>(kFirstStatue + TradesMade()) : -1; }

inline int Item(unsigned patch) {
    const Run& r = CurrentRun();
    if (!r.active) return -1;
    if (patch >= kFirstSeedCheck) return r.values[Id::SlotItems] ? kHintItem : -1;
    if (patch == kOldMan) return r.placement.oldMan < kItemCount ? r.placement.oldMan : -1;
    int spot;
    if (patch >= kOwnCount) spot = static_cast<int>(kFirstQuest + QuestTable::kCalls[patch - kOwnCount].quest);
    else if (patch >= kFirstFound) spot = g_Korok;
    else if (patch >= kFirstFreed) spot = static_cast<int>(kFirstChampion + patch - kFirstFreed);
    else if (patch >= kFirstTrade) spot = g_Trade;
    else spot = g_Shrine;
    if (spot < 0) return -1;
    const uint16_t item = r.placement.spot[spot];
    return item < kItemCount ? item : -1;
}

// Slots we repointed, per loaded file, so Unrelocate can put them back.
struct Applied { uintptr_t file; uintptr_t* slot; uintptr_t orig; unsigned patch; };
using Lock = OneAtATime<Applied>;   // loader and save threads both get here
inline Applied g_Applied[128];
inline unsigned g_AppliedCount = 0;

inline void Point(const Applied& a) {
    const int item = Item(a.patch);
    *a.slot = item >= 0 ? reinterpret_cast<uintptr_t>(&g_Names[item]) : a.orig;
    base::Log(a.patch < kFirstSeedCheck ? "Events: %s event %u gives %s" : "Events: %s event %u looks for %s", PatchAt(a.patch).flowchart,
              PatchAt(a.patch).event, item >= 0 ? kItemNames[item] : "its vanilla item");
}
inline void Forget(uintptr_t file) {
    unsigned w = 0;
    for (unsigned i = 0; i < g_AppliedCount; ++i)
        if (g_Applied[i].file != file) g_Applied[w++] = g_Applied[i];
    g_AppliedCount = w;
}
inline void Restore(uintptr_t file) {
    unsigned n = 0;
    for (unsigned i = 0; i < g_AppliedCount; ++i)
        if (g_Applied[i].file == file) { *g_Applied[i].slot = g_Applied[i].orig; ++n; }
    Forget(file);
    if (n) base::Log("Events: restored %u slot(s) before unload", n);
}

inline bool ResStrEq(uintptr_t res, const char* s) {
    if (!InMemory(res) || (res & 1)) return false;
    const uint16_t n = *reinterpret_cast<const uint16_t*>(res);
    const char* c = reinterpret_cast<const char*>(res + 2);
    for (uint16_t i = 0; i < n; ++i) if (!s[i] || c[i] != s[i]) return false;
    return s[n] == '\0';
}

inline uintptr_t U64(uintptr_t p) { return *reinterpret_cast<const uintptr_t*>(p); }
// A pointer, number or truth value as the 8 bytes it has in such a file once that is loaded. The Wii U's are 4 bytes long and come first, then 4 unused ones.
inline constexpr uint64_t Wide(uintptr_t v) {
#if WIIU_BUILD
    return static_cast<uint64_t>(v) << 32;
#else
    return v;
#endif
}

// Which parameter of a container `key` is, -1: none.
inline int ParamIndex(uintptr_t container, const char* key) {
    constexpr uint32_t kMost = 255;
    if (!InMemory(container) || *reinterpret_cast<const uint8_t*>(container) != 1) return -1;
    const uintptr_t dict = U64(container + 8);
    if (!InMemory(dict) || __builtin_memcmp(reinterpret_cast<const void*>(dict), "DIC ", 4) != 0) return -1;
    const uint32_t n = *reinterpret_cast<const uint32_t*>(dict + 4);
    for (uint32_t i = 0; i < n && i < kMost; ++i) if (ResStrEq(U64(dict + 0x18 + 0x10 * i + 8), key)) return static_cast<int>(i);
    return -1;
}
// Where the pointer to its text is, null: there is none, or it is no text.
inline uintptr_t* FindStringParam(uintptr_t container, const char* key) {
    constexpr uint8_t kText = 5;
    const int i = ParamIndex(container, key);
    const uintptr_t item = i < 0 ? 0 : U64(container + 0x10 + 8 * static_cast<uintptr_t>(i));
    if (!InMemory(item) || *reinterpret_cast<const uint8_t*>(item) != kText) return nullptr;
    return reinterpret_cast<uintptr_t*>(item + 0x10);
}

// Called under Lock with a flow that has been loaded, or is about to go.
using OnFlow = void (*)(uintptr_t file);
inline Callbacks<OnFlow, 8> g_OnLoad, g_OnUnload;

// f(flowchart, name) for each one in a loaded file; the name is a length and the text.
template <typename F> void EachFlow(uintptr_t file, F&& f) {
    if (!InMemory(file) || __builtin_memcmp(reinterpret_cast<const void*>(file), "BFEVFL", 6) != 0) return;
    const uint16_t count = *reinterpret_cast<const uint16_t*>(file + 0x20);
    const uintptr_t list = U64(file + 0x28);
    if (!InMemory(list)) return;
    for (uint16_t i = 0; i < count && i < 16; ++i) {
        const uintptr_t flow = U64(list + 8 * i);
        if (!InMemory(flow) || __builtin_memcmp(reinterpret_cast<const void*>(flow), "EVFL", 4) != 0) continue;
        if (const uintptr_t name = U64(flow + 0x20); InMemory(name)) f(flow, name);
    }
}

inline void PatchFile(uintptr_t file) {
    EachFlow(file, [&](uintptr_t fc, uintptr_t name) {
        const uint16_t nev = *reinterpret_cast<const uint16_t*>(fc + 0x16);
        const uintptr_t events = U64(fc + 0x30);
        for (unsigned k = 0; k < kPatchCount; ++k) {
            const Patch pt = PatchAt(k);
            if (!ResStrEq(name, pt.flowchart) || pt.event >= nev || !InMemory(events)) continue;
            const uintptr_t e = events + 0x28u * pt.event;
            if (*reinterpret_cast<const uint8_t*>(e + 8) != (k < kFirstSeedCheck ? 4 : 1)) {     // 4 = subflow, 1 = switch; both have their parameters at +0x10
                base::Log("Events: %s event %u is of another kind - left alone", pt.flowchart, pt.event);
                continue;
            }
            uintptr_t* slot = FindStringParam(U64(e + 0x10), pt.key);
            if (!slot) { base::Log("Events: %s event %u has no %s - left alone", pt.flowchart, pt.event, pt.key); continue; }
            if (ResStrEq(*slot, pt.vanilla)) {
                if (g_AppliedCount >= sizeof(g_Applied) / sizeof(g_Applied[0])) {
                    base::Log("Events: too many patched files loaded - %s left alone", pt.flowchart);
                    continue;
                }
                g_Applied[g_AppliedCount] = {file, slot, *slot, k};
                Point(g_Applied[g_AppliedCount++]);
            } else {
                base::Log("Events: %s event %u %s is not %s - left alone", pt.flowchart, pt.event, pt.key, pt.vanilla);
            }
        }
    });
}

// Makes a loaded flow ready: afterwards every pointer in the file is an absolute address.
inline base::Hook<void*(void* file)> ResCastHook;
inline void* OnResCast(void* file) {
    void* r = ResCastHook.original(file);
    if (r) {
        Lock lock;
        Forget(reinterpret_cast<uintptr_t>(r));  // stale entries of a file freed without Unrelocate
        PatchFile(reinterpret_cast<uintptr_t>(r));
        for (const OnFlow f : g_OnLoad) f(reinterpret_cast<uintptr_t>(r));
    }
    return r;
}

// Turns pointers back into offsets from the file when it is unloaded. An offset to our string would point at garbage once the file is made ready
// somewhere else, so every patched place gets its own pointer back first. Places are remembered even while they hold the usual item: a flow can stay
// loaded from one run to the next, and Refresh() then points it anew.
inline base::Hook<void(void* file)> UnrelocateHook;
inline void OnUnrelocate(void* file) {
    { Lock lock; Restore(reinterpret_cast<uintptr_t>(file)); for (const OnFlow f : g_OnUnload) f(reinterpret_cast<uintptr_t>(file)); }
    UnrelocateHook.original(file);
}

inline void PointAll() {
    Lock lock;
    for (unsigned i = 0; i < g_AppliedCount; ++i) Point(g_Applied[i]);
}

// The Korok whose AI this is starts its event.
inline base::Hook<void(uintptr_t ai)> KorokHook;
inline void OnKorok(uintptr_t ai) {
    if (CurrentRun().active) {
        const uintptr_t actor = InMemory(ai) ? U64(ai + game::in::ai::actor) : 0;
        const uint32_t hash = InMemory(actor) ? EnemyHooks::impl::MapId(actor) : 0;
        const int spot = FindKorok(hash);
        base::Log("Korok: %u is spot %d", hash, spot);
        if (spot != g_Korok) { g_Korok = spot; PointAll(); }
    }
    KorokHook.original(ai);
}

}  // namespace impl

// The current run changed: repoint what is already loaded.
inline void Refresh() { impl::PointAll(); }

// Once per frame while Link exists. The game's own readers of both values are
// a load and a lookup, so this costs next to nothing.
inline void Tick() {
    if (!CurrentRun().active) return;
    const int shrine = impl::CurrentShrine(), trade = impl::CurrentTrade();
    if (shrine == impl::g_Shrine && trade == impl::g_Trade) return;
    impl::g_Shrine = shrine;
    impl::g_Trade = trade;
    base::Log("Events: shrine %d, statue trade %d", shrine, trade < 0 ? -1 : trade - static_cast<int>(kFirstStatue));
    Refresh();
}

inline void Init() {
    impl::BuildNames();
    impl::ResCastHook.Set(game::ResEventFlowFile_ResCast, impl::OnResCast);
    impl::UnrelocateHook.Set(game::ResEventFlowFile_Unrelocate, impl::OnUnrelocate);
    impl::KorokHook.Set(game::HiddenKorokRoot_callHiddenKorokFoundDemo, impl::OnKorok);
}

#else
inline void Init() {}
inline void Tick() {}
inline void Refresh() {}
#endif

}  // namespace Rando::Events
