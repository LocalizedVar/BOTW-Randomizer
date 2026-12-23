#pragma once
// What the randomizer's menus share: buttons with auto-repeat, the look of
// rows, panels and tabs, and the on-screen keyboard. menu.hpp is the New Game
// menu, debug_menu.hpp the one opened while playing.
#include <cstdint>
#include "text_util.hpp"
#include "ui_draw.hpp"
#include "version.hpp"

namespace WiiXLaunch::BotW::Rando::Ui {

struct Pad { bool up, down, left, right, a, b, x, y, l, r, plus, minus; };

enum class Sfx : uint8_t { None, Cursor, Decide, Cancel, Page, Start, Error, Type };

namespace Pal {
inline constexpr Color kText{0.95f, 0.94f, 0.88f, 1}, kDim{0.66f, 0.67f, 0.64f, 1}, kOff{0.43f, 0.44f, 0.43f, 1};
inline constexpr Color kGold{0.95f, 0.81f, 0.47f, 1}, kBlue{0.42f, 0.86f, 1.0f, 1}, kLine{0.80f, 0.78f, 0.66f, 0.55f};
inline constexpr Color kSelect{1.0f, 0.96f, 0.76f, 1}, kWarn{1.0f, 0.55f, 0.42f, 1};
}  // namespace Pal

class Widgets {
public:
    Sfx TakeSound() { const Sfx s = m_Sfx; m_Sfx = Sfx::None; return s; }
    void Note(const char* t, bool warn = false) { m_Note.Clear().Add(t); m_NoteWarn = warn; m_NoteLeft = 150; }

protected:
    static constexpr int kVisible = 9;
    static constexpr float kRowH = 46, kTop = 216;
    static constexpr unsigned kMaxTabs = 10;

    void ResetInput() {        // whatever is held now doesn't count as a press
        m_Prev = Pad{true, true, true, true, true, true, true, true, true, true, true, true};
        m_Age = 0; m_Sfx = Sfx::None; m_NoteLeft = 0;
    }
    void NextFrame() { ++m_Age; if (m_NoteLeft) --m_NoteLeft; }

    // Presses, with auto-repeat on the directions.
    Pad Edges(const Pad& n, bool repeatB) {
        Pad e{};
        auto rep = [](bool now, bool prev, unsigned& held) {
            if (!now) { held = 0; return false; }
            if (!prev) { held = 1; return true; }
            if (held) ++held;
            return held > 16 && (held - 16) % 4 == 0;
        };
        e.up = rep(n.up, m_Prev.up, m_Held[0]); e.down = rep(n.down, m_Prev.down, m_Held[1]);
        e.left = rep(n.left, m_Prev.left, m_Held[2]); e.right = rep(n.right, m_Prev.right, m_Held[3]);
        e.b = rep(n.b, m_Prev.b, m_Held[4]) && (repeatB || !m_Prev.b);
        e.a = n.a && !m_Prev.a; e.x = n.x && !m_Prev.x; e.y = n.y && !m_Prev.y;
        e.l = n.l && !m_Prev.l; e.r = n.r && !m_Prev.r;
        e.plus = n.plus && !m_Prev.plus; e.minus = n.minus && !m_Prev.minus;
        m_Prev = n;
        return e;
    }
    void Play(Sfx s) { m_Sfx = s; }

    // Moves the cursor of a list and keeps it in view.
    void MoveCursor(const Pad& p, int& cur, int& top, int rows) {
        if (rows <= 0) { cur = top = 0; return; }
        if (cur >= rows) cur = rows - 1;
        if (p.up || p.down) {
            cur = (cur + (p.down ? 1 : rows - 1)) % rows;
            Play(Sfx::Cursor);
        }
        if (cur < top) top = cur;
        if (cur >= top + kVisible) top = cur - kVisible + 1;
    }

    // ---- keyboard ---------------------------------------------------------

