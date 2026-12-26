#pragma once
// While Link can't talk (abilities.hpp), anyone he speaks to says one line of
// nonsense, and that is all.
//
// Talking to someone starts an entry point of an event flow. talk_table.hpp
// (datagen/gen_talk_table.py) says, per flow and speaker, which entries those are, an
// existing Demo_Talk action to go by (`line`), and an event that only those entries
// lead to (`victim`). In memory, once the flow is loaded (events.hpp):
//   - the victim becomes a copy of that action, with nothing after it. Its parameters
//     are a copy, too, except: the text is one of ours, in the message file the
//     original line is from (the game doesn't open the box unless it has loaded that
//     file); the box closes afterwards;
//   - the entries start at the victim.
// All of it is put back when Link learns to talk, when another run is loaded, and
// before the game unloads the file: Unrelocate must find its own pointers.
//
// Scenes of the Old Man that the story needs have rows of their own: he says his one
// line, and the scene goes on at `next`, with its ending. And without Riding, Sidon
// says so instead of taking Link along (kRide).
//
// The game knows a flow's actions by asking, when it sets up an event, which ones the
// entry can reach (evfl::FlowchartContext::Builder::Build, 1.5.0 0xc8917c, 1.9.0
// 0xa3c70). An action it didn't find then does nothing later on, also not once Link can
// talk: the Old Man on the Temple of Time gave his item and the story stood still
// (0.15.1). So the game gets to see the original flow there (BuildHook).
//
// What people say when nobody asked, and everything the table doesn't have, is made
// nonsense where texts are looked up: Instead(). getMessageSet (0xbe473c / 0xf691e0) is
// asked for a message file by name; SetHook remembers which one it handed out.
//
// Our own texts are looked up by their label, which own_item_hooks.hpp answers.
#include <atomic>
#include <cstdint>
#include "../base/game_module.hpp"
#include "../base/hook.hpp"
#include "../base/log.hpp"
#include "../game/addresses.hpp"
#include "events.hpp"
#include "notice.hpp"
#include "own_items.hpp"
#include "talk_table.hpp"
#include "talk_table_100.hpp"
#include "../game/versions.hpp"

namespace Rando::TalkTable { inline const Table* g_Table = &v190::kTable; }     // the running game's

