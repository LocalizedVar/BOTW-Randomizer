#pragma once
// Shared by the menu tests: a software renderer for Ui::Canvas and the buttons.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "rando/ui_widgets.hpp"
#include "rando/watermark.hpp"

using namespace Rando;
using namespace Ui;

static int g_Fails = 0;
#define CHECK(c)                                        \
    do {                                                \
        if (!(c)) {                                     \
            printf("FAIL line %d: %s\n", __LINE__, #c); \
            ++g_Fails;                                  \
        }                                               \
    } while (0)

static uint8_t g_Atlas[kAtlasW * kAtlasH * 4];
static Fonts g_Fonts;
static Canvas g_Canvas;
static unsigned g_MaxQuads = 0;
static bool g_Render = false;

// ---- a small software rasterizer: bilinear, alpha blended -----------------
static constexpr int W = 1280, H = 720;
static float g_Fb[W * H * 3];

static void Sample(float u, float v, float (&out)[4]) {
    const float x = u * kAtlasW - 0.5f, y = v * kAtlasH - 0.5f;
    const int ix = (int)floorf(x), iy = (int)floorf(y);
    const float fx = x - ix, fy = y - iy;
    auto at = [](int i, int j, int k) {
        i = i < 0 ? 0 : i >= kAtlasW ? kAtlasW - 1 : i;
        j = j < 0 ? 0 : j >= kAtlasH ? kAtlasH - 1 : j;
        return g_Atlas[(j * kAtlasW + i) * 4 + k] / 255.0f;
    };
    for (int k = 0; k < 4; ++k)
        out[k] = (at(ix, iy, k) * (1 - fx) + at(ix + 1, iy, k) * fx) * (1 - fy) + (at(ix, iy + 1, k) * (1 - fx) + at(ix + 1, iy + 1, k) * fx) * fy;
}
// Quads are axis-aligned: vertices 0 (top left) and 2 (bottom right) say it all.
static void DrawAll() {
    const Vertex* v = g_Canvas.Data();
    for (unsigned q = 0; q < g_Canvas.Count(); q += 6) {
        const Vertex &tl = v[q], &bl = v[q + 1], &br = v[q + 2], &tr = v[q + 5];
        const float x0 = (tl.x + 1) * W / 2, x1 = (br.x + 1) * W / 2, y0 = (1 - tl.y) * H / 2, y1 = (1 - br.y) * H / 2;
        for (int y = (int)ceilf(y0 - 0.5f - 1e-3f); y + 0.5f < y1 - 1e-3f; ++y)
            for (int x = (int)ceilf(x0 - 0.5f - 1e-3f); x + 0.5f < x1 - 1e-3f; ++x) {
                if (x < 0 || y < 0 || x >= W || y >= H) continue;
                const float s = (x + 0.5f - x0) / (x1 - x0), t = (y + 0.5f - y0) / (y1 - y0);
                auto mix = [&](float Vertex::* m) { return (tl.*m * (1 - s) + tr.*m * s) * (1 - t) + (bl.*m * (1 - s) + br.*m * s) * t; };
                float tex[4];
                Sample(mix(&Vertex::u), mix(&Vertex::v), tex);
                float a = mix(&Vertex::a) * tex[3];
                if (a < 0.004f) continue;
                if (a > 1) a = 1;
                float* p = g_Fb + (y * W + x) * 3;
                const float c[3] = {mix(&Vertex::r) * tex[0], mix(&Vertex::g) * tex[1], mix(&Vertex::b) * tex[2]};
                for (int k = 0; k < 3; ++k) p[k] = p[k] * (1 - a) + c[k] * a;
            }
    }
}
static void Background() {
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const float g = (float)y / H;
            float* p = g_Fb + (y * W + x) * 3;
            p[0] = 0.45f + 0.2f * g;
            p[1] = 0.6f - 0.1f * g;
            p[2] = 0.7f - 0.3f * g;
        }
}
static void Write(const char* name) {
    g_Canvas.Begin(&g_Fonts);
    Watermark::Draw(g_Canvas);
    DrawAll();    // as in the game, over everything
    char fn[64];
    sprintf(fn, "%s.ppm", name);
    FILE* f = fopen(fn, "wb");
    fprintf(f, "P6 %d %d 255\n", W, H);
    for (float c : g_Fb) fputc((int)(c * 255 + 0.5f), f);
    fclose(f);
}
static bool Pad::* const kButtons[12] = {&Pad::up, &Pad::down, &Pad::left, &Pad::right, &Pad::a,    &Pad::b,
                                         &Pad::x,  &Pad::y,    &Pad::l,    &Pad::r,     &Pad::plus, &Pad::minus};
enum { Up, Down, Left, Right, A, B, X, Y, L, R, Plus, Minus };

static std::vector<uint8_t> Load(const char* p) {
    std::vector<uint8_t> v;
    if (FILE* f = fopen(p, "rb")) {
        fseek(f, 0, SEEK_END);
        v.resize(ftell(f));
        fseek(f, 0, SEEK_SET);
        v.resize(fread(v.data(), 1, v.size(), f));
        fclose(f);
    }
    return v;
}