    enum class KeyResult : uint8_t { Typing, Done, Cancel };
    static constexpr const char* kKeys[2][4] = {
        {"1234567890", "qwertyuiop", "asdfghjkl'", "zxcvbnm-_."},
        {"!?#$%&()+=", "QWERTYUIOP", "ASDFGHJKL'", "ZXCVBNM-_."},
    };
    void OpenKeys(const char* title, const char* text, unsigned max, bool shift, int row = 1) {
        m_KeyTitle = title; m_Field.Clear().Add(text); m_FieldMax = max;
        m_KeyRow = row; m_KeyCol = 0; m_Shift = shift;
        Play(Sfx::Decide);
    }
    void Type(char ch) {
        if (m_Field.n >= m_FieldMax || (ch == ' ' && !m_Field.n)) { Play(Sfx::Error); return; }
        m_Field.Ch(ch); Play(Sfx::Type);
        if (m_KeyRow > 0 && m_Shift && ch != ' ') m_Shift = false;
    }
    void Backspace() {
        if (m_Field.n) { m_Field.s[--m_Field.n] = '\0'; Play(Sfx::Type); }
        else { m_KeyResult = KeyResult::Cancel; Play(Sfx::Cancel); }
    }
    KeyResult TickKeys(const Pad& p) { m_KeyResult = KeyResult::Typing; Keys(p); return m_KeyResult; }
    void Keys(const Pad& p) {
        constexpr int kActionCols[4] = {0, 3, 5, 8};        // Shift, Space, Delete, Done
        if (p.up || p.down) {
            m_KeyRow = (m_KeyRow + (p.down ? 1 : 4)) % 5;
            Play(Sfx::Cursor);
        }
        if (p.left || p.right) {
            if (m_KeyRow < 4) m_KeyCol = (m_KeyCol + (p.right ? 1 : 9)) % 10;
            else { const int a = (Action() + (p.right ? 1 : 3)) % 4; m_KeyCol = kActionCols[a]; }
            Play(Sfx::Cursor);
        }
        if (p.minus) { m_KeyResult = KeyResult::Cancel; Play(Sfx::Cancel); return; }
        if (p.plus) { m_KeyResult = KeyResult::Done; return; }
        if (p.b) { Backspace(); return; }
        if (p.x) { m_Shift = !m_Shift; Play(Sfx::Cursor); return; }
        if (p.y) { Type(' '); return; }
        if (!p.a) return;
        if (m_KeyRow < 4) { Type(kKeys[m_Shift][m_KeyRow][m_KeyCol]); return; }
        switch (Action()) {
            case 0: m_Shift = !m_Shift; Play(Sfx::Cursor); break;
            case 1: Type(' '); break;
            case 2: if (m_Field.n) Backspace(); else Play(Sfx::Error); break;
            default: m_KeyResult = KeyResult::Done;
        }
    }
    int Action() const { return m_KeyCol < 2 ? 0 : m_KeyCol < 5 ? 1 : m_KeyCol < 8 ? 2 : 3; }

    // ---- drawing ----------------------------------------------------------

    float Pulse() const {       // 0..1..0, smooth, about 1.5 s
        const float t = static_cast<float>(m_Age % 48) / 24.0f, u = t < 1 ? t : 2 - t;
        return u * u * (3 - 2 * u);
    }
    void Header(Canvas& c, const char* title, const char* ancient, const char* const* tabs, unsigned count, unsigned cur) {
        const Fonts& f = *c.fonts;
        if (f.ancient.ok) {     // Sheikah script behind the title
            c.Text(f.ancient, 640, 10, 44, ancient, Alpha(Pal::kBlue, 0.07f + 0.03f * Pulse()), Align::Center);
        }
        c.Text(f.title, 640, 18, 58, title, Pal::kText, Align::Center);
        Str<24> v; v.Add("Version ").Num(kRandomizerVersion.major).Ch('.').Num(kRandomizerVersion.minor).Ch('.').Num(kRandomizerVersion.patch);
        c.Text(f.body, 1216, 40, 20, v.s, Pal::kDim, Align::Right);
        c.Rule(140, 80, 1000, Pal::kLine);
        c.Diamond(640, 81, 6, Pal::kGold);

        float w[kMaxTabs], total = 0;
        if (count > kMaxTabs) count = kMaxTabs;
        constexpr float kSize = 25, kGap = 34;
        for (unsigned i = 0; i < count; ++i) { w[i] = c.Width(f.body, tabs[i], kSize); total += w[i] + (i ? kGap : 0); }
        const float room = 1090;
        const float k = total > room ? room / total : 1;
        float x = 640 - total * k * 0.5f;
        c.Hint(x - 52, 96, Icon::L, "", Pal::kText);
        for (unsigned i = 0; i < count; ++i) {
            const bool on = i == cur;
            if (on) {
                c.Glow(x - 6, 102, w[i] * k + 12, 24, 16, Alpha(Pal::kSelect, 0.10f + 0.06f * Pulse()));
                c.Rule(x - 14, 128, w[i] * k + 28, Alpha(Pal::kGold, 0.95f), 2);
                c.Diamond(x + w[i] * k * 0.5f, 130, 4.5f, Pal::kGold);
            }
            c.Text(f.body, x, 98, kSize * k, tabs[i], on ? Pal::kSelect : Pal::kDim);
            x += (w[i] + kGap) * k;
        }
        c.Hint(x - kGap * k + 22, 96, Icon::R, "", Pal::kText);
    }

