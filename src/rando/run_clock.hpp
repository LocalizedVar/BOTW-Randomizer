#pragma once
// How long the run being played has taken, in real time: from the start of the game on, menus
// and loading screens included, the title screen not, until Ganon is defeated.
//
// The time is in the save (run_state.hpp). Loading an older save of the same run doesn't turn
// it back as long as the game isn't closed: what was played since then was played.
#include <cstdint>
#include "text_util.hpp"

namespace Rando {

class RunClock {
public:
    static constexpr uint64_t kPerSecond = 19200000, kPerMs = kPerSecond / 1000;
    // Longer without a picture isn't loading: the console was asleep.
    static constexpr uint64_t kLongest = 10 * kPerSecond;

    // A run was started, or loaded from a save.
    void Begin(uint32_t id, uint64_t seed, uint32_t ms, bool done) {
        const uint64_t t = ms * kPerMs;
        const bool same = m_Any && id && id == m_Id && seed == m_Seed;
        m_Time = same && m_Time > t ? m_Time : t;
        m_Done = done || (same && m_Done);
        if (done) m_Time = t;
        m_Id = id; m_Seed = seed; m_Any = true; m_Open = false;
    }
    void Add(uint64_t ticks) { if (!m_Done) m_Time += ticks < kLongest ? ticks : kLongest; }
    // The game's word on whether Ganon is defeated. Only a change counts: a new game may still
    // have the last one's flags for a moment.
    bool Ended(bool flag) {
        if (!flag) { m_Open = true; return false; }
        if (!m_Open || m_Done) return false;
        return m_Done = true;
    }
    uint32_t Ms() const { return static_cast<uint32_t>(m_Time / kPerMs); }
    bool Done() const { return m_Done; }

private:
    uint64_t m_Time = 0, m_Seed = 0;
    uint32_t m_Id = 0;
    bool m_Done = false, m_Any = false, m_Open = false;
};

// "4:19:08.73"
inline Str<16> ClockText(uint32_t ms) {
    Str<16> s;
    auto two = [&](uint32_t v) { s.Ch(static_cast<char>('0' + v / 10 % 10)).Ch(static_cast<char>('0' + v % 10)); };
    s.Num(ms / 3600000).Ch(':'); two(ms / 60000 % 60); s.Ch(':'); two(ms / 1000 % 60); s.Ch('.'); two(ms / 10 % 100);
    return s;
}

}  // namespace Rando
