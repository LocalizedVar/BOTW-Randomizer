#include "game_module.hpp"
#include "system.hpp"

namespace base {
namespace {

// The build id note of `main` 1.9.0 and its place in the module.
constexpr uint32_t kBuildIdAt = 0x1b79320;
constexpr uint8_t kBuildId[16] = {0xCD, 0x57, 0xB2, 0x3F, 0xA4, 0xBB, 0xAD, 0x65, 0x80, 0x3D, 0x97, 0x88, 0xC0, 0x18, 0x21, 0xEE};

}  // namespace

bool FindGame() {
    // Every module starts with a block of code. The game's modules lie close
    // together with ours, but walking all of the memory is quick, too.
    uintptr_t at = 0;
    for (;;) {
        const MemoryBlock b = QueryMemory(at);
        if (!b.size) return false;
        if ((b.access & kExecute) && Readable(b.start + kBuildIdAt, sizeof(kBuildId)) == sizeof(kBuildId)) {
            bool same = true;
            for (unsigned i = 0; i < sizeof(kBuildId); ++i) same = same && reinterpret_cast<const uint8_t*>(b.start + kBuildIdAt)[i] == kBuildId[i];
            if (same) { g_Main = b.start; return true; }
        }
        if (b.start + b.size <= at) return false;      // the end of the address space
        at = b.start + b.size;
    }
}

}  // namespace base