    void Row(Canvas& c, float x, float y, float w, bool on, bool enabled) {
        if (!on) { c.Rect(x, y + kRowH - 4, w, Canvas::kThin, {1, 1, 1, enabled ? 0.10f : 0.06f}); return; }
        const float p = Pulse();
        c.Glow(x, y, w, kRowH - 4, 12, Alpha(Pal::kSelect, 0.16f + 0.14f * p));
        c.RectH(x, y, w, kRowH - 4, {0.30f, 0.29f, 0.22f, 0.62f}, {0.12f, 0.12f, 0.10f, 0.45f});
        c.Frame(x, y, w, kRowH - 4, Alpha(Pal::kSelect, 0.75f + 0.25f * p));
        c.Diamond(x, y + kRowH * 0.5f - 2, 5, Pal::kSelect); c.Diamond(x + w, y + kRowH * 0.5f - 2, 5, Pal::kSelect);
    }
    void Panel(Canvas& c, float x, float y, float w, float h) {
        c.RectV(x, y, w, h, {0.05f, 0.08f, 0.09f, 0.62f}, {0.02f, 0.03f, 0.04f, 0.62f});
        c.Frame(x, y, w, h, Alpha(Pal::kLine, 0.55f), Canvas::kThin);
        for (int i = 0; i < 4; ++i) c.Diamond(i & 1 ? x + w : x, i & 2 ? y + h : y, 4, Alpha(Pal::kGold, 0.9f));
    }
    void ScrollBar(Canvas& c, float x, int rows, int top) {
        if (rows <= kVisible) return;
        const float h = kRowH * kVisible;
        c.Rect(x, kTop, 3, h, {1, 1, 1, 0.12f});
        c.Rect(x, kTop + h * static_cast<float>(top) / static_cast<float>(rows), 3, h * kVisible / static_cast<float>(rows), Alpha(Pal::kGold, 0.8f));
    }
    void SectionTitle(Canvas& c, const char* help) {
        c.Text(c.fonts->body, 640, 150, 23, help, Pal::kDim, Align::Center);
    }

    struct H { Icon i; const char* t; };
    void Footer(Canvas& c, const H* h, int n) {
        const Font& f = c.fonts->body;
        c.Rule(140, 652, 1000, Pal::kLine);
        if (m_NoteLeft) {
            const float a = m_NoteLeft < 20 ? static_cast<float>(m_NoteLeft) / 20.0f : 1.0f;
            c.TextFit(f, 74, 670, 25, 520, m_Note.s, Alpha(m_NoteWarn ? Pal::kWarn : Pal::kGold, a));
        }
        float w = 0;
        for (int i = 0; i < n; ++i) w += c.HintWidth(h[i].i, h[i].t) + (i ? 26 : 0);
        float x = 1210 - w;
        for (int i = 0; i < n; ++i) x = c.Hint(x, 666, h[i].i, h[i].t, Pal::kText) + 26;
    }

