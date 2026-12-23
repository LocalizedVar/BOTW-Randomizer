#pragma once
// The menu's glyphs, as one 1024 x 640 RGBA atlas (white, alpha = coverage).
// The rows from 512 on are for the tracker's pictures (icons.hpp).
//
// Built at runtime from the player's own game files, content:/Font/
// Font_US.sbfarc, so the menu uses the real typefaces and button icons and the
// mod ships none of them:
//   Normal_00    body text       Special_00   headings (half size)
//   External_00  button icons    Ancient_00   Sheikah script, decoration
// If the file can't be read or parsed, the built-in 5x7 font stands in.
//
// The .sbfarc is a Yaz0-compressed SARC of BFFNT v4 fonts. Each font's sheets
// are a BNTX texture, BC4 (one coverage channel), block-linear, stored bottom
// row first. Every offset read from the file is bounds-checked.
//
// No game access here: tests builds the same atlas on a PC.
#include <cstdint>
#include "font5x7.hpp"
#include "text_util.hpp"

namespace Rando::Ui {

inline constexpr int kAtlasW = 1024, kAtlasH = 640;

struct Glyph { int16_t x, y, w, h; float left, advance; };   // atlas pixels
struct Font { Glyph g[128]; float height; bool ok; };

enum class Icon : uint8_t { A, B, X, Y, L, R, ZL, ZR, Plus, Minus, DPad, LeftRight, UpDown, Count };
inline constexpr uint16_t kIconCode[] = {
    0xe040, 0xe041, 0xe042, 0xe043, 0xe044, 0xe045, 0xe046, 0xe047,
    0xe04b, 0xe04c, 0xe049, 0xe083, 0xe084,
};
inline constexpr const char* kIconText[] = {"A", "B", "X", "Y", "L", "R", "ZL", "ZR", "+", "-", "D", "<>", "^v"};

struct Region { int16_t x, y, w, h; };
inline constexpr Region kGlow{560, 446, 64, 64};
inline constexpr Region kDiamond{628, 446, 32, 32};
inline constexpr Region kArrow{664, 446, 24, 32};
inline constexpr Region kDisc{692, 446, 40, 40};
inline constexpr Region kWhite{736, 446, 8, 8};

struct Fonts {
    Font body, title, ancient;
    Glyph icon[static_cast<unsigned>(Icon::Count)];
    bool icons;      // real button icons are in the atlas
    bool fromGame;
};

namespace impl {

// ---- containers -----------------------------------------------------------

struct View {
    const uint8_t* p; uint32_t n;
    bool Has(uint64_t o, uint64_t k) const { return o <= n && k <= n - o; }
    uint8_t U8(uint64_t o) const { return Has(o, 1) ? p[o] : 0; }
    uint16_t U16(uint64_t o) const { return static_cast<uint16_t>(U8(o) | (U8(o + 1) << 8)); }
    uint32_t U32(uint64_t o) const { return U16(o) | (static_cast<uint32_t>(U16(o + 2)) << 16); }
    bool Tag(uint64_t o, const char* t) const {
        for (int i = 0; i < 4; ++i) if (U8(o + i) != static_cast<uint8_t>(t[i])) return false;
        return Has(o, 4);
    }
    int64_t Find(uint64_t from, const char* t) const {
        for (uint64_t o = from; o + 4 <= n; o += 4) if (Tag(o, t)) return static_cast<int64_t>(o);
        return -1;
    }
    View Sub(uint64_t o, uint64_t k) const { return Has(o, k) ? View{p + o, static_cast<uint32_t>(k)} : View{p, 0}; }
};

// Returns the decompressed size, 0 on bad data.
inline uint32_t Yaz0(const uint8_t* src, uint32_t n, uint8_t* dst, uint32_t cap) {
    if (n < 16 || src[0] != 'Y' || src[1] != 'a' || src[2] != 'z' || src[3] != '0') return 0;
    const uint32_t size = (static_cast<uint32_t>(src[4]) << 24) | (src[5] << 16) | (src[6] << 8) | src[7];
    if (size > cap) return 0;
    uint32_t i = 16, o = 0;
    uint32_t bits = 0, left = 0;
    while (o < size) {
        if (!left) { if (i >= n) return 0; bits = src[i++]; left = 8; }
        if (bits & 0x80) {
            if (i >= n) return 0;
            dst[o++] = src[i++];
        } else {
            if (i + 1 >= n) return 0;
            const uint32_t b0 = src[i], b1 = src[i + 1]; i += 2;
            const uint32_t dist = (((b0 & 15) << 8) | b1) + 1;
            uint32_t len = b0 >> 4;
            if (len) len += 2; else { if (i >= n) return 0; len = src[i++] + 0x12u; }
            if (dist > o) return 0;
            for (; len && o < size; --len, ++o) dst[o] = dst[o - dist];
        }
        bits <<= 1; --left;
    }
    return size;
}

inline View SarcFile(const View& s, const char* name) {
    if (!s.Tag(0, "SARC")) return {s.p, 0};
    const uint32_t data = s.U32(0x0c), sfat = s.U16(4);
    if (!s.Tag(sfat, "SFAT")) return {s.p, 0};
    const uint32_t count = s.U16(sfat + 6), mult = s.U32(sfat + 8);
    uint32_t h = 0;
    for (const char* c = name; *c; ++c) h = h * mult + static_cast<uint8_t>(*c);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t e = sfat + 12 + 16 * i;
        if (s.U32(e) != h) continue;
        const uint32_t b = s.U32(e + 8), z = s.U32(e + 12);
        return z >= b ? s.Sub(static_cast<uint64_t>(data) + b, z - b) : View{s.p, 0};
    }
    return {s.p, 0};
}

// ---- fonts ----------------------------------------------------------------

struct FontFile {
    View f;
    uint32_t cellW, cellH, cols, rows, sheetW, sheetH, layers, blockHeight, layerSize;
    uint64_t pixels, cmap, cwdh;
    bool ok;

