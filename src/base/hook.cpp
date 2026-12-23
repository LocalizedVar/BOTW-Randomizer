#include "hook.hpp"
#include "arm64.hpp"
#include "game_module.hpp"
#include "log.hpp"
#include "system.hpp"

namespace base {
namespace {

constexpr unsigned kStubs = 128;               // one page: 32 bytes each
unsigned g_Used = 0, g_Failed = 0;

}  // namespace

// Room for the stubs among our own code. Written the same way as the game's code.
asm(".pushsection .text.stubs, \"ax\", %progbits\n"
    ".balign 4096\n"
    ".hidden g_Stubs\n .global g_Stubs\n g_Stubs:\n"
    ".fill 1024, 4, 0xD4200000\n"
    ".popsection");
extern "C" __attribute__((visibility("hidden"))) const uint32_t g_Stubs[kStubs][arm64::kStubWords];

namespace detail {

bool Redirect(uint32_t offset, void* to, void*& original) {
    const uintptr_t at = At(offset);
    const char* why = nullptr;
    if (g_Used >= kStubs) why = "no stub left";
    else {
        const uintptr_t stub = reinterpret_cast<uintptr_t>(g_Stubs[g_Used]);
        uint32_t words[arm64::kStubWords], jump = 0;
        const uint32_t first = *reinterpret_cast<const uint32_t*>(at);
        if (!arm64::MoveInstruction(words, first, at, stub) || !arm64::Branch(jump, at, reinterpret_cast<uintptr_t>(to))) why = "its first instruction can't be moved";
        else if (!WriteProtected(stub, words, sizeof(words))) why = "our code can't be written";
        else {
            ++g_Used;
            original = reinterpret_cast<void*>(stub);
            if (!WriteProtected(at, &jump, sizeof(jump))) why = "the game's code can't be written";
        }
    }
    if (!why) return true;
    ++g_Failed;
    Log("hook at %x not set: %s", offset, why);
    return false;
}

bool ReplaceSlot(uint32_t offset, void* to) {
    if (WriteProtected(At(offset), &to, sizeof(to))) return true;
    ++g_Failed;
    Log("import at %x not replaced", offset);
    return false;
}

}  // namespace detail

unsigned HookCount() { return g_Used; }
unsigned HooksFailed() { return g_Failed; }

}  // namespace base