    void Box(Canvas& c, float x, float y, float w, float h) {
        c.Rect(0, 0, 1280, 720, {0, 0, 0, 0.60f});
        c.Glow(x, y, w, h, 24, {0, 0, 0, 0.8f});
        c.RectV(x, y, w, h, {0.06f, 0.09f, 0.10f, 0.98f}, {0.02f, 0.03f, 0.04f, 0.98f});
        c.Frame(x, y, w, h, Alpha(Pal::kSelect, 0.8f));
        c.Frame(x + 6, y + 6, w - 12, h - 12, Alpha(Pal::kLine, 0.5f), Canvas::kThin);
        for (int i = 0; i < 4; ++i) c.Diamond(i & 1 ? x + w : x, i & 2 ? y + h : y, 7, Pal::kGold);
    }

    void DrawKeys(Canvas& c) {
        const Font& f = c.fonts->body;
        Box(c, 270, 130, 740, 480);
        c.Text(f, 640, 148, 28, m_KeyTitle, Pal::kText, Align::Center);
        c.Rect(330, 190, 620, 54, {0, 0, 0, 0.55f});
        c.Frame(330, 190, 620, 54, Alpha(Pal::kLine, 0.9f));
        const float end = c.Text(f, 348, 199, 34, m_Field.s, Pal::kGold);
        if (m_Field.n < m_FieldMax && (m_Age / 16) % 2 == 0) c.Rect(end + 2, 200, 2, 34, Pal::kSelect);
        Str<16> cnt; cnt.Num(m_Field.n).Ch('/').Num(m_FieldMax);
        c.Text(f, 938, 206, 20, cnt.s, Pal::kOff, Align::Right);
        auto key = [&](float x, float y, float w, bool on, const char* t, float size) {
            c.Rect(x, y, w, 46, {1, 1, 1, on ? 0.16f : 0.06f});
            if (on) {
                c.Glow(x, y, w, 46, 10, Alpha(Pal::kSelect, 0.2f + 0.15f * Pulse()));
                c.Frame(x, y, w, 46, Pal::kSelect);
            }
            c.Text(f, x + w * 0.5f, y + (46 - size) * 0.5f, size, t, on ? Pal::kSelect : Pal::kText, Align::Center);
        };
        for (int r = 0; r < 4; ++r)
            for (int k = 0; k < 10; ++k) {
                const char s[2] = {kKeys[m_Shift][r][k], '\0'};
                key(330 + 62.4f * static_cast<float>(k), 262 + 53.0f * static_cast<float>(r), 57, m_KeyRow == r && m_KeyCol == k, s, 30);
            }
        const char* act[4] = {m_Shift ? "abc" : "ABC", "Space", "Delete", "Done"};
        const float ax[4] = {330, 454.8f, 642, 829.2f}, aw[4] = {119.4f, 181.8f, 181.8f, 119.4f};
        for (int i = 0; i < 4; ++i) key(ax[i], 474, aw[i], m_KeyRow == 4 && Action() == i, act[i], 25);
        const H h[5] = {{Icon::B, "Delete"}, {Icon::X, "Shift"}, {Icon::Y, "Space"}, {Icon::Plus, "Done"}, {Icon::Minus, "Cancel"}};
        float w = 0;
        for (const H& e : h) w += c.HintWidth(e.i, e.t) + 26;
        float x = 640 - (w - 26) * 0.5f;
        for (const H& e : h) x = c.Hint(x, 552, e.i, e.t, Pal::kDim) + 26;
    }

    unsigned m_Age = 0, m_NoteLeft = 0, m_FieldMax = 0;
    unsigned m_Held[5] = {};
    int m_KeyRow = 0, m_KeyCol = 0;
    bool m_Shift = false, m_NoteWarn = false;
    KeyResult m_KeyResult = KeyResult::Typing;
    const char* m_KeyTitle = "";
    Sfx m_Sfx = Sfx::None;
    Pad m_Prev{};
    Str<64> m_Note;
    Str<24> m_Field;
};

}  // namespace WiiXLaunch::BotW::Rando::Ui
