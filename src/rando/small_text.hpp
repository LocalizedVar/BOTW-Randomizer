#pragma once
// Small text in the corner of the screen, from the 5 x 7 font: for the position
// readout, which has to work whatever the game's own font does.
#include <cstdint>
#include "../base/screen.hpp"
#include "font5x7.hpp"
#include "ui_font.hpp"

namespace Rando::SmallText {

// x, y: the top left corner, in pixels; dot: how many pixels wide one dot of the font is.
inline void Draw(base::screen::Size size, float x, float y, const char* text, float dot, float r, float g, float b) {
    constexpr unsigned kMost = 2 * Font5x7::kH * 3;                 // a row of 5 dots has at most 3 pieces
    constexpr float u = (Ui::kWhite.x + 4.0f) / Ui::kAtlasW, v = (Ui::kWhite.y + 4.0f) / Ui::kAtlasH;
    const float sx = 2.0f / static_cast<float>(size.width), sy = 2.0f / static_cast<float>(size.height);
    for (; *text; ++text, x += static_cast<float>(Font5x7::kW + 1) * dot) {
        const int c = static_cast<unsigned char>(*text) - Font5x7::kFirst;
        if (c < 0 || c >= Font5x7::kCount) continue;
        base::screen::Vertex q[kMost * 6];
        unsigned n = 0;
        for (int shadow = 1; shadow >= 0; --shadow) {               // the shadow first, half a dot away
            const float off = shadow ? dot * 0.5f : 0.0f, light = shadow ? 0.0f : 1.0f, a = shadow ? 0.8f : 1.0f;
            for (int row = 0; row < Font5x7::kH; ++row) {
                const unsigned bits = Font5x7::kGlyphs[c][row];
                for (int from = 0; from < Font5x7::kW; ++from) {
                    int to = from;
                    while (to < Font5x7::kW && (bits >> (Font5x7::kW - 1 - to) & 1)) ++to;
                    if (to == from) continue;
                    const float x0 = (x + off + static_cast<float>(from) * dot) * sx - 1.0f, x1 = (x + off + static_cast<float>(to) * dot) * sx - 1.0f;
                    const float y0 = 1.0f - (y + off + static_cast<float>(row) * dot) * sy, y1 = y0 - dot * sy;
                    const auto at = [&](float px, float py) { return base::screen::Vertex{px, py, 0, 1, u, v, r * light, g * light, b * light, a}; };
                    q[n++] = at(x0, y0); q[n++] = at(x0, y1); q[n++] = at(x1, y1);
                    q[n++] = at(x0, y0); q[n++] = at(x1, y1); q[n++] = at(x1, y0);
                    from = to;
                }
            }
        }
        base::screen::Draw(q, n);
    }
}

}  // namespace Rando::SmallText
