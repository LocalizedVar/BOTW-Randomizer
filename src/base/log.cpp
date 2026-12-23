// Knows %s %c %d %i %u %x %X %p %f and %%, widths, leading zeros, precision, and l, ll, z.
#include "log.hpp"
#include <cstdint>
#include "system.hpp"

namespace base {
namespace {

struct Out {
    char* p; unsigned size, n = 0;
    void Put(char c) { if (n + 1 < size) p[n++] = c; }
};

void Pad(Out& o, char c, int n) { while (n-- > 0) o.Put(c); }

void Number(Out& o, uint64_t v, unsigned radix, bool minus, int width, bool zeros, bool left, bool upper) {
    char d[24]; int n = 0;
    do { d[n++] = (upper ? "0123456789ABCDEF" : "0123456789abcdef")[v % radix]; v /= radix; } while (v);
    const int pad = width - n - (minus ? 1 : 0);
    if (!zeros && !left) Pad(o, ' ', pad);
    if (minus) o.Put('-');
    if (zeros && !left) Pad(o, '0', pad);
    while (n) o.Put(d[--n]);
    if (left) Pad(o, ' ', pad);
}

}  // namespace

unsigned Format(char* out, unsigned size, const char* f, va_list args) {
    Out o{out, size};
    for (; *f; ++f) {
        if (*f != '%') { o.Put(*f); continue; }
        ++f;
        bool left = false, zeros = false;
        for (;; ++f) { if (*f == '-') left = true; else if (*f == '0') zeros = true; else break; }
        int width = 0, precision = -1, longs = 0;
        if (*f == '*') { width = va_arg(args, int); ++f; } else while (*f >= '0' && *f <= '9') width = width * 10 + (*f++ - '0');
        if (*f == '.') {
            precision = 0; ++f;
            if (*f == '*') { precision = va_arg(args, int); ++f; } else while (*f >= '0' && *f <= '9') precision = precision * 10 + (*f++ - '0');
        }
        while (*f == 'l' || *f == 'z') { ++longs; ++f; }
        switch (*f) {
            case 's': {
                const char* s = va_arg(args, const char*);
                if (!s) s = "(null)";
                int n = 0;
                while ((precision < 0 || n < precision) && s[n]) ++n;
                if (!left) Pad(o, ' ', width - n);
                for (int i = 0; i < n; ++i) o.Put(s[i]);
                if (left) Pad(o, ' ', width - n);
                break;
            }
            case 'c': o.Put(static_cast<char>(va_arg(args, int))); break;
            case 'd': case 'i': {
                const int64_t v = longs ? va_arg(args, long) : va_arg(args, int);
                Number(o, v < 0 ? 0 - static_cast<uint64_t>(v) : static_cast<uint64_t>(v), 10, v < 0, width, zeros, left, false);
                break;
            }
            case 'u': case 'x': case 'X': {
                const uint64_t v = longs ? va_arg(args, unsigned long) : va_arg(args, unsigned);
                Number(o, v, *f == 'u' ? 10 : 16, false, width, zeros, left, *f == 'X');
                break;
            }
            case 'p':
                o.Put('0'); o.Put('x');
                Number(o, reinterpret_cast<uint64_t>(va_arg(args, void*)), 16, false, 0, false, false, false);
                break;
            case 'f': {
                double v = va_arg(args, double);
                const bool minus = v < 0;
                if (minus) v = -v;
                if (precision < 0) precision = 3;
                if (precision > 9) precision = 9;
                if (!(v < 1e18)) { o.Put('?'); break; }       // too big, or no number at all
                uint64_t scale = 1;
                for (int i = 0; i < precision; ++i) scale *= 10;
                uint64_t whole = static_cast<uint64_t>(v);
                uint64_t part = static_cast<uint64_t>((v - static_cast<double>(whole)) * static_cast<double>(scale) + 0.5);
                if (part >= scale) { part -= scale; ++whole; }
                Number(o, whole, 10, minus, precision ? width - precision - 1 : width, zeros, left, false);
                if (precision) { o.Put('.'); Number(o, part, 10, false, precision, true, false, false); }
                break;
            }
            case '%': o.Put('%'); break;
            case 0: --f; break;
            default: o.Put('%'); o.Put(*f); break;
        }
    }
    if (size) out[o.n] = '\0';
    return o.n;
}

void Log(const char* format, ...) {
    char line[512] = "[Randomizer] ";
    constexpr unsigned kHead = 13;
    va_list args;
    va_start(args, format);
    unsigned n = kHead + Format(line + kHead, sizeof(line) - kHead - 1, format, args);
    va_end(args);
    line[n++] = '\n';
    DebugText(line, n);
}

}  // namespace base
