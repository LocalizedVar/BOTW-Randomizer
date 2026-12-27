#pragma once
// The panel in the top right corner (section On-Screen Tracker): the time, and what the
// Divine Beasts, the Great Plateau and Ganon still take.
//
// What a Divine Beast takes is written down here by hand, unlike needs_table.hpp, which is on
// the safe side and would light up a dozen icons for each. It never decides where anything is.
// Only abilities that are items in this run are shown. With shuffled entrances a beast is
// reached through another gate, so its row has what THAT way takes; a shrine only a quest or a
// trial opens could take anything and gets a question mark.
//
// No game access here; tracker_host.hpp has it.
#include <cstdint>
#include "entrances.hpp"
#include "icons.hpp"
#include "needs_table.hpp"
#include "run_clock.hpp"
#include "run_state.hpp"
#include "ui_widgets.hpp"
#include "watermark.hpp"
#include "win.hpp"

namespace Rando::Tracker {

inline bool AnyRows(const Values& v) { return v[Id::BeastTracker] || v[Id::PlateauTracker] || v[Id::GanonTracker]; }
inline bool Any(const Values& v) { return v[Id::Timer] || AnyRows(v); }

// What Link has, as the game says.
struct State {
    uint32_t missing;            // abilities that are items in this run and not found yet, a bit each
    uint8_t beasts, champions;   // cleared; their abilities (a bit each, as beasts are ordered)
    uint8_t runes, shrines;      // Bombs, Magnesis, Stasis, Cryonis; the four of EntranceTable::kPlateau
    bool glider;
    Win::Progress win;
};

struct Need { Icons::Pic pic; bool have; };
struct Needs {
    Need list[12];
    unsigned count = 0;
    bool unsure = false;         // and maybe more
    bool Met() const { for (unsigned i = 0; i < count; ++i) if (!list[i].have) return false; return true; }
    void Add(Icons::Pic pic, bool have) {
        for (unsigned i = 0; i < count; ++i) if (list[i].pic == pic) return;
        if (count < 12) list[count++] = {pic, have};
    }
};

inline constexpr uint32_t kFight = Bit(Ability::Weapon) | Bit(Ability::Bow);
inline constexpr uint32_t kWarmth = Bit(Ability::Armor) | Bit(Ability::Eat);     // against heat, too: elixirs

// One of `any` is needed. If one of them isn't an item in this run, Link can already.
inline void AddAny(Needs& n, const Run& r, const State& s, uint32_t any) {
    int show = -1;
    bool have = false;
    for (unsigned a = 0; a < kAbilityCount; ++a) {
        if (!(any >> a & 1)) continue;
        if (!IsAbilityIn(r.values[Id::LinkAbilities], static_cast<Ability>(a), r.logic)) return;
        // One he has; of two alike the weapon before the bow, armor before food.
        const bool has = !(s.missing >> a & 1), first = a == static_cast<unsigned>(Ability::Weapon) || a == static_cast<unsigned>(Ability::Armor);
        if (show < 0 || (has && !have) || (has == have && first)) { show = static_cast<int>(a); have = has; }
    }
    if (show >= 0) n.Add(static_cast<Icons::Pic>(show), have);
}

// What the way to each Divine Beast takes: its quest, until it can be entered.
inline constexpr uint32_t kQuest[kBeastCount][5] = {
    {Bit(Ability::Talk), Bit(Ability::Bow), kWarmth, 0, 0},    // Medoh: Teba, his targets and the cannons, the cold up there
    {Bit(Ability::Talk), Bit(Ability::Ride), Bit(Ability::Bow), Bit(Ability::Swim),
     Bit(Ability::Armor)},                                              // Ruta: on Sidon's back, shock arrows, up its waterfalls in Zora armor
    {Bit(Ability::Talk), Bit(Ability::Whistle), kWarmth, kFight, 0},    // Rudania: Yunobo goes and stops by whistle, the heat, monsters at the bridge
    {Bit(Ability::Talk), Bit(Ability::Armor), Bit(Ability::Ride), Bit(Ability::Shield),
     Bit(Ability::Bow)},    // Naboris: dressed for Gerudo Town, on a sand seal with a shield, bomb arrows
};

inline constexpr uint32_t kAnything = 0xdfb18;           // gen_needs.py's QUEST

inline Needs BeastNeeds(const Run& r, const State& s, const Entrances::Map& doors, unsigned beast) {
    Needs n;
    const unsigned gate = doors.Out(kMonkCount + beast, s.beasts & ~(1u << beast));
    if (Entrances::IsBeast(gate)) {
        for (uint32_t any : kQuest[gate - kMonkCount]) if (any) AddAny(n, r, s, any);
    } else {
        const uint32_t way = NeedsTable::kGate[gate];
        if (way & Bit(Ability::Armor)) AddAny(n, r, s, kWarmth);
        if ((way & kAnything) == kAnything) {
            n.unsure = true;
        } else {                                         // enemies near it are left out: he can run
            if (way & Bit(Ability::Swim)) AddAny(n, r, s, Bit(Ability::Swim));
            if (way & Bit(Ability::Throw)) AddAny(n, r, s, Bit(Ability::Throw));
            if ((way & kFight) == kFight) AddAny(n, r, s, kFight);      // ice or thorns to burn
        }
    }
    AddAny(n, r, s, kFight);                             // what waits inside
    return n;
}

inline Needs PlateauNeeds(const Run& r, const State& s) {
    Needs n;
    for (Ability a : {Ability::Climb, Ability::Talk, Ability::Eat}) AddAny(n, r, s, Bit(a));
    AddAny(n, r, s, kFight);
    for (unsigned i = 0; i < 4; ++i) n.Add(static_cast<Icons::Pic>(Icons::kBombs + i), s.runes >> i & 1);
    n.Add(Icons::kGlider, s.glider);
    return n;
}
// The last fight: what hurts Calamity Ganon, and the Bow of Light after him.
inline Needs GanonNeeds(const Run& r, const State& s) {
    Needs n;
    AddAny(n, r, s, Bit(Ability::Weapon));
    AddAny(n, r, s, Bit(Ability::Bow));
    return n;
}

// ---- drawing --------------------------------------------------------------

inline constexpr float kRight = 1268, kTop = 12, kWidth = 268;

class Panel {
public:
    // In the game's menus and loading screens: only the time, next to the version (watermark.hpp).
    // Up there it would be on top of the rupees and the map's buttons.
    static void DrawSmall(Ui::Canvas& c, const Run& r, uint32_t ms, bool done) {
        if (!r.values[Id::Timer]) return;
        constexpr float kBottomRow = 699, kText = 16;
        const float right = 1270 - c.Width(c.fonts->body, Watermark::Label().s, kText) - 18;
        const Str<16> t = ClockText(ms);
        Digits(c, right + 1, kBottomRow + 1, kText, t.s, {0, 0, 0, 0.7f});
        Digits(c, right, kBottomRow, kText, t.s, done ? Ui::Pal::kGold : Ui::Color{1, 1, 1, 0.85f});
    }
    // `has` says which pictures are there: bool(pic). `rows`: the lists, too, not only the time.
    template <class Has>
    float Draw(Ui::Canvas& c, const Run& r, const State& s, const Entrances::Map& doors, uint32_t ms, bool done, bool rows, Has&& has) {
        using namespace Ui;
        const Values& v = r.values;
        rows = rows && AnyRows(v);
        if (!v[Id::Timer] && !rows) return 0;
        const float x = kRight - kWidth, in = x + 14, right = kRight - 14;
        const Font& f = c.fonts->body;

        // Measured first, as the frame goes under everything.
        const Needs plateau = PlateauNeeds(r, s), ganon = GanonNeeds(r, s);
        const bool plateauDone = plateau.Met() && s.shrines == 15;
        unsigned conditions = 0;
        for (unsigned i = 0; i < Win::kConditions; ++i) conditions += Win::Needs(v, i);
        float h = 12;
        if (v[Id::Timer]) h += 32;
        if (rows && v[Id::BeastTracker]) h += kHead + kBeastCount * kRow;
        if (rows && v[Id::PlateauTracker]) h += kHead + (plateauDone ? 0 : (2 + (plateau.count - 1) / kAcross) * kRow);
        if (rows && v[Id::GanonTracker])
            h += kHead + (ganon.count ? kRow : 0) + static_cast<float>(conditions) * kRow + (ganon.count || conditions ? 0 : kLine);
        c.RectV(x, kTop, kWidth, h, {0.03f, 0.05f, 0.07f, 0.66f}, {0.02f, 0.03f, 0.05f, 0.66f});
        c.Frame(x, kTop, kWidth, h, Alpha(Pal::kGold, 0.60f), Canvas::kThin);

        float y = kTop + 6;
        if (v[Id::Timer]) {
            c.Text(f, in, y + 5, 21, done ? "Final" : "Time", done ? Pal::kGold : Pal::kDim);
            Digits(c, right, y, 29, ClockText(ms).s, done ? Pal::kGold : Pal::kText);
            y += 32;
        }
        if (rows && v[Id::BeastTracker]) {
            static constexpr const char* kNames[kBeastCount] = {"Medoh", "Ruta", "Rudania", "Naboris"};
            Heading(c, in, right, y, "Divine Beast Requirements", "");
            for (unsigned b = 0; b < kBeastCount; ++b, y += kRow) {
                const bool cleared = s.beasts >> b & 1;
                Picture(c, static_cast<Icons::Pic>(Icons::kBeast0 + b), in - 2, y, kIcon + 2, kTints[b], has);
                c.Text(f, in + 30, y + 3, 20, kNames[b], kTints[b]);
                if (cleared) { c.Text(f, right, y + 3, 20, "Cleared", Pal::kGold, Align::Right); continue; }
                const Needs n = BeastNeeds(r, s, doors, b);
                if (!n.count && !n.unsure) { c.Text(f, right, y + 3, 20, "Open", Pal::kText, Align::Right); continue; }
                const float step = n.count + n.unsure > 5 ? 136.0f / static_cast<float>(n.count + n.unsure) : kIcon + 1;
                float at = right - step * static_cast<float>(n.count + n.unsure);
                for (unsigned i = 0; i < n.count; ++i, at += step) Item(c, n.list[i], at, y, has);
                if (n.unsure) c.Text(f, at + step * 0.5f, y + 1, 23, "?", Pal::kGold, Align::Center);
            }
        }
        if (rows && v[Id::PlateauTracker]) {
            Heading(c, in, right, y, "Great Plateau Requirements", plateauDone ? "Done" : "");
            if (!plateauDone) {
                for (unsigned i = 0; i < plateau.count; ++i) {
                    Item(c, plateau.list[i], in + static_cast<float>(i % kAcross) * (right - in - kIcon) / (kAcross - 1), y, has);
                    if (i % kAcross == kAcross - 1 || i + 1 == plateau.count) y += kRow;
                }
                Picture(c, Icons::kOrb, in, y, kIcon, s.shrines == 15 ? Pal::kGold : kLit, has);
                Count(c, in + kIcon + 8, right, y, "Shrines", CountFlags(s.shrines), 4);
            }
        }
        if (rows && v[Id::GanonTracker]) {
            const bool open = Win::Met(v, s.win);
            Heading(c, in, right, y, "Ganon Requirements", conditions && open ? "Open" : "");
            if (ganon.count) {
                for (unsigned i = 0; i < ganon.count; ++i) Item(c, ganon.list[i], in + static_cast<float>(i) * (kIcon + 4), y, has);
                y += kRow;
            }
            for (unsigned i = 0; i < Win::kConditions; ++i) {
                if (!Win::Needs(v, i)) continue;
                const bool each = i < 2;                 // a picture for each beast and each Champion's ability
                for (unsigned b = 0; each && b < kBeastCount; ++b) {
                    const bool have = (i ? s.champions : s.beasts) >> b & 1;
                    Picture(c, static_cast<Icons::Pic>((i ? Icons::kSoul0 : Icons::kBeast0) + b), in + static_cast<float>(b) * (kIcon + 4), y, kIcon,
                            !have ? kDark
                            : i   ? kLit
                                  : kTints[b],
                            has);
                }
                if (!each) Picture(c, i == 2 ? Icons::kCamera : Icons::kSword, in, y, kIcon, i == 3 && !s.win.have[i] ? kDark : kLit, has);
                Count(c, in + kIcon + 8, right, y, each ? "" : Win::kList[i].name, s.win.have[i], Win::kList[i].need);
            }
            if (!ganon.count && !conditions) { c.Text(f, in, y + 1, 19, "None", Pal::kDim); y += kLine; }
        }
        return h;
    }

private:
    static constexpr Ui::Color kLit{1, 1, 1, 1}, kDark{0.44f, 0.46f, 0.50f, 0.80f};
    static constexpr Ui::Color kTints[kBeastCount] = {{0.62f, 0.93f, 0.62f, 1}, {0.50f, 0.78f, 1.0f, 1}, {1.0f, 0.56f, 0.42f, 1}, {1.0f, 0.86f, 0.45f, 1}};
    static constexpr float kIcon = 26, kRow = 30, kHead = 27, kLine = 24;
    static constexpr unsigned kAcross = 9;

