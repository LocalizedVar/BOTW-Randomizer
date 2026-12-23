#include "system.hpp"

namespace base {
namespace {

using Handle = uint32_t;

uint32_t GetInfo(uint64_t& out, uint32_t what, Handle handle, uint64_t sub) {
    register uint64_t x0 asm("x0");
    register uint64_t x1 asm("x1") = what;
    register uint64_t x2 asm("x2") = handle;
    register uint64_t x3 asm("x3") = sub;
    asm volatile("svc 0x29" : "=r"(x0), "+r"(x1), "+r"(x2), "+r"(x3) : : "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11",
                 "x12", "x13", "x14", "x15", "x16", "x17", "cc", "memory");
    out = x1;
    return static_cast<uint32_t>(x0);
}

// 0x74 maps a piece of a process's memory a second time, readable and writable; 0x75 undoes it.
template <unsigned kNumber>
uint32_t ProcessMemory(uintptr_t to, Handle process, uintptr_t from, size_t size) {
    register uint64_t x0 asm("x0") = to;
    register uint64_t x1 asm("x1") = process;
    register uint64_t x2 asm("x2") = from;
    register uint64_t x3 asm("x3") = size;
    asm volatile("svc %4" : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3) : "i"(kNumber) : "x4", "x5", "x6", "x7", "x8", "x9",
                 "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17", "cc", "memory");
    return static_cast<uint32_t>(x0);
}

constexpr Handle kThisProcess = 0xFFFF8001;    // a stand-in; the mapping calls want a real handle
constexpr size_t kPage = 0x1000;

// Atmosphere's kernel and the emulators hand out a real handle of the calling
// process as information type 65001.
Handle OwnProcess() {
    static Handle s_Handle = 0;
    if (!s_Handle) {
        uint64_t v = 0;
        if (GetInfo(v, 65001, 0, 0) == 0) s_Handle = static_cast<Handle>(v);
    }
    return s_Handle;
}

struct Range { uint64_t start, size; };
Range InfoRange(uint32_t what) {
    Range r{};
    GetInfo(r.start, what, kThisProcess, 0);
    GetInfo(r.size, what + 1, kThisProcess, 0);
    return r;
}
bool Overlap(uintptr_t at, size_t size, const Range& r) { return at < r.start + r.size && r.start < at + size; }

// Free addresses for `size` bytes: inside the program's address space, but not
// where the heap (4, 5) or the alias region (2, 3) will grow.
uintptr_t FreeAddresses(size_t size) {
    const Range all = InfoRange(12), heap = InfoRange(4), alias = InfoRange(2);
    uintptr_t at = all.start;
    while (at < all.start + all.size) {
        const MemoryBlock b = QueryMemory(at);
        if (!b.size) break;
        const uintptr_t end = b.start + b.size;
        if (b.type == 0) {
            uintptr_t p = (at > b.start ? at : b.start) + 16 * kPage;      // a gap to the neighbour
            while (p + size + 16 * kPage <= end) {
                if (Overlap(p, size, heap)) p = heap.start + heap.size;
                else if (Overlap(p, size, alias)) p = alias.start + alias.size;
                else return p;
            }
        }
        if (end <= at) break;
        at = end;
    }
    return 0;
}

}  // namespace

MemoryBlock QueryMemory(uintptr_t at) {
    MemoryBlock b{};
    register uint64_t x0 asm("x0") = reinterpret_cast<uint64_t>(&b);
    register uint64_t x1 asm("x1") = 0;
    register uint64_t x2 asm("x2") = at;
    asm volatile("svc 0x6" : "+r"(x0), "+r"(x1), "+r"(x2) : : "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12",
                 "x13", "x14", "x15", "x16", "x17", "cc", "memory");
    if (static_cast<uint32_t>(x0)) b.size = 0;
    return b;
}

void DebugText(const char* text, size_t length) {
    register uint64_t x0 asm("x0") = reinterpret_cast<uint64_t>(text);
    register uint64_t x1 asm("x1") = length;
    asm volatile("svc 0x27" : "+r"(x0), "+r"(x1) : : "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12",
                 "x13", "x14", "x15", "x16", "x17", "cc", "memory");
}

uint64_t Ticks() {
    register uint64_t x0 asm("x0");
    asm volatile("svc 0x1e" : "=r"(x0) : : "x1", "x2", "x3", "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13",
                 "x14", "x15", "x16", "x17", "cc", "memory");
    return x0;
}

size_t Readable(uintptr_t at, size_t most) {
    size_t n = 0;
    while (n < most) {
        const MemoryBlock b = QueryMemory(at + n);
        if (!b.size || !(b.access & kRead)) break;
        n = b.start + b.size - at;
    }
    return n < most ? n : most;
}

bool WriteProtected(uintptr_t at, const void* from, size_t size) {
    const uintptr_t first = at & ~(kPage - 1);
    const size_t length = ((at + size + kPage - 1) & ~(kPage - 1)) - first;
    const Handle process = OwnProcess();
    if (!process) return false;
    static uintptr_t s_Window = 0;             // where the last one fitted
    static size_t s_WindowSize = 0;
    if (s_WindowSize < length) { s_Window = FreeAddresses(length); s_WindowSize = s_Window ? length : 0; }
    if (!s_Window) return false;
    if (ProcessMemory<0x74>(s_Window, process, first, length)) {
        s_Window = FreeAddresses(length);      // something else took the place
        s_WindowSize = s_Window ? length : 0;
        if (!s_Window || ProcessMemory<0x74>(s_Window, process, first, length)) return false;
    }
    const uintptr_t to = s_Window + (at - first);
    if (size % 4 == 0 && at % 4 == 0) {        // whole instructions, never half of one
        for (size_t i = 0; i < size / 4; ++i)
            __atomic_store_n(reinterpret_cast<uint32_t*>(to) + i, static_cast<const uint32_t*>(from)[i], __ATOMIC_RELAXED);
    } else {
        for (size_t i = 0; i < size; ++i) reinterpret_cast<volatile uint8_t*>(to)[i] = static_cast<const uint8_t*>(from)[i];
    }
    constexpr uintptr_t kLine = 16;            // no cache has shorter lines
    for (uintptr_t p = to & ~(kLine - 1); p < to + size; p += kLine) asm volatile("dc cvau, %0" : : "r"(p) : "memory");
    asm volatile("dsb ish" : : : "memory");
    for (uintptr_t p = at & ~(kLine - 1); p < at + size; p += kLine) asm volatile("ic ivau, %0" : : "r"(p) : "memory");
    asm volatile("dsb ish\n isb" : : : "memory");
    return ProcessMemory<0x75>(s_Window, process, first, length) == 0;
}

}  // namespace base
