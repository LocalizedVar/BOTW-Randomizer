#include "game_module.hpp"
#include "../game/versions.hpp"
#include "system.hpp"

namespace base {
namespace {

// Which version's `main` starts at this block of code, null: none we know.
const game::Version* VersionAt(uintptr_t start) {
    for (unsigned v = 0; v < game::kVersionCount; ++v) {
        const game::Version& version = game::kVersions[v];
        const uintptr_t at = start + version.buildIdAt;
        if (Readable(at, sizeof(version.buildId)) == sizeof(version.buildId) &&
            __builtin_memcmp(reinterpret_cast<const void*>(at), version.buildId, sizeof(version.buildId)) == 0) return &version;
    }
    return nullptr;
}

}  // namespace

bool FindGame() {
    // Every module starts with a block of code. The game's modules lie close
    // together with ours, but walking all of the memory is quick, too.
    uintptr_t at = 0;
    for (;;) {
        const MemoryBlock b = QueryMemory(at);
        if (!b.size) return false;
        if (b.access & kExecute) {
            if (const game::Version* version = VersionAt(b.start)) {
                g_Main = b.start;
                game::running = version;
                game::at = version->addresses;
                game::in = version->layout;
                return game::at && game::in;
            }
        }
        if (b.start + b.size <= at) return false;      // the end of the address space
        at = b.start + b.size;
    }
}

}  // namespace base
