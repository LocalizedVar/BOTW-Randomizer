#pragma once
// Drawing for the menu: everything becomes textured triangles from one atlas
// (ui_font.hpp), in a fixed 1280 x 720 space scaled to the real screen.
#include <cstdint>
#include "ui_font.hpp"

namespace WiiXLaunch::BotW::Rando::Ui {

struct Vertex { float x, y, z, w, u, v, r, g, b, a; };   // = NVN::TextureVertex
struct Color { float r, g, b, a; };
inline constexpr Color Alpha(Color c, float a) { return {c.r, c.g, c.b, c.a * a}; }

enum class Align : uint8_t { Left, Center, Right };

class Canvas {
public:
    static constexpr unsigned kMaxQuads = 2600;
    const Fonts* fonts = nullptr;

    void Begin(const Fonts* f) { fonts = f; m_Count = 0; dropped = 0; }
    const Vertex* Data() const { return m_V; }
    unsigned Count() const { return m_Count; }
    unsigned dropped = 0;

    void Quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1,
              Color tl, Color tr, Color br, Color bl) {
        if (m_Count + 6 > kMaxQuads * 6) { ++dropped; return; }
        const float x0 = x / 640.0f - 1.0f, x1 = (x + w) / 640.0f - 1.0f;
        const float yt = 1.0f - y / 360.0f, yb = 1.0f - (y + h) / 360.0f;
        u0 /= kAtlasW; u1 /= kAtlasW; v0 /= kAtlasH; v1 /= kAtlasH;
        Vertex* q = m_V + m_Count;
        q[0] = {x0, yt, 0, 1, u0, v0, tl.r, tl.g, tl.b, tl.a};
        q[1] = {x0, yb, 0, 1, u0, v1, bl.r, bl.g, bl.b, bl.a};
        q[2] = {x1, yb, 0, 1, u1, v1, br.r, br.g, br.b, br.a};
        q[3] = q[0]; q[4] = q[2];
        q[5] = {x1, yt, 0, 1, u1, v0, tr.r, tr.g, tr.b, tr.a};
        m_Count += 6;
    }
    void Sprite(const Region& s, float x, float y, float w, float h, Color c, bool flipX = false) {
        const float u0 = s.x, u1 = static_cast<float>(s.x + s.w);
        Quad(x, y, w, h, flipX ? u1 : u0, s.y, flipX ? u0 : u1, static_cast<float>(s.y + s.h), c, c, c, c);
    }
    void Rect4(float x, float y, float w, float h, Color tl, Color tr, Color br, Color bl) {
        const float u = kWhite.x + 4.0f, v = kWhite.y + 4.0f;
        Quad(x, y, w, h, u, v, u, v, tl, tr, br, bl);
    }
    void Rect(float x, float y, float w, float h, Color c) { Rect4(x, y, w, h, c, c, c, c); }
    void RectV(float x, float y, float w, float h, Color top, Color bottom) { Rect4(x, y, w, h, top, top, bottom, bottom); }
    void RectH(float x, float y, float w, float h, Color l, Color r) { Rect4(x, y, w, h, l, r, r, l); }

    // Thin lines are 4/3 or 2 units on even coordinates, so their edges fall
    // between pixels at both 720p and 1080p.
    static constexpr float kThin = 4.0f / 3.0f;

    // A line that fades out at both ends.
    void Rule(float x, float y, float w, Color c, float h = kThin) {
        const Color z = Alpha(c, 0);
        RectH(x, y, w * 0.25f, h, z, c);
        Rect(x + w * 0.25f, y, w * 0.5f, h, c);
        RectH(x + w * 0.75f, y, w * 0.25f, h, c, z);
    }
    void Frame(float x, float y, float w, float h, Color c, float t = 2) {
        Rect(x, y, w, t, c); Rect(x, y + h - t, w, t, c);
        Rect(x, y + t, t, h - 2 * t, c); Rect(x + w - t, y + t, t, h - 2 * t, c);
    }
    void Diamond(float cx, float cy, float r, Color c) { Sprite(kDiamond, cx - r, cy - r, 2 * r, 2 * r, c); }
    void Glow(float x, float y, float w, float h, float r, Color c) {      // around and under a box
        if (r > w * 0.5f) r = w * 0.5f;
        if (r > h * 0.5f) r = h * 0.5f;
        const float X[4] = {x - r, x + r, x + w - r, x + w + r}, Y[4] = {y - r, y + r, y + h - r, y + h + r};
        const float U[4] = {0, 16, 48, 64};
        for (int j = 0; j < 3; ++j)
            for (int i = 0; i < 3; ++i)
                Quad(X[i], Y[j], X[i + 1] - X[i], Y[j + 1] - Y[j], kGlow.x + U[i], kGlow.y + U[j],
                     kGlow.x + U[i + 1], kGlow.y + U[j + 1], c, c, c, c);
    }

