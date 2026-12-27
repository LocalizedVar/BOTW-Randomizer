#pragma once
// What several parts need when they read the game's memory or meet on different threads.
#include <atomic>
#include <cstdint>
#if SWITCH_BUILD
#include "base/log.hpp"
#include "base/thread.hpp"
#else
#include <thread>
#endif

namespace Rando {

// Could p lead to something of the game? Texts and files can begin anywhere, objects only at every eighth byte.
inline bool InMemory(uintptr_t p) { return p >= 0x1000000 && p < 0x8000000000ull; }
inline bool Plausible(uintptr_t p) { return InMemory(p) && p % 8 == 0; }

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
#if SWITCH_BUILD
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
#if SWITCH_BUILD
    static void Full() { base::Log("Callbacks: no room, a part of the randomizer will do nothing"); }
#else
    static void Full() {}
#endif
    Function m_List[kMost] = {};
    unsigned m_Count = 0;
};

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