namespace Rando::Talk {

#if SWITCH_BUILD

inline const void* (*g_OnFile)(const void* set, const char* name, bool talked) = nullptr;      // inlined.hpp: the file the game gets for one it asked for

namespace impl {

using Events::impl::Plausible;
using Events::impl::ResStrEq;
using Events::impl::U64;

inline constexpr unsigned kEventSize = 0x28, kEntrySize = 0x20, kMaxParams = 16, kMaxSlots = 256;

struct Param { uint8_t type, pad; uint16_t count; uint32_t pad2; uint64_t dict, value; };
struct Slot {
    uintptr_t file;                    // 0: free
    uintptr_t flow, events, entries;
    uint16_t row;
    uint8_t held;                      // the game is looking at the flow: stay off
    bool on;
    uint8_t was[kEventSize], now[kEventSize];
    uint64_t box[2 + kMaxParams];      // the parameters: {type, count}, names, one pointer each
    Param text, yes, no;
    struct { uint16_t len; char s[78]; } message;
};
inline Slot g_Slots[kMaxSlots];
inline bool g_Locked = false, g_NoRide = false;

inline uint16_t& EntryEvent(const Slot& s, const TalkTable::Entry& e) {
    return *reinterpret_cast<uint16_t*>(s.entries + kEntrySize * e.index + 0x1c);
}
inline void Turn(Slot& s, bool on) {
    if (s.on == on) return;
    s.on = on;
    const TalkTable::Row& r = TalkTable::g_Table->rows[s.row];
    void* victim = reinterpret_cast<void*>(s.events + kEventSize * r.victim);
    if (on) __builtin_memcpy(victim, s.now, kEventSize);
    for (unsigned i = 0; i < r.count; ++i) {
        const TalkTable::Entry& e = TalkTable::g_Table->entries[r.first + i];
        EntryEvent(s, e) = on ? r.victim : e.event;
    }
    if (!on) __builtin_memcpy(victim, s.was, kEventSize);
}

inline bool Want(const Slot& s) {
    return !s.held && (TalkTable::g_Table->rows[s.row].lock == TalkTable::kRide ? g_NoRide && !g_Locked : g_Locked);
}
// Everything as it should be. Off first: two rows can turn the same entry.
inline void Settle() {
    for (Slot& s : g_Slots) if (s.file && !Want(s)) Turn(s, false);
    for (Slot& s : g_Slots) if (s.file && Want(s)) Turn(s, true);
}

// Which parameter `key` is, -1: none.
inline int ParamIndex(uintptr_t box, const char* key) {
    if (!Plausible(box) || *reinterpret_cast<const uint8_t*>(box) != 1) return -1;
    const uintptr_t dict = U64(box + 8);
    if (!Plausible(dict) || __builtin_memcmp(reinterpret_cast<const void*>(dict), "DIC ", 4) != 0) return -1;
    const uint32_t n = *reinterpret_cast<const uint32_t*>(dict + 4);
    if (n > kMaxParams || n != *reinterpret_cast<const uint16_t*>(box + 2)) return -1;
    for (uint32_t i = 1; i <= n; ++i) if (ResStrEq(U64(dict + 8 + 0x10 * i + 8), key)) return static_cast<int>(i) - 1;
    return -1;
}

// Fills everything but `file`, `on` and what is in the game's memory.
inline bool Prepare(Slot& s, uintptr_t fc, unsigned row) {
    const TalkTable::Row& r = TalkTable::g_Table->rows[row];
    s.flow = fc;
    s.events = U64(fc + 0x30);
    s.entries = U64(fc + 0x40);
    s.row = static_cast<uint16_t>(row);
    // Of the flows in the table, 1.6.0 has one with an event less at its end, and is the same otherwise.
    const uint16_t events = game::running->content == game::Content::k160 && Eq(r.flow, "MiniGame_HorseRace") ? 262 : r.events;
    if (*reinterpret_cast<const uint16_t*>(fc + 0x16) != events || !Plausible(s.events) || !Plausible(s.entries)) return false;
    const uint16_t entries = *reinterpret_cast<const uint16_t*>(fc + 0x18);
    for (unsigned i = 0; i < r.count; ++i) {
        const TalkTable::Entry& e = TalkTable::g_Table->entries[r.first + i];
        if (e.index >= entries || EntryEvent(s, e) != e.event) return false;
    }
    const uintptr_t victim = s.events + kEventSize * r.victim;
    __builtin_memcpy(s.was, reinterpret_cast<const void*>(victim), kEventSize);
    if (r.line == TalkTable::kNone) {                                           // it only goes on elsewhere
        if (s.was[8] != 0) return false;
        __builtin_memcpy(s.now, s.was, kEventSize);
        __builtin_memcpy(s.now + 0x0a, &r.next, 2);
        return true;
    }
    const uintptr_t line = s.events + kEventSize * r.line, box = U64(line + 0x10);
    const int text = ParamIndex(box, "MessageId"), close = ParamIndex(box, "IsCloseMessageDialog");
    if (*reinterpret_cast<const uint8_t*>(line + 8) != 0 || text < 0 || close < 0) return false;      // 0: an action
    const uintptr_t item = U64(box + 0x10 + 8 * static_cast<unsigned>(text));
    const uintptr_t id = Plausible(item) && *reinterpret_cast<const uint8_t*>(item) == 5 ? U64(item + 0x10) : 0;
    if (!Plausible(id)) return false;

    // "EventFlowMsg/Npc_X:Label" -> "EventFlowMsg/Npc_X:RandoTalk3"
    const uint16_t len = *reinterpret_cast<const uint16_t*>(id);
    const char* from = reinterpret_cast<const char*>(id + 2);
    unsigned n = 0;
    while (n < len && from[n] != ':') ++n;
    if (n == len || n + 1 + Len(kBabbleLabel) + 2 > sizeof(s.message.s)) return false;
    unsigned k = 0;
    for (; k <= n; ++k) s.message.s[k] = from[k];
    for (const char* c = kBabbleLabel; *c; ++c) s.message.s[k++] = *c;
    s.message.s[k++] = r.lock == TalkTable::kRide ? 'R' : static_cast<char>('0' + row % kBabbleCount);
    s.message.s[k] = '\0';
    s.message.len = static_cast<uint16_t>(k);

    s.text = {5, 0, 1, 0, 0, reinterpret_cast<uintptr_t>(&s.message)};
    s.yes = {3, 0, 1, 0, 0, 0x80000001u};
    s.no = {3, 0, 1, 0, 0, 0};
    const uint16_t count = *reinterpret_cast<const uint16_t*>(box + 2);
    __builtin_memcpy(s.box, reinterpret_cast<const void*>(box), 0x10 + 8u * count);
    s.box[2 + text] = reinterpret_cast<uintptr_t>(&s.text);
    s.box[2 + close] = reinterpret_cast<uintptr_t>(&s.yes);
    if (const int i = ParamIndex(box, "IsWaitFinish"); i >= 0) s.box[2 + i] = reinterpret_cast<uintptr_t>(&s.yes);
    if (const int i = ParamIndex(box, "IsOverWriteLabelActorName"); i >= 0) s.box[2 + i] = reinterpret_cast<uintptr_t>(&s.no);

    __builtin_memcpy(s.now, reinterpret_cast<const void*>(line), kEventSize);
    __builtin_memcpy(s.now, s.was, 8);                                          // its own name
    __builtin_memcpy(s.now + 0x0a, &r.next, 2);
    const uint64_t mine = reinterpret_cast<uintptr_t>(s.box);
    __builtin_memcpy(s.now + 0x10, &mine, 8);
    return true;
}

inline int CompareName(uintptr_t res, const char* s) {      // a flow's name with ours
    const uint16_t n = *reinterpret_cast<const uint16_t*>(res);
    const char* c = reinterpret_cast<const char*>(res + 2);
    for (uint16_t i = 0; i < n; ++i) if (!s[i] || c[i] != s[i]) return static_cast<uint8_t>(c[i]) < static_cast<uint8_t>(s[i]) ? -1 : 1;
    return s[n] ? -1 : 0;
}

// Both under Events::impl::Lock.
inline void OnLoad(uintptr_t file) {
    for (Slot& s : g_Slots) if (s.file == file) s.file = 0;       // of a file freed without Unrelocate
    if (!Plausible(file) || __builtin_memcmp(reinterpret_cast<const void*>(file), "BFEVFL", 6) != 0) return;
    const uint16_t flows = *reinterpret_cast<const uint16_t*>(file + 0x20);
    const uintptr_t list = U64(file + 0x28);
    if (!Plausible(list)) return;
    for (uint16_t f = 0; f < flows && f < 16; ++f) {
        const uintptr_t fc = U64(list + 8 * f);
        if (!Plausible(fc) || __builtin_memcmp(reinterpret_cast<const void*>(fc), "EVFL", 4) != 0) continue;
        const uintptr_t name = U64(fc + 0x20);
        if (!Plausible(name)) continue;
        unsigned lo = 0, hi = TalkTable::g_Table->rowCount;
        while (lo < hi) {
            const unsigned mid = (lo + hi) / 2;
            if (CompareName(name, TalkTable::g_Table->rows[mid].flow) > 0) lo = mid + 1; else hi = mid;
        }
        for (; lo < TalkTable::g_Table->rowCount && CompareName(name, TalkTable::g_Table->rows[lo].flow) == 0; ++lo) {
            Slot* s = nullptr;
            for (Slot& at : g_Slots) if (!at.file) { s = &at; break; }
            if (!s) { base::Log("Talk: too many flows loaded - %s left alone", TalkTable::g_Table->rows[lo].flow); break; }
            if (!Prepare(*s, fc, lo)) { base::Log("Talk: %s is not what was expected - left alone", TalkTable::g_Table->rows[lo].flow); continue; }
            s->file = file;
            s->on = false;
            s->held = 0;
        }
    }
    Settle();
}
inline void OnUnload(uintptr_t file) {
    for (Slot& s : g_Slots) if (s.file == file) { Turn(s, false); s.file = 0; }
}

// The builder starts with the first and the last+1 of the flowcharts it looks at.
inline unsigned Hold(uintptr_t builder, int by) {
    const uintptr_t first = U64(builder), last = U64(builder + 8);
    if (!Plausible(first) || last <= first || last - first > 8 * 64) return 0;
    unsigned n = 0;
    Events::impl::Lock lock;
    for (uintptr_t p = first; p < last; p += 8)
        for (Slot& s : g_Slots) if (s.file && s.flow == U64(p) && (by > 0 || s.held)) { s.held = static_cast<uint8_t>(s.held + by); ++n; }
    if (n) Settle();
    return n;
}
inline base::Hook<bool(uintptr_t builder, void* result, void* context, void* allocate)> BuildHook;
inline bool OnBuild(uintptr_t builder, void* result, void* context, void* allocate) {
    const bool any = Plausible(builder) && Hold(builder, 1) != 0;
    const bool ok = BuildHook.original(builder, result, context, allocate);
    if (any) Hold(builder, -1);
    return ok;
}

// Message files handed out, by where they are in memory: the address, and its place in
// kFiles in the upper 16 bits. Asked for again before every text, so it stays right.
inline std::atomic<uint64_t> g_Sets[256];
inline std::atomic<uint64_t>& SetAt(uintptr_t set) { return g_Sets[(set >> 3 ^ set >> 11) & 255]; }

inline int FindHash(const uint32_t* list, unsigned count, uint32_t h) {
    unsigned lo = 0, hi = count;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        if (list[mid] < h) lo = mid + 1; else hi = mid;
    }
    return lo < count && list[lo] == h ? static_cast<int>(lo) : -1;
}
inline constexpr char kOurSet = 0;
inline base::Hook<const void*(uintptr_t mgr, const Chests::impl::PlainSafeString* name)> SetHook;
inline const void* OnSet(uintptr_t mgr, const Chests::impl::PlainSafeString* name) {
    const char* file = name ? name->top : nullptr;
    if (file && Eq(file, Notice::kFile)) return g_OnFile ? g_OnFile(nullptr, file, false) : &kOurSet;       // notice.hpp's texts are in no file
    const void* set = SetHook.original(mgr, name);
    if (!set || !file) return set;
    const uintptr_t p = reinterpret_cast<uintptr_t>(set);
    const int at = StartsWith(file, "EventFlowMsg/") ? FindHash(TalkTable::g_Table->files, TalkTable::g_Table->fileCount, Fnv32(file + 13)) : -1;
    std::atomic<uint64_t>& slot = SetAt(p);
    if (at >= 0) slot.store(p | static_cast<uint64_t>(at + 1) << 48, std::memory_order_relaxed);
    else if ((slot.load(std::memory_order_relaxed) & 0xffffffffffffull) == p) slot.store(0, std::memory_order_relaxed);
    return g_OnFile ? g_OnFile(set, file, at >= 0) : set;
}

}  // namespace impl