    explicit FontFile(const View& v) : f(v), ok(false) {
        cellW = cellH = cols = rows = sheetW = sheetH = layers = blockHeight = layerSize = 0;
        pixels = cmap = cwdh = 0;
        if (!f.Tag(0, "FFNT")) return;
        const int64_t finf = f.Find(0, "FINF"), tglp = f.Find(0, "TGLP");
        if (finf < 0 || tglp < 0) return;
        cwdh = f.U32(finf + 0x18); cmap = f.U32(finf + 0x1c);
        cellW = f.U8(tglp + 8); cellH = f.U8(tglp + 9);
        cols = f.U16(tglp + 0x14); rows = f.U16(tglp + 0x16);
        const uint64_t bntx = f.U32(tglp + 0x1c);
        const int64_t t = f.Find(bntx, "BRTI");
        if (t < 0 || !cols || !rows || !cellW || !cellH) return;
        if ((f.U32(t + 0x1c) >> 8) != 0x1d) return;   // BC4
        sheetW = f.U32(t + 0x24); sheetH = f.U32(t + 0x28);
        layers = f.U32(t + 0x30);
        const uint32_t bh = f.U32(t + 0x34);
        const uint32_t size = f.U32(t + 0x50);
        const uint64_t mips = bntx + f.U32(t + 0x70);
        pixels = bntx + f.U32(mips);
        if (bh > 5 || !layers || layers > 16 || !sheetW || !sheetH || sheetW > 4096 || sheetH > 4096) return;
        blockHeight = 1u << bh; layerSize = size / layers;
        ok = f.Has(pixels, size);
    }

    int Index(uint32_t code) const {
        uint64_t m = cmap;
        for (int guard = 0; m && guard < 64; ++guard) {
            const uint32_t a = f.U32(m), e = f.U32(m + 4), type = f.U16(m + 8);
            const uint64_t d = m + 16;
            if (code >= a && code <= e) {
                if (type == 0) return static_cast<int>(f.U16(d) + code - a);
                if (type == 1) { const uint32_t g = f.U16(d + 2 * (code - a)); if (g != 0xffff) return static_cast<int>(g); }
                if (type == 2) {
                    const uint32_t k = f.U16(d);
                    for (uint32_t i = 0; i < k; ++i)
                        if (f.U32(d + 4 + 8 * i) == code) return static_cast<int>(f.U16(d + 8 + 8 * i));
                }
            }
            m = f.U32(m + 12);
        }
        return -1;
    }

    void Widths(uint32_t idx, int& left, int& glyph, int& adv) const {
        left = 0; glyph = static_cast<int>(cellW); adv = static_cast<int>(cellW);
        uint64_t w = cwdh;
        for (int guard = 0; w && guard < 64; ++guard) {
            const uint32_t a = f.U16(w), e = f.U16(w + 2);
            if (idx >= a && idx <= e) {
                const uint64_t o = w + 8 + 3 * (idx - a);
                left = static_cast<int8_t>(f.U8(o)); glyph = f.U8(o + 1); adv = f.U8(o + 2);
                return;
            }
            w = f.U32(w + 4);
        }
    }

