#pragma once
// The runs that ended in permadeath, kept as a text file on the SD card.
//
// It can't live in the save: the game writes a save's files only when it saves,
// and it doesn't save when Link dies. Every slot of a run carries the run's id
// (run_state.hpp), so one line here ends all of them.
//
//   # comment
//   0123ABCD ganon        the run's id, then its seed for people to read
//
// No game access here: challenges.hpp gives it the SD card.
#include <cstddef>
#include <cstdint>
#include "text_util.hpp"

namespace Rando {

inline constexpr const char* kFallenPath = "sd:/BOTW Randomizer/ended runs.txt";
inline constexpr unsigned kMaxFallen = 400;
inline constexpr unsigned kFallenFileMax = 16 * 1024;

struct FallenList {
    struct Entry { uint32_t id; char seed[20]; };
    Entry items[kMaxFallen];
    unsigned count = 0;

    bool Has(uint32_t id) const {
        for (unsigned i = 0; i < count; ++i) if (items[i].id == id) return id != 0;
        return false;
    }
    // Full: the oldest makes room.
    void Add(uint32_t id, const char* seed) {
        if (!id || Has(id)) return;
        if (count == kMaxFallen) { for (unsigned i = 1; i < count; ++i) items[i - 1] = items[i]; --count; }
        Entry& e = items[count];
        e.id = id;
        unsigned n = 0;
        for (; n < 19 && seed[n]; ++n) e.seed[n] = seed[n] >= 0x20 && seed[n] < 0x7f ? seed[n] : '?';
        e.seed[n] = '\0';
        ++count;
    }
    void Parse(const char* text, unsigned size) {
        count = 0;
        for (unsigned i = 0; i < size && text[i];) {
            uint32_t id = 0;
            unsigned digits = 0;
            for (; i < size && digits < 8; ++i, ++digits) {
                const char c = text[i];
                const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
                if (d < 0) break;
                id = id << 4 | static_cast<uint32_t>(d);
            }
            while (i < size && text[i] == ' ') ++i;
            char seed[20] = {};
            for (unsigned n = 0; i < size && text[i] && text[i] != '\n'; ++i) if (n < 19 && text[i] != '\r') seed[n++] = text[i];
            if (i < size && text[i] == '\n') ++i;
            if (digits == 8) Add(id, seed);
        }
    }
    unsigned Write(char* out, unsigned cap) const {
        unsigned n = 0;
        auto put = [&](const char* s) { while (*s && n < cap) out[n++] = *s++; };
        put("# BOTW Randomizer: runs that ended in permadeath. Their saves can't be played again.\n");
        for (unsigned i = 0; i < count; ++i) {
            char id[10];
            for (int k = 0; k < 8; ++k) id[k] = "0123456789ABCDEF"[items[i].id >> (28 - 4 * k) & 15];
            id[8] = ' '; id[9] = '\0';
            put(id); put(items[i].seed); put("\n");
        }
        return n < cap ? n : 0;
    }
};
static_assert(kFallenFileMax > 100 + kMaxFallen * 30);

// The list and its file. As long as the file can't be read it isn't written either: what ends meanwhile is added to it once it can be.
// Disk: as for PresetFiles (presets.hpp).
template <typename Disk>
class FallenFile {
public:
    Disk disk;

    bool Has(uint32_t id) { Update(); return m_List.Has(id); }
    // False: it isn't in the file yet. The next call of either tries again.
    bool Add(uint32_t id, const char* seed) {
        Update();
        if (!m_List.Has(id)) { m_List.Add(id, seed); m_Unsaved = true; }
        Update();
        return !m_Unsaved;
    }
    unsigned Count() const { return m_List.count; }

private:
    void Update() {
        if (!m_Known) Read();
        if (!m_Known || !m_Unsaved) return;
        const unsigned n = m_List.Write(m_Text, sizeof(m_Text));
        m_Unsaved = !n || !disk.Write(kFallenPath, m_Text, n);
    }
    void Read() {
        size_t n = 0;
        if (disk.Read(kFallenPath, m_Text, sizeof(m_Text) - 1, n)) {
            m_New = m_List;
            m_List.Parse(m_Text, static_cast<unsigned>(n));
            for (unsigned i = 0; i < m_New.count; ++i) m_List.Add(m_New.items[i].id, m_New.items[i].seed);
            m_Known = true;
        } else {
            m_Known = disk.Missing(kFallenPath);
        }
    }

    FallenList m_List{}, m_New{};
    char m_Text[kFallenFileMax] = {};
    bool m_Known = false, m_Unsaved = false;
};

}  // namespace Rando