// What someone says instead of a text of the game, whether Link can talk or not. Null: that text.
// Hestu, when he has no use for Korok Seeds, and the Great Deku Tree without the Master Sword.
inline constexpr const char16_t* kHestuSays = u"Shalaka! Korok Seeds are of no use to me\nany more. But I heard there are things\nout there that let you carry more gear!";
inline constexpr const char16_t* kDekuSays = u"Sorry, but Zelda never gave me the\nMaster Sword. It must be in a chest\nsomewhere in Hyrule.";
inline const char16_t* Answer(const void* set, const char* label) {
    static constexpr uint32_t kHestu[] = {Fnv32("Npc_OldKorok:talk32"), Fnv32("OldKorok_Help:Talk12"), Fnv32("Npc_OldKorok_Forest:talk02"),
                                          Fnv32("Npc_OldKorok_Rvs:talk02"), Fnv32("Npc_OldKorok_WetLand:talk02")};
    static constexpr uint32_t kSword = Fnv32("Get_MasterSword");
    const Run& r = CurrentRun();
    if (!r.active || !set || !label || (!r.values[Id::SlotItems] && r.values[Id::MasterSword] != Val::SwordChest)) return nullptr;
    const uintptr_t p = reinterpret_cast<uintptr_t>(set);
    const uint64_t known = impl::SetAt(p).load(std::memory_order_relaxed);
    if ((known & 0xffffffffffffull) != p) return nullptr;
    const uint32_t file = TalkTable::g_Table->files[(known >> 48) - 1];
    if (file == kSword) return r.values[Id::MasterSword] == Val::SwordChest && StartsWith(label, "Deku_Cancel") ? kDekuSays : nullptr;
    if (r.values[Id::SlotItems]) for (uint32_t h : kHestu) if (h == Fnv32(label, Fnv32(":", file))) return kHestuSays;
    return nullptr;
}