    float Width(const Font& f, const char* s, float size) const {
        const float k = size / f.height; float w = 0;
        for (; *s; ++s) w += G(f, *s).advance * k;
        return w;
    }
    float Text(const Font& f, float x, float y, float size, const char* s, Color c, Align al = Align::Left) {
        return TextN(f, x, y, size, s, Len(s), c, al);
    }
    // `y` is the top of the line; returns the x after the text.
    float TextN(const Font& f, float x, float y, float size, const char* s, unsigned n, Color c, Align al = Align::Left) {
        const float k = size / f.height;
        if (al != Align::Left) {
            float w = 0;
            for (unsigned i = 0; i < n && s[i]; ++i) w += G(f, s[i]).advance * k;
            x -= al == Align::Center ? w * 0.5f : w;
        }
        for (unsigned i = 0; i < n && s[i]; ++i) {
            const Glyph& g = G(f, s[i]);
            if (s[i] != ' ' && g.w)
                Quad(x + g.left * k, y, g.w * k, g.h * k, g.x, g.y, static_cast<float>(g.x + g.w), static_cast<float>(g.y + g.h), c, c, c, c);
            x += g.advance * k;
        }
        return x;
    }
    // Text shrunk to fit `maxW`.
    float TextFit(const Font& f, float x, float y, float size, float maxW, const char* s, Color c, Align al = Align::Left) {
        const float w = Width(f, s, size);
        const float z = w > maxW ? size * maxW / w : size;
        return Text(f, x, y + (size - z) * 0.5f, z, s, c, al);
    }
    // Word-wrapped; returns the y after the last line.
    float Wrapped(const Font& f, float x, float y, float size, float maxW, float lineH, const char* s, Color c) {
        const float k = size / f.height;
        while (*s) {
            unsigned n = 0, brk = 0; float w = 0;
            while (s[n] && s[n] != '\n') {
                if (s[n] == ' ') brk = n;
                w += G(f, s[n]).advance * k;
                if (w > maxW && n) { if (brk) n = brk; break; }
                ++n;
            }
            TextN(f, x, y, size, s, n, c);
            y += lineH;
            s += n;
            while (*s == ' ' || *s == '\n') ++s;
        }
        return y;
    }

    // A button icon followed by a label; returns the x after it.
    float Hint(float x, float y, Icon ic, const char* label, Color c) {
        const unsigned i = static_cast<unsigned>(ic);
        constexpr float kSize = 30;
        if (fonts->icons) {
            const Glyph& g = fonts->icon[i];
            const float k = kSize / 50.0f;
            Quad(x, y, g.w * k, g.h * k, g.x, g.y, static_cast<float>(g.x + g.w), static_cast<float>(g.y + g.h), c, c, c, c);
            x += g.w * k + 6;
        } else {
            Sprite(kDisc, x, y + 2, 26, 26, c);
            TextFit(fonts->body, x + 13, y + 6, 18, 20, kIconText[i], {0, 0, 0, 1}, Align::Center);
            x += 32;
        }
        return Text(fonts->body, x, y + 3, 23, label, c);
    }
    float HintWidth(Icon ic, const char* label) const {
        return (fonts->icons ? fonts->icon[static_cast<unsigned>(ic)].w * 0.6f + 6 : 32) + Width(fonts->body, label, 23);
    }

private:
    const Glyph& G(const Font& f, char ch) const {
        const unsigned c = static_cast<unsigned char>(ch);
        if (c < 128 && (f.g[c].advance > 0)) return f.g[c];
        return f.g[static_cast<unsigned>('?')];
    }
    Vertex m_V[kMaxQuads * 6];
    unsigned m_Count = 0;
};

}  // namespace WiiXLaunch::BotW::Rando::Ui
