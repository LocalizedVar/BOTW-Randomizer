#include "hook.hpp"
#include "arm64.hpp"
#include "game_module.hpp"
#include "log.hpp"
#include "system.hpp"

namespace base {
namespace {

constexpr unsigned kStubs = 128;               // one page: 32 bytes each
unsigned g_Used = 0, g_Failed = 0, g_Watched = 0;

}  // namespace

// Room for the stubs among our own code. Written the same way as the game's code.
asm(".pushsection .text.stubs, \"ax\", %progbits\n"
    ".balign 4096\n"
    ".hidden g_Stubs\n .global g_Stubs\n g_Stubs:\n"
    ".fill 1024, 4, 0xD4200000\n"
    ".popsection");
extern "C" __attribute__((visibility("hidden"))) const uint32_t g_Stubs[kStubs][arm64::kStubWords];

// The same for places inside functions. A stub: puts four registers on the stack, calls
// SaveAndCall with the handler in x16 and the place's number in x17, takes them back and does the moved instruction.
constexpr unsigned kPlaces = 160, kPlaceWords = 24;
asm(".pushsection .text.places, \"ax\", %progbits\n"
    ".balign 4096\n"
    ".hidden g_Places\n .global g_Places\n g_Places:\n"
    ".fill 3840, 4, 0xD4200000\n"
    ".hidden g_SaveAndCall\n .global g_SaveAndCall\n .type g_SaveAndCall, %function\n g_SaveAndCall:\n"
    "sub sp, sp, #752\n"
    "str x17, [sp, #744]\n"
    "stp q0, q1, [sp]\n stp q2, q3, [sp, #32]\n stp q4, q5, [sp, #64]\n stp q6, q7, [sp, #96]\n"
    "stp q8, q9, [sp, #128]\n stp q10, q11, [sp, #160]\n stp q12, q13, [sp, #192]\n stp q14, q15, [sp, #224]\n"
    "stp q16, q17, [sp, #256]\n stp q18, q19, [sp, #288]\n stp q20, q21, [sp, #320]\n stp q22, q23, [sp, #352]\n"
    "stp q24, q25, [sp, #384]\n stp q26, q27, [sp, #416]\n stp q28, q29, [sp, #448]\n stp q30, q31, [sp, #480]\n"
    "add x17, sp, #512\n"
    "stp x0, x1, [x17]\n stp x2, x3, [x17, #16]\n stp x4, x5, [x17, #32]\n stp x6, x7, [x17, #48]\n"
    "stp x8, x9, [x17, #64]\n stp x10, x11, [x17, #80]\n stp x12, x13, [x17, #96]\n stp x14, x15, [x17, #112]\n"
    "stp x18, x19, [x17, #128]\n stp x20, x21, [x17, #144]\n stp x22, x23, [x17, #160]\n stp x24, x25, [x17, #176]\n"
    "stp x26, x27, [x17, #192]\n mrs x0, nzcv\n stp x28, x0, [x17, #208]\n str x30, [x17, #224]\n"
    "mov x0, sp\n"
    "blr x16\n"
    "add x17, sp, #512\n"
    "ldp x28, x0, [x17, #208]\n msr nzcv, x0\n ldr x30, [x17, #224]\n"
    "ldp x0, x1, [x17]\n ldp x2, x3, [x17, #16]\n ldp x4, x5, [x17, #32]\n ldp x6, x7, [x17, #48]\n"
    "ldp x8, x9, [x17, #64]\n ldp x10, x11, [x17, #80]\n ldp x12, x13, [x17, #96]\n ldp x14, x15, [x17, #112]\n"
    "ldp x18, x19, [x17, #128]\n ldp x20, x21, [x17, #144]\n ldp x22, x23, [x17, #160]\n ldp x24, x25, [x17, #176]\n"
    "ldp x26, x27, [x17, #192]\n"
    "ldp q0, q1, [sp]\n ldp q2, q3, [sp, #32]\n ldp q4, q5, [sp, #64]\n ldp q6, q7, [sp, #96]\n"
    "ldp q8, q9, [sp, #128]\n ldp q10, q11, [sp, #160]\n ldp q12, q13, [sp, #192]\n ldp q14, q15, [sp, #224]\n"
    "ldp q16, q17, [sp, #256]\n ldp q18, q19, [sp, #288]\n ldp q20, q21, [sp, #320]\n ldp q22, q23, [sp, #352]\n"
    "ldp q24, q25, [sp, #384]\n ldp q26, q27, [sp, #416]\n ldp q28, q29, [sp, #448]\n ldp q30, q31, [sp, #480]\n"
    "add sp, sp, #752\n"
    "ret\n"
    ".popsection");
extern "C" __attribute__((visibility("hidden"))) const uint32_t g_Places[kPlaces][kPlaceWords];
extern "C" __attribute__((visibility("hidden"))) const uint32_t g_SaveAndCall[];
static_assert(kPlaces * kPlaceWords == 3840);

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

bool WatchPlace(uint32_t offset, void (*ours)(Registers&), uint16_t which) {
    static unsigned s_Used = 0;
    const uintptr_t at = At(offset);
    const char* why = nullptr;
    if (s_Used >= kPlaces) why = "no stub left";
    else {
        const uintptr_t stub = reinterpret_cast<uintptr_t>(g_Places[s_Used]);
        // 0 stp x29, x30, [sp, #-16]!   1 stp x16, x17, [sp, #-16]!   2 ldr x16, word 8   3 mov w17, which
        // 4 bl g_SaveAndCall            5 ldp x16, x17, [sp], #16     6 b word 10         8, 9 the handler
        // 10 ldp x29, x30, [sp], #16    11 b word 16                  16 the moved instruction
        uint32_t words[kPlaceWords], moved[arm64::kStubWords], jump = 0, call = 0;
        for (uint32_t& w : words) w = 0xD503201F;                      // nop
        const uint64_t to = reinterpret_cast<uint64_t>(ours);
        const uint32_t first = *reinterpret_cast<const uint32_t*>(at);
        words[0] = 0xA9BF7BFD; words[1] = 0xA9BF47F0; words[2] = 0x580000D0;
        words[3] = 0x52800011u | static_cast<uint32_t>(which) << 5;
        words[5] = 0xA8C147F0; words[6] = 0x14000004;
        words[8] = static_cast<uint32_t>(to); words[9] = static_cast<uint32_t>(to >> 32);
        words[10] = 0xA8C17BFD; words[11] = 0x14000005;
        const bool near = arm64::Branch(call, stub + 16, reinterpret_cast<uintptr_t>(g_SaveAndCall));
        words[4] = call | 0x80000000u;                                 // b -> bl
        if (!near || !arm64::MoveInstruction(moved, first, at, stub + 64) || !arm64::Branch(jump, at, stub)) why = "its instruction can't be moved";
        else {
            for (unsigned i = 0; i < arm64::kStubWords; ++i) words[16 + i] = moved[i];
            if (!WriteProtected(stub, words, sizeof(words))) why = "our code can't be written";
            else {
                ++s_Used;
                if (!WriteProtected(at, &jump, sizeof(jump))) why = "the game's code can't be written";
            }
        }
    }
    if (!why) { ++g_Watched; return true; }
    ++g_Failed;
    Log("place at %x not watched: %s", offset, why);
    return false;
}

unsigned HookCount() { return g_Used + g_Watched; }
unsigned HooksFailed() { return g_Failed; }

}  // namespace base
