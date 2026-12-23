// The one piece of the hooks that can go wrong quietly: moving an instruction.
// Every stub is run by a small interpreter; it must end where the original
// instruction would have led, with the same registers.
#include <cstdio>
#include <cstring>
#include <utility>
#include "base/arm64.hpp"

using namespace base::arm64;

static int g_Fails = 0;
static constexpr uint64_t kAt = 0x80006000ABCull & ~3ull, kStub = 0x80006000ABCull + 0x3000000 & ~7ull;

struct Cpu {
    uint64_t x[32] = {}, pc = 0;
    uint64_t loadedFrom = 0; uint32_t loadKind = 0;            // the last load that wasn't from the stub
    bool n = false, z = false, c = false, v = false;
};

static bool Condition(const Cpu& k, unsigned cond) {
    bool r = false;
    switch (cond >> 1) { case 0: r = k.z; break; case 1: r = k.c; break; case 2: r = k.n; break; case 3: r = k.v; break;
        case 4: r = k.c && !k.z; break; case 5: r = k.n == k.v; break; case 6: r = k.n == k.v && !k.z; break; default: return true; }
    return cond & 1 ? !r : r;
}

// One instruction. False: not known here (then it is one that doesn't care where it is).
static bool Step(Cpu& k, uint32_t i, const uint32_t* stub, uint32_t* plain) {
    const uint64_t pc = k.pc;
    k.pc += 4;
    if ((i & 0x7C000000) == 0x14000000) { if (i >> 31) k.x[30] = pc + 4; k.pc = pc + Signed(i & 0x3FFFFFF, 26) * 4; return true; }
    if ((i & 0xFF000010) == 0x54000000) { if (Condition(k, i & 15)) k.pc = pc + Signed(i >> 5 & 0x7FFFF, 19) * 4; return true; }
    if ((i & 0x7E000000) == 0x34000000) {
        const uint64_t v = i >> 31 ? k.x[i & 31] : static_cast<uint32_t>(k.x[i & 31]);
        if ((v != 0) == (i >> 24 & 1)) k.pc = pc + Signed(i >> 5 & 0x7FFFF, 19) * 4;
        return true;
    }
    if ((i & 0x7E000000) == 0x36000000) {
        const unsigned bit = (i >> 31) << 5 | (i >> 19 & 31);
        if ((k.x[i & 31] >> bit & 1) == (i >> 24 & 1)) k.pc = pc + Signed(i >> 5 & 0x3FFF, 14) * 4;
        return true;
    }
    if ((i & 0x1F000000) == 0x10000000) {
        const int64_t v = Signed((i >> 5 & 0x7FFFF) << 2 | (i >> 29 & 3), 21);
        k.x[i & 31] = i >> 31 ? (pc & ~0xFFFull) + v * 4096 : pc + v;
        return true;
    }
    if ((i & 0x3B000000) == 0x18000000) {
        const uint64_t from = pc + Signed(i >> 5 & 0x7FFFF, 19) * 4;
        const uint32_t kind = (i >> 30) | (i >> 26 & 1) << 2;
        if (stub && kind == 1 && from == kStub + 24) { memcpy(&k.x[i & 31], stub + 6, 8); return true; }
        if (kind != 3) { k.loadedFrom = from; k.loadKind = kind << 8 | (i & 31); }
        return true;
    }
    for (const auto& [op, kind] : {std::pair{0xB9400000u, 0u}, {0xF9400000u, 1u}, {0xB9800000u, 2u}, {0xBD400000u, 4u}, {0xFD400000u, 5u}, {0x3DC00000u, 6u}})
        if ((i & 0xFFFFFC00) == op) { k.loadedFrom = k.x[i >> 5 & 31]; k.loadKind = kind << 8 | (i & 31); return true; }
    if (i == 0xD503201F) return true;
    if (plain) *plain = i;
    return true;
}

static void Check(const char* name, uint32_t i, const Cpu& start) {
    uint32_t stub[kStubWords];
    if (!MoveInstruction(stub, i, kAt, kStub)) { printf("FAIL %s %08x: refused\n", name, i); ++g_Fails; return; }
    Cpu a = start, b = start;
    uint32_t plainA = 0, plainB = 0;
    a.pc = kAt; b.pc = kStub;
    Step(a, i, nullptr, &plainA);
    int steps = 0;
    while (b.pc >= kStub && b.pc < kStub + 24 && ++steps < 10) Step(b, stub[(b.pc - kStub) / 4], stub, &plainB);
    b.x[17] = a.x[17];                                         // free to use
    if (a.pc != b.pc || memcmp(a.x, b.x, sizeof(a.x)) || a.loadedFrom != b.loadedFrom || a.loadKind != b.loadKind || plainA != plainB) {
        printf("FAIL %s %08x: ends at %llx, not %llx\n", name, i, static_cast<unsigned long long>(b.pc), static_cast<unsigned long long>(a.pc));
        ++g_Fails;
    }
}

int main() {
    unsigned n = 0;
    uint32_t r = 12345;
    auto next = [&] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r; };
    for (int round = 0; round < 20000; ++round) {
        Cpu k;
        for (auto& x : k.x) x = next() % 4 ? static_cast<uint64_t>(next()) << 32 | next() : 0;
        k.n = next() & 1; k.z = next() & 1; k.c = next() & 1; k.v = next() & 1;
        const uint32_t v = next(), reg = next() % 17;          // x17 is never the target of the first instruction
        Check("b", 0x14000000 | (Signed(v & 0xFFFFFF, 24) & 0x3FFFFFF), k);
        Check("bl", 0x94000000 | (Signed(v & 0xFFFFFF, 24) & 0x3FFFFFF), k);
        Check("b.cond", 0x54000000 | (v & 0x7FFFF) << 5 | next() % 16, k);
        Check("cbz", 0x34000000 | (next() & 0x81000000) | (v & 0x7FFFF) << 5 | reg, k);
        Check("tbz", 0x36000000 | (next() & 0x81000000) | (v & 0xFFFFF) << 5 >> 1 << 1 | reg, k);
        Check("adr", 0x10000000 | (next() & 0xE0000000) | (v & 0x7FFFF) << 5 | reg, k);
        for (uint32_t kind : {0x18000000u, 0x58000000u, 0x98000000u, 0xD8000000u, 0x1C000000u, 0x5C000000u, 0x9C000000u})
            Check("ldr", kind | (v & 0x7FFFF) << 5 | reg, k);
        n += 13;
    }
    for (uint32_t i : {0xD10103FFu, 0xA9BE7BFDu, 0xF9400008u, 0x39484808u, 0xD503201Fu, 0xD65F03C0u}) { Check("plain", i, Cpu{}); ++n; }
    uint32_t out;
    if (Branch(out, 0, 1ull << 27) || !Branch(out, 0, (1ull << 27) - 4) || Branch(out, 1ull << 28, 0) || !Branch(out, 1ull << 27, 0)) { printf("FAIL range\n"); ++g_Fails; }
    printf("arm64_test: %s (%d failed, %u instructions moved)\n", g_Fails ? "FAILED" : "ok", g_Fails, n);
    return g_Fails != 0;
}
