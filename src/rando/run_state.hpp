#pragma once
// The run being played, and the file that carries it inside a save.
//
// Next to each slot's game_data.sav the mod keeps botw_rando.sav (save_file.hpp
// does the reading and writing). It holds the RandomizerVersion that made the
// run, the seed, every setting, and the FINISHED placement of every item.
//
// Why an update of the mod can't break a save: DeserializeRun().
//
// Layout, little-endian:
//   u32 magic 'BRSV'   u16 format   u16 header size
//   u32 RandomizerVersion           u32 logic version
//   u64 seed           char[20] seed text
//   u16 setting count  u16 chest count
//   u32 Old Man item name hash (0 = vanilla)
//   u16 spot count     u16 reserved                      (format 2 and up)
//   u32 run id                                           (0.9.0 and up)
//   u32 hints: spent   u32 hints: paid
//   u8[20] regions known   u8[20] positions known        (0.11.0 and up)
//   u32 milliseconds played   u32 1: Ganon is defeated   (1.1.0 and up)
//   u32 regions checked   u32[48] when what was found   u16[4] places searched (Record)   (1.4.0 and up)
//   -- header ends (header size bytes; newer builds may append fields) --
//   settings: { u32 key hash, i32 value } * count
//   chests:   { u32 chest hash, u32 item name hash } * count
//   spots:    { u32 SpotKey hash, u32 item name hash } * count, only those not
//             vanilla: monks, statues, champions, heart containers, Koroks (format 2)
//   u32 CRC-32 of everything before it
#include <atomic>
#include <cstdint>
#include "generate.hpp"
#include "mystery.hpp"
#include "version.hpp"
#include "keywords.hpp"