    // Every digit as wide as the widest, or the numbers would jitter.
    static void Digits(Ui::Canvas& c, float right, float y, float size, const char* s, Ui::Color col) {
        const Ui::Font& f = c.fonts->body;
        float wide = 0;
        for (char d = '0'; d <= '9'; ++d) { const char t[2] = {d, 0}; const float w = c.Width(f, t, size); wide = w > wide ? w : wide; }
        for (int i = static_cast<int>(Len(s)) - 1; i >= 0; --i) {
            const char t[2] = {s[i], 0};
            const float w = s[i] >= '0' && s[i] <= '9' ? wide : c.Width(f, t, size);
            right -= w;
            c.Text(f, right + w * 0.5f, y, size, t, col, Ui::Align::Center);
        }
    }
    static void Heading(Ui::Canvas& c, float in, float right, float& y, const char* title, const char* state) {
        c.Rule(in - 8, y + 2, right - in + 16, Ui::Alpha(Ui::Pal::kGold, 0.40f));
        c.TextFit(c.fonts->body, in, y + 6, 18, *state ? 184 : right - in, title, Ui::Pal::kGold);
        if (*state) c.Text(c.fonts->body, right, y + 6, 18, state, Ui::Pal::kSelect, Ui::Align::Right);
        y += kHead;
    }
    static void Count(Ui::Canvas& c, float in, float right, float& y, const char* name, int have, int need) {
        const Ui::Color col = have >= need ? Ui::Pal::kGold : Ui::Pal::kText;
        Str<16> t;
        t.Num(have).Add(" / ").Num(need);
        c.Text(c.fonts->body, in, y + 3, 19, name, col);
        c.Text(c.fonts->body, right, y + 3, 19, t.s, col, Ui::Align::Right);
        y += kRow;
    }
    template <class Has>
    static void Picture(Ui::Canvas& c, Icons::Pic pic, float x, float y, float size, Ui::Color col, Has&& has) {
        if (has(pic)) c.Sprite(Icons::Place(pic), x, y, size, size, col);
        else c.Diamond(x + size * 0.5f, y + size * 0.5f, size * 0.32f, col);
    }
    template <class Has>
    static void Item(Ui::Canvas& c, const Need& n, float x, float y, Has&& has) {
        if (n.have) c.Glow(x + 4, y + 4, kIcon - 8, kIcon - 8, 8, Ui::Alpha(Ui::Pal::kGold, 0.22f));
        Picture(c, n.pic, x, y, kIcon, n.have ? kLit : kDark, has);
    }
};

}  // namespace Rando::Tracker
