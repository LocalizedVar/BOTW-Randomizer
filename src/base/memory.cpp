// The four functions the compiler calls on its own. Written here so that no C library is linked.
#include <cstddef>
#include <cstdint>

extern "C" {

void* memcpy(void* __restrict to, const void* __restrict from, size_t n) {
    auto* d = static_cast<uint8_t*>(to);
    auto* s = static_cast<const uint8_t*>(from);
    for (; n >= 16; n -= 16, d += 16, s += 16) {
        uint64_t a, b;
        asm("ldp %0, %1, [%2]" : "=&r"(a), "=r"(b) : "r"(s) : "memory");
        asm volatile("stp %0, %1, [%2]" : : "r"(a), "r"(b), "r"(d) : "memory");
    }
    for (; n; --n) { *d++ = *s++; asm volatile("" : : : "memory"); }
    return to;
}

void* memset(void* to, int value, size_t n) {
    auto* d = static_cast<uint8_t*>(to);
    const uint64_t v = static_cast<uint8_t>(value) * 0x0101010101010101ull;
    for (; n >= 16; n -= 16, d += 16) asm volatile("stp %0, %0, [%1]" : : "r"(v), "r"(d) : "memory");
    for (; n; --n) { *d++ = static_cast<uint8_t>(value); asm volatile("" : : : "memory"); }
    return to;
}

void* memmove(void* to, const void* from, size_t n) {
    auto* d = static_cast<uint8_t*>(to);
    auto* s = static_cast<const uint8_t*>(from);
    if (d <= s || d >= s + n) {
        for (; n; --n) { *d++ = *s++; asm volatile("" : : : "memory"); }
    } else {
        while (n--) { d[n] = s[n]; asm volatile("" : : : "memory"); }
    }
    return to;
}

int memcmp(const void* a, const void* b, size_t n) {
    auto* x = static_cast<const uint8_t*>(a);
    auto* y = static_cast<const uint8_t*>(b);
    for (; n; --n, ++x, ++y) { if (*x != *y) return *x - *y; asm volatile("" : : : "memory"); }
    return 0;
}

size_t strlen(const char* s) {
    size_t n = 0;
    while (s[n]) { ++n; asm volatile("" : : : "memory"); }
    return n;
}

int strcmp(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; asm volatile("" : : : "memory"); }
    return static_cast<uint8_t>(*a) - static_cast<uint8_t>(*b);
}

}  // extern "C"
