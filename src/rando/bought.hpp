#pragma once
// The hints bought in each run, kept as a text file on the SD card.
//
// A save has them, too (run_state.hpp), but with only that, a hint was free: save, buy it, read it, load the save,
// and the seeds are back. What was read can't be taken back, so a loaded save gets the hints that were bought after
// it, and owes their price again. hint_host.hpp takes that as soon as Link has enough.
//
//   # comment
//   0123ABCD <regions of targets> <exact spots of targets> <regions checked>      the run's id, then HintBook's bits
//
// No game access here: hint_host.hpp gives it the SD card.
#include <cstddef>
#include <cstdint>
#include "hints.hpp"

namespace Rando {

inline constexpr const char* kBoughtPath = "sd:/BOTW Randomizer/bought hints.txt";
inline constexpr unsigned kMaxBought = 200;
inline constexpr unsigned kBoughtFileMax = 24 * 1024;

// Adds what `from` knows and `to` doesn't, with its price. Returns how many hints that were.
inline unsigned AddHints(HintBook& to, const HintBook& from, const Values& v) {
    unsigned added = 0;
    const auto add = [&](unsigned target, Hints::Kind k) { Hints::Buy(to, target, k, Hints::Price(v, target, k)); ++added; };
    for (unsigned t = 0; t < HintBook::kTargets; ++t) {
        if (HintBook::Has(from.region, t) && !HintBook::Has(to.region, t)) add(t, Hints::Kind::Region);
        if (HintBook::Has(from.exact, t) && !HintBook::Has(to.exact, t)) add(t, Hints::Kind::Exact);
    }
    for (unsigned r = 0; r < 32; ++r) if ((from.checked & ~to.checked) >> r & 1) add(Hints::kFirstRegion + r, Hints::Kind::Region);
    return added;
}

struct BoughtList {
    struct Entry { uint32_t id; HintBook hints; };         // of the book only what is known
    Entry items[kMaxBought];
    unsigned count = 0;

    const HintBook* Find(uint32_t id) const {
        for (unsigned i = 0; i < count; ++i) if (items[i].id == id && id) return &items[i].hints;
        return nullptr;
    }
    // Adds to what is there, and makes this run the last one. Full: the first makes room. False: nothing new.
    bool Add(uint32_t id, const HintBook& b) {
        if (!id) return false;
        Entry e{id, {}};
        unsigned at = 0;
        while (at < count && items[at].id != id) ++at;
        if (at < count) e = items[at];
        else if (count < kMaxBought) ++count;
        else at = 0;
        bool more = false;
        const auto join = [&](uint8_t& to, uint8_t from) { more |= (from & ~to) != 0; to = static_cast<uint8_t>(to | from); };
        for (unsigned i = 0; i < HintBook::kTargets / 8; ++i) { join(e.hints.region[i], b.region[i]); join(e.hints.exact[i], b.exact[i]); }
        more |= (b.checked & ~e.hints.checked) != 0;
        e.hints.checked |= b.checked;
        for (; at + 1 < count; ++at) items[at] = items[at + 1];
        items[count - 1] = e;
        return more;
    }
    void Parse(const char* text, unsigned size) {
        count = 0;
        for (unsigned i = 0; i < size && text[i];) {
            uint8_t b[kBytes] = {};
            unsigned digits = 0;
            for (; i < size && text[i] && text[i] != '\n'; ++i) {
                const char c = text[i];
                if (c == ' ' || c == '\r') continue;
                const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
                if (d < 0 || digits == 2 * kBytes) { digits = ~0u; break; }
                b[digits / 2] = static_cast<uint8_t>(b[digits / 2] << 4 | d);
                ++digits;
            }
            while (i < size && text[i] && text[i] != '\n') ++i;
            if (i < size && text[i] == '\n') ++i;
            if (digits != 2 * kBytes) continue;
            HintBook h{};
            for (unsigned k = 0; k < kSet; ++k) { h.region[k] = b[4 + k]; h.exact[k] = b[4 + kSet + k]; }
            h.checked = U32(b + 4 + 2 * kSet);
            Add(U32(b), h);
        }
    }
    unsigned Write(char* out, unsigned cap) const {
        unsigned n = 0;
        const auto ch = [&](char c) { if (n < cap) out[n++] = c; };
        const auto byte = [&](unsigned b) { ch("0123456789ABCDEF"[b >> 4 & 15]); ch("0123456789ABCDEF"[b & 15]); };
        const auto u32 = [&](uint32_t v) { for (int k = 24; k >= 0; k -= 8) byte(v >> k & 255); };
        for (const char* s = "# BOTW Randomizer: the hints bought in each run, so that loading an older save doesn't give back what they cost.\n"; *s; ++s) ch(*s);
        for (unsigned i = 0; i < count; ++i) {
            const HintBook& h = items[i].hints;
            u32(items[i].id); ch(' ');
            for (uint8_t b : h.region) byte(b);
            ch(' ');
            for (uint8_t b : h.exact) byte(b);
            ch(' ');
            u32(h.checked); ch('\n');
        }
        return n < cap ? n : 0;
    }

private:
    static constexpr unsigned kSet = HintBook::kTargets / 8, kBytes = 4 + 2 * kSet + 4;
    static uint32_t U32(const uint8_t* b) { return static_cast<uint32_t>(b[0]) << 24 | static_cast<uint32_t>(b[1]) << 16 | static_cast<uint32_t>(b[2]) << 8 | b[3]; }
};
static_assert(kBoughtFileMax > 200 + kMaxBought * (2 * (8 + HintBook::kTargets / 4) + 4));

// The list and its file. As long as the file can't be read it isn't written either: what is bought meanwhile is added to it once it can be.
// Disk: as for PresetFiles (presets.hpp).
template <typename Disk>
class BoughtFile {
public:
    Disk disk;

    // Null: none that this file knows of.
    const HintBook* Find(uint32_t id) { Update(); return m_List.Find(id); }
    // False: it isn't in the file yet. The next call of either tries again.
    bool Add(uint32_t id, const HintBook& b) {
        Update();
        m_Unsaved |= m_List.Add(id, b);
        Update();
        return !m_Unsaved;
    }

private:
    void Update() {
        if (!m_Known) Read();
        if (!m_Known || !m_Unsaved) return;
        const unsigned n = m_List.Write(m_Text, sizeof(m_Text));
        m_Unsaved = !n || !disk.Write(kBoughtPath, m_Text, n);
    }
    void Read() {
        size_t n = 0;
        if (disk.Read(kBoughtPath, m_Text, sizeof(m_Text) - 1, n)) {
            m_New = m_List;
            m_List.Parse(m_Text, static_cast<unsigned>(n));
            for (unsigned i = 0; i < m_New.count; ++i) m_List.Add(m_New.items[i].id, m_New.items[i].hints);
            m_Known = true;
        } else {
            m_Known = disk.Missing(kBoughtPath);
        }
    }

    BoughtList m_List{}, m_New{};
    char m_Text[kBoughtFileMax] = {};
    bool m_Known = false, m_Unsaved = false;
};

}  // namespace Rando
