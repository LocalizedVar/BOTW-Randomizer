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
// No game access here: challenges.hpp does the reading and writing.
#include <cstdint>
#include "text_util.hpp"

namespace WiiXLaunch::BotW::Rando {

inline constexpr const char* kFallenPath = "sd:/BOTW Randomizer/ended runs.txt";
inline constexpr const char* kOldFallenPath = "sd:/WiiXLaunch/BotwRandomizer/ended runs.txt";     // up to 0.18.0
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

}  // namespace WiiXLaunch::BotW::Rando
