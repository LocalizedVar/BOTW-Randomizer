#pragma once
// The versions of the game this build knows.
#include <cstdint>
#include "addresses.hpp"

namespace game {

// What is in the game's files, where that makes a difference to the randomizer.
enum class Content : uint8_t { k100, k160, k180 };

struct Version {
    const char* name;
    uint32_t buildIdAt;                        // where `main` has its build id, and what it is (tools/build_id.py)
    uint8_t buildId[16];
    const Addresses* addresses;                // null: known by name only, the mod does nothing there
    const Layout* layout;
    Content content;
};

extern const Version kVersions[];
extern const unsigned kVersionCount;

inline const Version* running = nullptr;       // set by base::FindGame()

}  // namespace game
