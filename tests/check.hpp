#pragma once
// What every test needs.
#pragma warning(disable : 4996)                            // fopen is fine here
#include <cstdint>
#include <cstdio>
#include <vector>

static int g_Fails = 0;
#define CHECK(c)                                                            \
    do {                                                                    \
        if (!(c)) {                                                         \
            if (g_Fails++ < 20) printf("FAIL line %d: %s\n", __LINE__, #c); \
        }                                                                   \
    } while (0)

inline std::vector<uint8_t> Load(const char* path) {       // empty: there is none
    std::vector<uint8_t> v;
    if (FILE* f = fopen(path, "rb")) {
        fseek(f, 0, SEEK_END);
        v.resize(ftell(f));
        fseek(f, 0, SEEK_SET);
        v.resize(fread(v.data(), 1, v.size(), f));
        fclose(f);
    }
    return v;
}