    // Coverage at (x, y) of a layer, y counted from the visual top.
    uint8_t Sample(uint32_t layer, uint32_t x, uint32_t y) const {
        if (x >= sheetW || y >= sheetH) return 0;
        y = sheetH - 1 - y;
        const uint32_t bx = x / 4, by = y / 4, xb = bx * 8;
        const uint32_t gobs = ((sheetW / 4) * 8 + 63) / 64;
        const uint32_t gob = ((by / 8) / blockHeight) * gobs * blockHeight + (xb / 64) * blockHeight + (by / 8) % blockHeight;
        const uint32_t xi = xb % 64, yi = by % 8;
        const uint64_t o = pixels + static_cast<uint64_t>(layer) * layerSize + gob * 512u + (xi / 32) * 256 +
                           (yi / 2) * 64 + ((xi % 32) / 16) * 32 + (yi % 2) * 16 + xi % 16;
        if (!f.Has(o, 8)) return 0;
        const uint32_t a = f.p[o], b = f.p[o + 1];
        const uint32_t bit = 3 * ((y % 4) * 4 + x % 4);
        uint64_t v = 0;
        for (int i = 0; i < 6; ++i) v |= static_cast<uint64_t>(f.p[o + 2 + i]) << (8 * i);
        const uint32_t c = static_cast<uint32_t>(v >> bit) & 7;
        if (c == 0) return static_cast<uint8_t>(a);
        if (c == 1) return static_cast<uint8_t>(b);
        if (a > b) return static_cast<uint8_t>(((8 - c) * a + (c - 1) * b) / 7);
        if (c == 6) return 0;
        if (c == 7) return 255;
        return static_cast<uint8_t>(((6 - c) * a + (c - 1) * b) / 5);
    }
};

inline void Put(uint8_t* atlas, int x, int y, uint32_t a) {
    if (x < 0 || y < 0 || x >= kAtlasW || y >= kAtlasH) return;
    uint8_t* p = atlas + (static_cast<uint32_t>(y) * kAtlasW + static_cast<uint32_t>(x)) * 4;
    p[0] = p[1] = p[2] = 0xFF; p[3] = static_cast<uint8_t>(a > 255 ? 255 : a);
}

// Copies one glyph, shrunk by `div`, to (ax, ay).
inline bool CopyGlyph(const FontFile& ff, uint32_t code, uint8_t* atlas, int ax, int ay, int div, Glyph& g) {
    const int idx = ff.Index(code);
    if (idx < 0) return false;
    const uint32_t per = ff.cols * ff.rows, layer = static_cast<uint32_t>(idx) / per, k = static_cast<uint32_t>(idx) % per;
    if (layer >= ff.layers) return false;
    int left, gw, adv; ff.Widths(static_cast<uint32_t>(idx), left, gw, adv);
    if (gw > static_cast<int>(ff.cellW)) gw = static_cast<int>(ff.cellW);
    const uint32_t sx = (k % ff.cols) * (ff.cellW + 1) + 1, sy = (k / ff.cols) * (ff.cellH + 1) + 1;
    const int w = (gw + div - 1) / div, h = (static_cast<int>(ff.cellH) + div - 1) / div;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            uint32_t sum = 0;
            for (int j = 0; j < div; ++j)
                for (int i = 0; i < div; ++i)
                    if (x * div + i < gw && y * div + j < static_cast<int>(ff.cellH))
                        sum += ff.Sample(layer, sx + static_cast<uint32_t>(x * div + i), sy + static_cast<uint32_t>(y * div + j));
            Put(atlas, ax + x, ay + y, sum / static_cast<uint32_t>(div * div));
        }
    const float d = static_cast<float>(div);
    g = {static_cast<int16_t>(ax), static_cast<int16_t>(ay), static_cast<int16_t>(w), static_cast<int16_t>(h),
         static_cast<float>(left) / d, static_cast<float>(adv) / d};
    return true;
}

inline bool LoadFont(const View& file, uint8_t* atlas, Font& out, uint32_t first, uint32_t last,
                     int x0, int y0, int x1, int y1, int div) {
    const FontFile ff(file);
    if (!ff.ok) return false;
    const int cw = static_cast<int>(ff.cellW) / div + 2, ch = static_cast<int>(ff.cellH) / div + 2;
    int x = x0, y = y0; unsigned got = 0;
    for (uint32_t c = first; c <= last; ++c) {
        if (x + cw > x1) { x = x0; y += ch; }
        if (y + ch > y1) break;
        if (!CopyGlyph(ff, c, atlas, x, y, div, out.g[c])) continue;
        x += cw; ++got;
    }
    out.height = static_cast<float>(ff.cellH) / static_cast<float>(div);
    out.ok = got > 10;
    return out.ok;
}

// ---- shapes and the fallback ----------------------------------------------

inline float Clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline float Abs(float v) { return v < 0 ? -v : v; }
inline float Sqrt(float v) {
    if (v <= 0) return 0;
    float r = v > 1 ? v : 1;
    for (int i = 0; i < 12; ++i) r = 0.5f * (r + v / r);
    return r;
}

