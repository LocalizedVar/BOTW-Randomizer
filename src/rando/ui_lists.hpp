#pragma once
// What the menus opened while playing share: a list on the left, facts about
// the selected row on the right (debug_menu.hpp, hint_menu.hpp).
#include <cstdint>
#include "spoiler.hpp"
#include "ui_widgets.hpp"

namespace WiiXLaunch::BotW::Rando::Ui {

class Lists : public Widgets {
protected:
    // Text the menu's font can show.
    template <typename F> static Str<48> Plain(F write) {
        char buf[96];
        Spoiler::Text t(buf, sizeof(buf) - 1);
        write(t);
        const uint32_t n = t.Size() ? t.Size() : 0;
        Str<48> s;
        for (uint32_t i = 0; i < n; ++i) {
            const uint8_t ch = static_cast<uint8_t>(buf[i]);
            if (ch < 0x80) s.Ch(static_cast<char>(ch));
            else if (ch == 0xc3 && i + 1 < n && (static_cast<uint8_t>(buf[i + 1]) & 0xdc) == 0x88) { s.Ch(buf[i + 1] & 0x20 ? 'e' : 'E'); ++i; }
        }
        return s;
    }
    void Refuse(const char* why) { Note(why, true); Play(Sfx::Error); }

    template <typename T, typename Less> static void Sort(T* v, unsigned n, Less less) {     // stable enough for lists
        for (unsigned gap = n / 2; gap; gap /= 2)
            for (unsigned i = gap; i < n; ++i) {
                const T t = v[i];
                unsigned k = i;
                for (; k >= gap && less(t, v[k - gap]); k -= gap) v[k] = v[k - gap];
                v[k] = t;
            }
    }
    static char Low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
    static int Compare(const char* a, const char* b) {
        while (*a && Low(*a) == Low(*b)) { ++a; ++b; }
        return static_cast<int>(static_cast<uint8_t>(Low(*a))) - static_cast<int>(static_cast<uint8_t>(Low(*b)));
    }
    static bool Contains(const char* s, const char* part) {
        for (; ; ++s) {
            unsigned i = 0;
            while (part[i] && Low(s[i]) == Low(part[i])) ++i;
            if (!part[i]) return true;
            if (!*s) return false;
        }
    }

    static Str<16> Fixed(float v) {     // one decimal
        Str<16> s;
        const int64_t t = static_cast<int64_t>(v * 10.0f + (v < 0 ? -0.5f : 0.5f)), a = t < 0 ? -t : t;
        if (t < 0) s.Ch('-');
        return s.Num(a / 10).Ch('.').Num(a % 10);
    }
    static Str<48> Coordinates(const float* p) {
        Str<48> s;
        return s.Add("X ").Add(Fixed(p[0]).s).Add("   Y ").Add(Fixed(p[1]).s).Add("   Z ").Add(Fixed(p[2]).s);
    }

    void ListRow(Canvas& c, int i, bool on, const char* name, const char* right, bool usable = true) {
        const float y = kTop + kRowH * static_cast<float>(i);
        const Font& f = c.fonts->body;
        Row(c, 70, y, 620, on, true);
        c.TextFit(f, 92, y + 7, 27, 470, name, !usable ? Pal::kDim : on ? Pal::kSelect : Pal::kText);
        c.Text(f, 668, y + 9, 23, right, on ? Pal::kGold : Pal::kDim, Align::Right);
    }
    // The panel on the right; returns the y below the title.
    float Side(Canvas& c, const char* title) {
        Panel(c, 740, kTop, 470, 410);
        c.TextFit(c.fonts->body, 764, kTop + 16, 30, 422, title, Pal::kText);
        c.Rule(750, kTop + 54, 450, Pal::kLine);
        return kTop + 68;
    }
    float Fact(Canvas& c, float y, const char* label, const char* text) {
        c.Text(c.fonts->body, 764, y, 20, label, Pal::kDim);
        c.TextFit(c.fonts->body, 764, y + 21, 25, 422, text, Pal::kText);
        return y + 56;
    }
};

}  // namespace WiiXLaunch::BotW::Rando::Ui
