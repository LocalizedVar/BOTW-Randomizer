#pragma once
// Small string and hash helpers shared by the settings, presets, save and menu
// code. No libc formatting: everything here also runs inside the game module.
#include <cstdint>

namespace WiiXLaunch::BotW::Rando {

inline unsigned Len(const char* s) { unsigned n = 0; while (s && s[n]) ++n; return n; }

inline bool Eq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
inline bool StartsWith(const char* s, const char* pre) {
    while (*pre) if (*s++ != *pre++) return false;
    return true;
}

// Bounded string builder; always terminated.
template <unsigned N>
struct Str {
    char s[N] = {};
    unsigned n = 0;
    Str& Clear() { n = 0; s[0] = '\0'; return *this; }
    Str& Ch(char c) { if (n + 1 < N) { s[n++] = c; s[n] = '\0'; } return *this; }
    Str& Add(const char* t) { while (t && *t) Ch(*t++); return *this; }
    Str& Num(int64_t v) {
        char d[24]; int k = 0;
        uint64_t u = v < 0 ? 0 - static_cast<uint64_t>(v) : static_cast<uint64_t>(v);
        do { d[k++] = static_cast<char>('0' + u % 10); u /= 10; } while (u);
        if (v < 0) Ch('-');
        while (k) Ch(d[--k]);
        return *this;
    }
};

inline constexpr uint32_t Fnv32(const char* s, uint32_t h = 2166136261u) {
    while (*s) { h ^= static_cast<uint8_t>(*s++); h *= 16777619u; }
    return h;
}
inline constexpr uint64_t kFnv64Init = 14695981039346656037ull;
inline constexpr uint64_t Fnv64Byte(uint64_t h, uint8_t b) { return (h ^ b) * 1099511628211ull; }
inline constexpr uint64_t Fnv64(const char* s, uint64_t h = kFnv64Init) {
    while (*s) h = Fnv64Byte(h, static_cast<uint8_t>(*s++));
    return h;
}
inline constexpr uint64_t Fnv64U32(uint64_t h, uint32_t v) {
    for (int i = 0; i < 4; ++i) h = Fnv64Byte(h, static_cast<uint8_t>(v >> (8 * i)));
    return h;
}
inline constexpr uint64_t Mix64(uint64_t z) {
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

inline uint32_t Crc32(const uint8_t* p, uint32_t n, uint32_t crc = 0) {
    crc = ~crc;
    for (uint32_t i = 0; i < n; ++i) {
        crc ^= p[i];
        for (int k = 0; k < 8; ++k) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return ~crc;
}

struct SplitMix64 {
    uint64_t s;
    uint64_t Next() { return Mix64(s += 0x9E3779B97F4A7C15ull); }
    uint32_t Below(uint32_t n) { return static_cast<uint32_t>(Next() % n); }
};

}  // namespace WiiXLaunch::BotW::Rando
