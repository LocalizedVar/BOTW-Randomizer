#pragma once
// What several parts need when they read the game's memory or meet on different threads.
#include <atomic>
#include <cstdint>
#if CONSOLE_BUILD
#include "base/log.hpp"
#include "base/thread.hpp"
#else
#include <thread>
#endif

namespace Rando {

// Could p lead to something of the game? Texts and files can begin anywhere, objects only at every eighth byte, on the Wii U at every fourth.
#if WIIU_BUILD
inline bool InMemory(uintptr_t p) { return p >= 0x02000000 && p < 0x50000000; }
#else
inline bool InMemory(uintptr_t p) { return p >= 0x1000000 && p < 0x8000000000ull; }
#endif
inline bool Plausible(uintptr_t p) { return InMemory(p) && p % sizeof(void*) == 0; }

// Only one thread at a time gets past it, as long as it lives. For each thing to guard one of its own: using Lock = OneAtATime<struct Stock>;
template <class What> class OneAtATime {
public:
    OneAtATime() {
        for (unsigned tries = 1; s_Held.test_and_set(std::memory_order_acquire); ++tries) if (tries % 1000 == 0) Rest();
    }
    ~OneAtATime() { s_Held.clear(std::memory_order_release); }
    OneAtATime(const OneAtATime&) = delete;

private:
    // The one that holds it may be a thread that only runs while this one sleeps.
#if CONSOLE_BUILD
    static void Rest() { base::Sleep(1); }
#else
    static void Rest() { std::this_thread::yield(); }
#endif
    static inline std::atomic_flag s_Held;
};

// Functions that others want called. Added while the mod starts, on one thread.
template <class Function, unsigned kMost> class Callbacks {
public:
    void Add(Function f) {
        if (m_Count < kMost) m_List[m_Count++] = f;
        else Full();
    }
    const Function* begin() const { return m_List; }
    const Function* end() const { return m_List + m_Count; }

private:
#if CONSOLE_BUILD
    static void Full() { base::Log("Callbacks: no room, a part of the randomizer will do nothing"); }
#else
    static void Full() {}
#endif
    Function m_List[kMost] = {};
    unsigned m_Count = 0;
};

// Names in order, "Race" and "race" as the same one.
inline char Lower(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
inline int CompareNames(const char* a, const char* b) {
    while (*a && Lower(*a) == Lower(*b)) { ++a; ++b; }
    return static_cast<uint8_t>(Lower(*a)) - static_cast<uint8_t>(Lower(*b));
}

// The number in the name of a shrine's map: "Dungeon012" -> 12, anything else -> -1.
inline int ShrineNumber(const char* map) {
    constexpr const char* kBefore = "Dungeon";
    unsigned d = 0;
    int n = 0;
    for (; kBefore[d]; ++d) if (!map || map[d] != kBefore[d]) return -1;
    for (; map[d] >= '0' && map[d] <= '9' && d < 10; ++d) n = n * 10 + (map[d] - '0');
    return d == 10 && !map[d] ? n : -1;
}

// Where `hash` is in a table that is in the order of its hashes, -1: not there.
template <class Row> inline uint32_t HashOf(const Row& row) { return row.hash; }
inline uint32_t HashOf(uint32_t hash) { return hash; }        // a list of nothing but numbers
template <class Row> inline int FindHash(const Row* rows, unsigned count, uint32_t hash) {
    unsigned lo = 0, hi = count;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        if (HashOf(rows[mid]) < hash) lo = mid + 1; else hi = mid;
    }
    return lo < count && HashOf(rows[lo]) == hash ? static_cast<int>(lo) : -1;
}

}  // namespace Rando