namespace Rando {

// The hints bought in this run (hints.hpp). A target is a shrine (0 - 119), a
// Divine Beast (120 - 123) or an item (128 and up, in the order of Hints::kItems).
//
// Buying only adds to `spent`. The seeds leave the inventory once the game goes
// on (hint_host.hpp), which adds to `paid`. Both are saved, so saving in between
// neither loses nor gives back anything. Each is written by one thread only.
struct HintBook {
    static constexpr unsigned kTargets = 160;
    uint32_t spent, paid;
    uint8_t region[kTargets / 8], exact[kTargets / 8];
    uint32_t checked;                        // regions, a bit each: he knows whether he needs anything there
    uint32_t Owed() const { return spent > paid ? spent - paid : 0; }
    static bool Has(const uint8_t (&m)[kTargets / 8], unsigned t) { return t < kTargets && (m[t / 8] >> (t % 8) & 1); }
    static void Set(uint8_t (&m)[kTargets / 8], unsigned t) { if (t < kTargets) m[t / 8] = static_cast<uint8_t>(m[t / 8] | 1u << (t % 8)); }
};

// For the summary at the end (summary.hpp). A goal is one of Route::Goal.
struct Record {
    static constexpr unsigned kGoals = 48;
    static constexpr uint32_t kUnknown = ~0u;
    uint32_t found[kGoals];                  // the time in milliseconds, and 1; 0: not yet; kUnknown: in a version that didn't write it down
    uint16_t chests, koroks, shrines, rest;  // searched, counted when Ganon was defeated
};

struct Run {
    bool active;              // false: the plain game, nothing is touched
    uint32_t version;         // the RandomizerVersion that started this run
    uint32_t logic;
    uint64_t seed;
    uint32_t id;              // tells two runs of the same seed apart; 0 in older saves
    char seedText[20];
    Values values;
    Placement placement;
    HintBook hints;
    uint32_t playedMs;        // when it was saved; run_clock.hpp has the time now
    bool done;                // Ganon is defeated: the time is final
    Record record;
};

// Two of them: a new run is built in the spare one and then made current in a
// single store, so whoever asks CurrentRun() never sees half a run. Active()
// has its own copy of the settings: while that changes it can answer with some
// of the old and some of the new ones. Nothing is played then.
inline Run g_Runs[2];
inline std::atomic<uint32_t> g_RunIndex{0};
inline Run& CurrentRun() { return g_Runs[g_RunIndex.load(std::memory_order_acquire)]; }
inline Run& SpareRun() { return g_Runs[g_RunIndex.load(std::memory_order_relaxed) ^ 1u]; }
inline void PublishRun() {
    ActiveValues() = SpareRun().values;
    g_RunIndex.fetch_xor(1u, std::memory_order_release);
}

enum class LoadResult : uint8_t { Ok, OkOlder, OkNewer, NoFile, Damaged, TooNew, Unread };

inline void CopySeedText(char (&dst)[20], const char* src) {
    unsigned i = 0;
    for (; i < 19 && src[i]; ++i) dst[i] = src[i];
    for (; i < 20; ++i) dst[i] = '\0';
}

inline void BuildRun(Run& r, const Values& v, const char* seedText, uint32_t id = 1) {
    r.active = true;
    r.version = Pack(kRandomizerVersion);
    r.logic = kLogicVersion;
    r.seed = SeedFromText(seedText);
    CopySeedText(r.seedText, seedText);
    r.id = id ? id : 1;
    r.values = v;
    if (!g_DlcInstalled || g_FirstVersion) r.values[Id::Dlc] = 0;
    Retire(r.values);
    RollSettings(r.values, r.seed);
    Derive(r.values);
    r.hints = HintBook{};
    r.playedMs = 0;
    r.done = false;
    r.record = Record{};
    Generate(r.values, r.seed, r.placement);
}
inline void ClearRun(Run& r) {
    r.active = false;
    r.version = r.logic = r.id = 0;
    r.seed = 0;
    CopySeedText(r.seedText, "");
    r.values = VanillaValues();
    r.hints = HintBook{};
    r.playedMs = 0;
    r.done = false;
    r.record = Record{};
    VanillaPlacement(r.placement);
}

namespace impl {
inline constexpr uint32_t kMagic = 0x56535242u;   // "BRSV"
inline constexpr uint32_t kHeaderSize1 = 4 + 2 + 2 + 4 + 4 + 8 + 20 + 2 + 2 + 4;   // format 1
inline constexpr uint32_t kHeaderSize2 = kHeaderSize1 + 2 + 2;                     // format 2 up to 0.8.1
inline constexpr uint32_t kHeaderSize3 = kHeaderSize2 + 4;                         // 0.9.0 to 0.10.0
inline constexpr uint32_t kHeaderSize4 = kHeaderSize3 + 8 + 2 * HintBook::kTargets / 8;   // 0.11.0 to 1.0.0
inline constexpr uint32_t kHeaderSize5 = kHeaderSize4 + 8;                          // 1.1.0 to 1.3.0
inline constexpr uint32_t kHeaderSize = kHeaderSize5 + 4 + 4 * Record::kGoals + 8;

struct Writer {
    uint8_t* p; uint32_t cap, n; bool ok;
    void Bytes(const void* d, uint32_t k) {
        if (!ok || cap - n < k) { ok = false; return; }
        for (uint32_t i = 0; i < k; ++i) p[n++] = static_cast<const uint8_t*>(d)[i];
    }
    void U16(uint16_t v) { const uint8_t b[2] = {uint8_t(v), uint8_t(v >> 8)}; Bytes(b, 2); }
    void U32(uint32_t v) { U16(uint16_t(v)); U16(uint16_t(v >> 16)); }
    void U64(uint64_t v) { U32(uint32_t(v)); U32(uint32_t(v >> 32)); }
};
struct Reader {
    const uint8_t* p; uint32_t size, n; bool ok;
    void Bytes(void* d, uint32_t k) {
        if (!ok || size - n < k) { ok = false; for (uint32_t i = 0; i < k; ++i) static_cast<uint8_t*>(d)[i] = 0; return; }
        for (uint32_t i = 0; i < k; ++i) static_cast<uint8_t*>(d)[i] = p[n++];
    }
    uint16_t U16() { uint8_t b[2]; Bytes(b, 2); return static_cast<uint16_t>(b[0] | (b[1] << 8)); }
    uint32_t U32() { const uint32_t a = U16(); return a | (static_cast<uint32_t>(U16()) << 16); }
    uint64_t U64() { const uint64_t a = U32(); return a | (static_cast<uint64_t>(U32()) << 32); }
};
}  // namespace impl

inline constexpr uint32_t kRunFileMax = 64 * 1024;

// Returns the size written, 0 if it does not fit.
inline uint32_t SerializeRun(const Run& r, uint8_t* out, uint32_t cap) {
    impl::Writer w{out, cap, 0, true};
    w.U32(impl::kMagic); w.U16(kSaveFormat); w.U16(static_cast<uint16_t>(impl::kHeaderSize));
    w.U32(r.version); w.U32(r.logic); w.U64(r.seed); w.Bytes(r.seedText, 20);
    w.U16(static_cast<uint16_t>(kSettingCount)); w.U16(static_cast<uint16_t>(kChestCount));
    w.U32(r.placement.oldMan < kItemCount ? Fnv32(kItemNames[r.placement.oldMan]) : 0);
    unsigned spots = 0;
    for (uint16_t s : r.placement.spot) spots += s < kItemCount;
    w.U16(static_cast<uint16_t>(spots)); w.U16(0);
    w.U32(r.id);
    w.U32(r.hints.spent); w.U32(r.hints.paid);
    w.Bytes(r.hints.region, sizeof(r.hints.region)); w.Bytes(r.hints.exact, sizeof(r.hints.exact));
    w.U32(r.playedMs); w.U32(r.done);
    w.U32(r.hints.checked);
    for (uint32_t t : r.record.found) w.U32(t);
    w.U16(r.record.chests); w.U16(r.record.koroks); w.U16(r.record.shrines); w.U16(r.record.rest);
    for (unsigned i = 0; i < kSettingCount; ++i) {
        w.U32(Fnv32(kSettings[i].key));
        w.U32(static_cast<uint32_t>(r.values.v[i]));
    }
    static uint32_t s_Hash[kItemCount];
    for (unsigned i = 0; i < kItemCount; ++i) s_Hash[i] = Fnv32(kItemNames[i]);
    for (unsigned i = 0; i < kChestCount; ++i) { w.U32(kChests[i].hash); w.U32(s_Hash[r.placement.item[i]]); }
    for (unsigned i = 0; i < kSpotCount; ++i)
        if (r.placement.spot[i] < kItemCount) { w.U32(Fnv32(SpotKey(i).s)); w.U32(s_Hash[r.placement.spot[i]]); }
    if (!w.ok) return 0;
    w.U32(Crc32(out, w.n));
    return w.ok ? w.n : 0;
}

// Fills `r` only on success; the caller clears the run otherwise.
//
// Why an update of the mod can't break a save:
//   - The placement is loaded, not made again, so a changed shuffle doesn't move items in a run that has begun.
//   - Chests and items are stored by hash, not by their place in a table. One this build doesn't know is dropped, and that chest is vanilla.
//   - Settings are stored by key. One the save doesn't have gets its vanilla value; one this build doesn't know is ignored.
//   - Enemies and loose items are not stored: enemies.hpp and loose_items.hpp work them out from the seed when they appear. If those rules ever
//     change, the old ones must stay for runs with an older `logic`.
//   - No file, a damaged one, or a newer format: the save loads as the plain game, and the player is told why.
inline LoadResult DeserializeRun(const uint8_t* data, uint32_t size, Run& r) {
    using namespace impl;
    if (size == 0) return LoadResult::NoFile;
    if (size < kHeaderSize1 + 4) return LoadResult::Damaged;
    Reader rd{data, size, 0, true};
    if (rd.U32() != kMagic) return LoadResult::Damaged;
    // CRC first: past it, a surprising value is a version difference, not junk.
    Reader tail{data, size, size - 4, true};
    if (tail.U32() != Crc32(data, size - 4)) return LoadResult::Damaged;
    const uint16_t format = rd.U16();
    const uint16_t header = rd.U16();
    if (format > kSaveFormat) return LoadResult::TooNew;
    if (header < (format < 2 ? kHeaderSize1 : kHeaderSize2) || header > size - 4) return LoadResult::Damaged;

    static Run t;
    ClearRun(t);
    t.active = true;
    t.version = rd.U32(); t.logic = rd.U32(); t.seed = rd.U64();
    rd.Bytes(t.seedText, 20); t.seedText[19] = '\0';
    const uint32_t nSet = rd.U16(), nChest = rd.U16();
    const uint32_t oldMan = rd.U32();
    const uint32_t nSpot = format < 2 ? 0 : rd.U16();
    if (nSet * 8 + nChest * 8 + nSpot * 8 + header + 4 > size) return LoadResult::Damaged;
    if (header >= kHeaderSize3) { rd.n = kHeaderSize2; t.id = rd.U32(); }
    if (header >= kHeaderSize4) {
        t.hints.spent = rd.U32(); t.hints.paid = rd.U32();
        rd.Bytes(t.hints.region, sizeof(t.hints.region)); rd.Bytes(t.hints.exact, sizeof(t.hints.exact));
    }
    if (header >= kHeaderSize5) { t.playedMs = rd.U32(); t.done = (rd.U32() & 1) != 0; }
    if (header >= kHeaderSize) {
        t.hints.checked = rd.U32();
        for (uint32_t& f : t.record.found) f = rd.U32();
        t.record.chests = rd.U16(); t.record.koroks = rd.U16(); t.record.shrines = rd.U16(); t.record.rest = rd.U16();
    }
    rd.n = header;
    SettingsReader settings;
    for (uint32_t i = 0; i < nSet; ++i) { const uint32_t key = rd.U32(); settings.Put(key, static_cast<int32_t>(rd.U32())); }
    t.values = settings.Done();
    static uint32_t s_Hash[kItemCount];
    for (unsigned i = 0; i < kItemCount; ++i) s_Hash[i] = Fnv32(kItemNames[i]);
    auto item = [](uint32_t h) -> uint16_t {
        for (unsigned i = 0; i < kItemCount; ++i) if (s_Hash[i] == h) return static_cast<uint16_t>(i);
        return kNoItem;
    };
    for (uint32_t i = 0; i < nChest; ++i) {
        const uint32_t ch = rd.U32(), ih = rd.U32();
        const int c = FindChest(ch); const uint16_t it = item(ih);
        if (c < 0 || it == kNoItem) continue;
        t.placement.item[c] = it;
        if (it == kParagliderItem) t.placement.paragliderChest = c;
    }
    static uint32_t s_Spot[kSpotCount];
    for (unsigned s = 0; nSpot && s < kSpotCount; ++s) s_Spot[s] = Fnv32(SpotKey(s).s);
    for (uint32_t i = 0; i < nSpot; ++i) {
        const uint32_t key = rd.U32(); const uint16_t it = item(rd.U32());
        for (unsigned s = 0; s < kSpotCount && it != kNoItem; ++s) if (s_Spot[s] == key && SpotTakes(s, it)) t.placement.spot[s] = it;
    }
    // If the Paraglider's chest is unknown here, the Old Man keeps it: a run
    // must never be left without one.
    if (oldMan && t.placement.paragliderChest >= 0) t.placement.oldMan = item(oldMan);
    if (!rd.ok) return LoadResult::Damaged;
    r = t;
    const uint32_t mine = Pack(kRandomizerVersion);
    return t.version == mine ? LoadResult::Ok : t.version < mine ? LoadResult::OkOlder : LoadResult::OkNewer;
}

}  // namespace Rando