// While Link can't talk: what is said instead of a text of `length` letters. Null: that text.
inline const char16_t* Instead(const void* set, const char* label, int length) {
    if (!impl::g_Locked || !set || !label || length <= 0) return nullptr;
    const uintptr_t p = reinterpret_cast<uintptr_t>(set);
    const uint64_t known = impl::SetAt(p).load(std::memory_order_relaxed);
    if ((known & 0xffffffffffffull) != p) return nullptr;
    const uint32_t h = Fnv32(label, Fnv32(":", TalkTable::g_Table->files[(known >> 48) - 1]));
    if (impl::FindHash(TalkTable::g_Table->others, TalkTable::g_Table->otherCount, h) >= 0) return nullptr;
    return length < 14 ? kShortBabble[h % 4] : kBabble[h % kBabbleCount];
}

inline void SetLocked(bool talk, bool ride) {
    Events::impl::Lock lock;
    if (impl::g_Locked == talk && impl::g_NoRide == ride) return;
    impl::g_Locked = talk;
    impl::g_NoRide = ride;
    impl::Settle();
    unsigned n = 0, on = 0;
    for (const impl::Slot& s : impl::g_Slots) { n += s.file != 0; on += s.file && s.on; }
    base::Log("Talk: %s, riding %s, %u of %u loaded conversation(s) changed", talk ? "locked" : "unlocked", ride ? "locked" : "unlocked", on, n);
}

inline void Init() {
    if (game::running->content == game::Content::k100) TalkTable::g_Table = &TalkTable::v100::kTable;
    Events::impl::g_OnLoad[0] = impl::OnLoad;
    Events::impl::g_OnUnload[0] = impl::OnUnload;
    impl::BuildHook.Set(game::at->Builder_Build, impl::OnBuild);
    impl::SetHook.Set(game::at->MessageMgr_getMessageSet, impl::OnSet);
}

#else
inline void SetLocked(bool, bool) {}
inline void Init() {}
#endif

}  // namespace Rando::Talk
