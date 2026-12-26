#pragma once
// What the tables of talk.hpp are made of. One table for each version of the game whose
// event flows differ: talk_table.hpp (1.8.1 to 1.9.0, and 1.6.0 but for one flow) and
// talk_table_100.hpp. talk.hpp picks the running game's.
#include <cstdint>

namespace Rando::TalkTable {

struct Entry { uint16_t index, event; };        // entry point, and the event it starts at
inline constexpr uint16_t kNone = 65535;
enum : uint8_t { kTalk, kRide };
struct Row { const char* flow; uint16_t victim, line, first, count, events, next; uint8_t lock; };
struct Table {
    const Row* rows; unsigned rowCount;
    const Entry* entries;
    const uint32_t* files; unsigned fileCount;
    const uint32_t* others; unsigned otherCount;
};

}  // namespace Rando::TalkTable