inline void Shapes(uint8_t* atlas) {
    for (int y = 0; y < kGlow.h; ++y)          // frame glow, drawn 9-sliced: 0 at the edge, 1 at 16 px in
        for (int x = 0; x < kGlow.w; ++x) {
            const float fx = x + 0.5f, fy = y + 0.5f;
            const float dx = fx < 16 ? 16 - fx : fx > 48 ? fx - 48 : 0, dy = fy < 16 ? 16 - fy : fy > 48 ? fy - 48 : 0;
            const float t = Clamp01(1.0f - Sqrt(dx * dx + dy * dy) / 16.0f);
            Put(atlas, kGlow.x + x, kGlow.y + y, static_cast<uint32_t>(255.0f * t * t));
        }
    for (int y = 0; y < kDiamond.h; ++y)
        for (int x = 0; x < kDiamond.w; ++x)
            Put(atlas, kDiamond.x + x, kDiamond.y + y,
                static_cast<uint32_t>(255.0f * Clamp01(15.0f - Abs(x + 0.5f - 16) - Abs(y + 0.5f - 16))));
    for (int y = 0; y < kArrow.h; ++y)         // points right
        for (int x = 0; x < kArrow.w; ++x) {
            const float half = (22.0f - (x + 0.5f)) * 0.68f;
            Put(atlas, kArrow.x + x, kArrow.y + y, static_cast<uint32_t>(255.0f * Clamp01(half - Abs(y + 0.5f - 16)) * (x > 0 ? 1.0f : 0.0f)));
        }
    for (int y = 0; y < kDisc.h; ++y)
        for (int x = 0; x < kDisc.w; ++x) {
            const float dx = x + 0.5f - 20, dy = y + 0.5f - 20;
            Put(atlas, kDisc.x + x, kDisc.y + y, static_cast<uint32_t>(255.0f * Clamp01(19.0f - Sqrt(dx * dx + dy * dy))));
        }
    for (int y = 0; y < kWhite.h; ++y) for (int x = 0; x < kWhite.w; ++x) Put(atlas, kWhite.x + x, kWhite.y + y, 255);
}

inline void Fallback(uint8_t* atlas, Font& f, int y0) {
    constexpr int kS = 4;
    for (int i = 0; i < Font5x7::kCount; ++i) {
        const int ax = (i % 32) * 24, ay = y0 + (i / 32) * 40;
        for (int y = 0; y < Font5x7::kH * kS; ++y)
            for (int x = 0; x < Font5x7::kW * kS; ++x)
                if ((Font5x7::kGlyphs[i][y / kS] >> (4 - x / kS)) & 1) Put(atlas, ax + x, ay + 5 + y, 255);
        f.g[(Font5x7::kFirst + i) & 127] = {static_cast<int16_t>(ax), static_cast<int16_t>(ay), 20, 38, 0, i ? 23.0f : 14.0f};
    }
    f.height = 38; f.ok = true;
}

}  // namespace impl

// `sbfarc`: the compressed file (size 0 = none). `scratch` holds it
// decompressed (about 3.7 MB). `atlas`: kAtlasW * kAtlasH * 4 bytes.
inline void BuildAtlas(Fonts& f, uint8_t* atlas, const uint8_t* sbfarc, uint32_t size, uint8_t* scratch, uint32_t scratchCap) {
    using namespace impl;
    for (int i = 0; i < kAtlasW * kAtlasH; ++i) { atlas[4 * i] = atlas[4 * i + 1] = atlas[4 * i + 2] = 0xFF; atlas[4 * i + 3] = 0; }
    f = Fonts{};
    Shapes(atlas);
    const uint32_t n = size ? Yaz0(sbfarc, size, scratch, scratchCap) : 0;
    const View sarc{scratch, n};
    f.fromGame = n && LoadFont(SarcFile(sarc, "Normal_00.bffnt"), atlas, f.body, 0x20, 0x7e, 0, 0, 1024, 164, 1);
    if (!f.fromGame) {
        f.body = Font{};
        Fallback(atlas, f.body, 0);
        f.title = f.body;
        return;
    }
    if (!LoadFont(SarcFile(sarc, "Special_00.bffnt"), atlas, f.title, 0x20, 0x7a, 0, 164, 1024, 392, 2)) f.title = f.body;
    LoadFont(SarcFile(sarc, "Ancient_00.bffnt"), atlas, f.ancient, 0x30, 0x5a, 0, 444, 552, 476, 1);
    const FontFile ex(SarcFile(sarc, "External_00.bffnt"));
    f.icons = ex.ok;
    for (unsigned i = 0; ex.ok && i < static_cast<unsigned>(Icon::Count); ++i)
        if (!CopyGlyph(ex, kIconCode[i], atlas, static_cast<int>(i) * 52, 392, 1, f.icon[i])) f.icons = false;
}

}  // namespace Rando::Ui
