#pragma once
// Moving one instruction away from the start of a function. No console code here:
// tests/arm64_test.cpp runs it on a PC. Encodings: Arm Architecture Reference
// Manual, C6 (base instructions) and C7 (vector loads).
#include <cstdint>

namespace base::arm64 {

constexpr int64_t Signed(uint64_t v, unsigned bits) {
    const uint64_t top = 1ull << (bits - 1);
    return static_cast<int64_t>(v ^ top) - static_cast<int64_t>(top);
}

// b <to>. False if it is more than 128 MB away.
constexpr bool Branch(uint32_t& out, uint64_t from, uint64_t to) {
    const int64_t d = static_cast<int64_t>(to - from);
    if ((d & 3) || d < -(1ll << 27) || d >= (1ll << 27)) return false;
    out = 0x14000000u | (static_cast<uint32_t>(d >> 2) & 0x03FFFFFFu);
    return true;
}

inline constexpr unsigned kStubWords = 8;

// Fills `out` (it will run at `stubAt`, which is a multiple of 8) with code that does
// what `instruction` did at `at` and goes on behind it. Words 6 and 7 can hold an
// address. False if this can't be done.
constexpr bool MoveInstruction(uint32_t (&out)[kStubWords], uint32_t instruction, uint64_t at, uint64_t stubAt) {
    constexpr uint32_t kNop = 0xD503201F, kTrap = 0xD4200000;
    const uint32_t i = instruction;
    for (uint32_t& w : out) w = kTrap;
    const auto constant = [&](uint64_t v) { out[6] = static_cast<uint32_t>(v); out[7] = static_cast<uint32_t>(v >> 32); };
    // ldr <x register>, [the constant], as word n
    const auto loadConstant = [&](unsigned n, uint32_t reg) { out[n] = 0x58000000u | ((6 - n) << 5) | reg; };
    const auto goOn = [&](unsigned n) { return Branch(out[n], stubAt + 4 * n, at + 4); };

    if ((i & 0x7C000000u) == 0x14000000u) {                     // b, bl
        const uint64_t to = at + static_cast<uint64_t>(Signed(i & 0x03FFFFFFu, 26) * 4);
        if (!(i >> 31)) return Branch(out[0], stubAt, to);
        constant(at + 4);                                       // bl returns behind the original
        loadConstant(0, 30);
        return Branch(out[1], stubAt + 4, to);
    }
    const bool conditional = (i & 0xFE000000u) == 0x54000000u;  // b.cond, bc.cond
    const bool compare = (i & 0x7E000000u) == 0x34000000u;      // cbz, cbnz
    const bool test = (i & 0x7E000000u) == 0x36000000u;         // tbz, tbnz
    if (conditional || compare || test) {
        const uint64_t to = at + static_cast<uint64_t>((test ? Signed(i >> 5 & 0x3FFF, 14) : Signed(i >> 5 & 0x7FFFF, 19)) * 4);
        const uint32_t field = test ? 0x3FFFu << 5 : 0x7FFFFu << 5;
        out[0] = (i & ~field) | (2u << 5);                      // the same test, to word 2
        return goOn(1) && Branch(out[2], stubAt + 8, to);
    }
    if ((i & 0x1F000000u) == 0x10000000u) {                     // adr, adrp
        const int64_t v = Signed((i >> 5 & 0x7FFFF) << 2 | (i >> 29 & 3), 21);
        constant(i >> 31 ? (at & ~0xFFFull) + static_cast<uint64_t>(v * 4096) : at + static_cast<uint64_t>(v));
        loadConstant(0, i & 31);
        return goOn(1);
    }
    if ((i & 0x3B000000u) == 0x18000000u) {                     // ldr from an address next to the code
        const uint32_t size = i >> 30, reg = i & 31;
        const bool vector = i >> 26 & 1;
        if (vector && size == 3) return false;
        constant(at + static_cast<uint64_t>(Signed(i >> 5 & 0x7FFFF, 19) * 4));
        if (!vector && size == 3) { out[0] = kNop; return goOn(1); }              // prfm: only a hint
        loadConstant(0, 17);                                    // x17 is free between functions
        if (vector) out[1] = (size == 0 ? 0xBD400000u : size == 1 ? 0xFD400000u : 0x3DC00000u) | 17u << 5 | reg;
        else out[1] = (size == 0 ? 0xB9400000u : size == 1 ? 0xF9400000u : 0xB9800000u) | 17u << 5 | reg;
        return goOn(2);
    }
    out[0] = i;                                                 // doesn't care where it is
    return goOn(1);
}

}  // namespace base::arm64
