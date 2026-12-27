#pragma once
// The New Game settings menu: input in, sounds and triangles out.
//
// No game access here. rando/title_menu.hpp feeds it the controller, plays its
// sounds, reads and writes the preset files and acts on the result;
// tests drives the same code on a PC and renders it to images.
//
// Pages: Start, then one per settings section (settings.hpp). A new setting or
// section shows up here by itself. The list of presets opens from Start; a setting with
// flags opens a list of its own.
#include <cstdint>
#include "keywords.hpp"
#include "presets.hpp"
#include "settings.hpp"
#include "ui_widgets.hpp"

namespace Rando::Ui {

enum class Result : uint8_t { Open, Start, Back };

class Menu : public Widgets {
public:
    PresetList presets;
    Values edit = DefaultValues();
    Str<kSeedTextMax + 1> seed;

    void Open(uint64_t entropy) {
        if (!m_Opened) { m_Opened = true; edit = presets.hasLast ? presets.last : DefaultValues(); }
        if (!m_SeedTyped) RandomSeed(entropy);
        m_Tab = 0; m_Cur[0] = kRowStart; m_Popup = Popup::None; m_List = false; m_Flags = -1;
        ResetInput();
    }
    // What the host has to do on the SD card, once.
    PresetChange TakeChange() { const PresetChange c = m_Change; m_Change.kind = PresetChange::None; return c; }

    Result Tick(const Pad& now, uint64_t entropy) {
        NextFrame();
        const Pad p = Edges(now, m_Popup == Popup::Keyboard);
        m_Entropy = entropy;
        Result res = Result::Open;
        switch (m_Popup) {
            case Popup::Keyboard: {
                const KeyResult k = TickKeys(p);
                if (k == KeyResult::Done) FinishTyping();
                if (k == KeyResult::Cancel) m_Popup = Popup::None;
                break;
            }
            case Popup::Confirm: res = Confirm(p); break;
            case Popup::Code: if (p.a || p.b) { m_Popup = Popup::None; Play(Sfx::Cancel); } break;
            case Popup::None: if (m_List) PresetPage(p); else if (m_Flags >= 0) FlagsPage(p); else res = Main(p); break;
        }
        if (res == Result::Start) {
            presets.last = edit; presets.hasLast = true;
            Change(PresetChange::LastUsed, "");
            m_SeedTyped = false;
            Play(Sfx::Start);
        }
        return res;
    }

    void Draw(Canvas& c) {
        const float open = m_Age < 14 ? static_cast<float>(m_Age) / 14.0f : 1.0f;
        c.RectV(0, 0, 1280, 720, {0.01f, 0.03f, 0.04f, 0.80f * open}, {0.0f, 0.0f, 0.0f, 0.90f * open});
        const char* tabs[kTabs];
        for (unsigned i = 0; i < kTabs; ++i) tabs[i] = TabName(i);
        Header(c, "Randomizer", "HYRULE RANDOMIZER", tabs, kTabs, m_Tab);
        const unsigned t = m_Tab;
        if (m_List) DrawPresets(c);
        else if (m_Flags >= 0) DrawFlags(c);
        else if (t == 0) DrawStart(c);
        else DrawSection(c, t - 1);
        DrawFooter(c);
        if (m_Popup == Popup::Keyboard) DrawKeys(c);
        if (m_Popup == Popup::Confirm) DrawConfirm(c);
        if (m_Popup == Popup::Code) DrawCode(c);
    }

private:
    enum class Popup : uint8_t { None, Keyboard, Confirm, Code };
    enum class Typing : uint8_t { Seed, Save, Rename, Number, Import };
    enum class Ask : uint8_t { Start, Overwrite, Delete };
    static constexpr unsigned kTabs = kSectionCount + 1;
    static constexpr int kRowStart = 0, kRowSeed = 1, kRowReroll = 2, kRowSave = 3, kRowPresets = 4, kRowExport = 5, kRowImport = 6, kStartRows = 7;
    static_assert(kTabs <= kMaxTabs);

    // ---- input ------------------------------------------------------------

    void Change(PresetChange::Kind kind, const char* name, const char* before = "") {
        m_Change.kind = kind; m_Change.values = edit;
        auto copy = [](char (&to)[kFileNameMax + 1], const char* from) {
            unsigned i = 0;
            for (; i < kFileNameMax && from[i]; ++i) to[i] = from[i];
            to[i] = '\0';
        };
        copy(m_Change.name, name); copy(m_Change.before, before);
    }

    void RandomSeed(uint64_t entropy) {
        uint64_t v = Mix64(entropy ^ (static_cast<uint64_t>(m_Age) << 32) ^ ++m_Rolls * 0x9E3779B97F4A7C15ull);
        seed.Clear().Num(static_cast<int64_t>(100000000 + v % 900000000));
    }

    static int SectionRow(unsigned section, int row) {      // row -> setting index
        for (unsigned i = 0; i < kSettingCount; ++i)
            if (static_cast<unsigned>(kSettings[i].section) == section && row-- == 0) return static_cast<int>(i);
        return -1;
    }
    static int SectionRows(unsigned section) {
        int n = 0;
        for (const SettingInfo& s : kSettings) n += static_cast<unsigned>(s.section) == section;
        return n;
    }

    // The list of presets: built-ins, last used, the player's own.
    struct PresetRef { const char* name; const char* help; const Values* values; int user; };
    int PresetRows() const {
        unsigned nb; BuiltinPresets(nb);
        return static_cast<int>(nb + (presets.hasLast ? 1 : 0) + presets.count);
    }
    PresetRef PresetAt(int row) const {
        unsigned nb; const BuiltinPreset* b = BuiltinPresets(nb);
        int i = row;
        if (i < static_cast<int>(nb)) return {b[i].name, b[i].help, &b[i].values, -1};
        i -= static_cast<int>(nb);
        if (presets.hasLast && i-- == 0) return {"Last Used", "What you last started a game with.", &presets.last, -1};
        return {presets.items[i].name, "Your preset.", &presets.items[i].values, i};
    }
    static bool Same(const Values& a, const Values& b) {
        for (unsigned i = 0; i < kSettingCount; ++i)
            if (kSettings[i].section != Section::Hidden && Effective(a, i) != Effective(b, i)) return false;
        return true;
    }
    const char* CurrentPresetName() const {
        for (int i = PresetRows() - 1; i >= 0; --i) {        // the player's names first
            const PresetRef r = PresetAt(i);
            if (r.values != &presets.last && Same(*r.values, edit)) return r.name;
        }
        return "Custom";
    }

    bool Secret(unsigned i) const { return edit[Id::Mystery] && IsRolled(i); }
    int Rows() const {
        if (m_Tab == 0) return kStartRows;
        return SectionRows(m_Tab - 1);
    }

    Result Main(const Pad& p) {
        if (p.b) { Play(Sfx::Cancel); return Result::Back; }
        if (p.l || p.r) {
            m_Tab = (m_Tab + (p.r ? 1u : kTabs - 1u)) % kTabs;
            m_NoteLeft = 0;
            Play(Sfx::Page);
            return Result::Open;
        }
        if (p.plus) { AskFor(Ask::Start); return Result::Open; }
        int& cur = m_Cur[m_Tab];
        const int rows = Rows();
        MoveCursor(p, cur, m_Scroll[m_Tab], rows);

        if (m_Tab == 0) return StartPage(p, cur);
        SectionPage(p, SectionRow(m_Tab - 1, cur));
        return Result::Open;
    }

    Result StartPage(const Pad& p, int row) {
        if (!p.a) return Result::Open;
        if (row == kRowStart) return Result::Start;
        if (row == kRowSeed) { OpenKeyboard(Typing::Seed, seed.s, kSeedTextMax); }
        if (row == kRowReroll) { RandomSeed(m_Entropy); m_SeedTyped = false; Play(Sfx::Decide); }
        if (row == kRowSave) {
            if (presets.count >= kMaxPresets) { Note("No room left: delete a preset first", true); Play(Sfx::Error); }
            else OpenKeyboard(Typing::Save, "", kPresetNameMax);
        }
        if (row == kRowExport) { m_Popup = Popup::Code; m_NoteLeft = 0; Play(Sfx::Decide); }
        if (row == kRowImport) OpenKeyboard(Typing::Import, "", PresetCode::kMost);
        if (row == kRowPresets) {                           // starts on the one in use
            m_List = true; m_ListCur = m_ListTop = 0; m_NoteLeft = 0;
            for (int i = PresetRows() - 1; i >= 0; --i) {
                const PresetRef r = PresetAt(i);
                if (r.values != &presets.last && Same(*r.values, edit)) { m_ListCur = i; break; }
            }
            MoveCursor(Pad{}, m_ListCur, m_ListTop, PresetRows());
            Play(Sfx::Decide);
        }
        return Result::Open;
    }

    void SectionPage(const Pad& p, int i) {
        if (i < 0) return;
        const unsigned u = static_cast<unsigned>(i);
        const SettingInfo& s = kSettings[u];
        const int dir = (p.right || p.a) ? 1 : p.left ? -1 : 0;
        if (!dir && !p.y) return;
        if (!IsOpen(edit, u)) {
            Str<64> t;
            if (Secret(u)) t.Add("The seed chooses this one: turn \"Mystery\" off first");
            else if (u == static_cast<unsigned>(Id::Dlc)) t.Add("The DLC isn't installed");
            else t.Add(NeedsAll(u) ? "Pick all of \"" : "Change \"").Add(Info(Blocker(edit, u)).name).Add("\" first");
            Note(t.s, true); Play(Sfx::Error);
            return;
        }
        if (s.flags && !p.y) {                              // any number of them: a list to tick off
            m_Flags = i; m_ListCur = m_ListTop = 0; m_NoteLeft = 0;
            Play(Sfx::Decide);
            return;
        }
        if (!s.choices && p.a) { m_Target = i; OpenKeyboard(Typing::Number, "", 5); return; }
        int v = edit.v[u];
        if (p.y) v = s.def;
        else {
            const unsigned held = m_Held[p.right ? 3 : 2];      // a long way to go: faster the longer it is held
            v += dir * s.step * (s.choices || s.max - s.min < 100 || held < 60 ? 1 : held < 150 ? 10 : 50);
            if (s.choices) { if (v > Top(s)) v = s.min; if (v < s.min) v = Top(s); }
        }
        v = ClampValue(u, v);
        if (v == edit.v[u]) { if (!p.y) Play(Sfx::Error); return; }
        edit.v[u] = v;
        Play(Sfx::Cursor);
    }

    void FlagsPage(const Pad& p) {
        const unsigned u = static_cast<unsigned>(m_Flags);
        const SettingInfo& s = kSettings[u];
        if (p.b) { m_Flags = -1; m_NoteLeft = 0; Play(Sfx::Cancel); return; }
        MoveCursor(p, m_ListCur, m_ListTop, CountFlags(s.max));
        if (p.a) edit.v[u] ^= 1 << FlagAt(s, m_ListCur);
        else if (p.x) edit.v[u] = edit.v[u] == s.max ? 0 : s.max;
        else if (p.y) edit.v[u] = s.def;
        else return;
        Play(Sfx::Decide);
    }

    void PresetPage(const Pad& p) {
        if (p.b) { m_List = false; m_NoteLeft = 0; Play(Sfx::Cancel); return; }
        MoveCursor(p, m_ListCur, m_ListTop, PresetRows());
        const PresetRef r = PresetAt(m_ListCur);
        if (p.a) {
            edit = *r.values;
            m_List = false;
            Str<64> t; t.Add("Loaded ").Add(r.name);
            Note(t.s); Play(Sfx::Decide);
        } else if ((p.x || p.y) && r.user < 0) {
            Note("Built-in presets can't be changed", true); Play(Sfx::Error);
        } else if (p.x) {
            m_Target = r.user; OpenKeyboard(Typing::Rename, r.name, kPresetNameMax);
        } else if (p.y) {
            m_Target = r.user; AskFor(Ask::Delete);
        }
    }

    // ---- popups -----------------------------------------------------------

    void AskFor(Ask a) { m_Ask = a; m_AskYes = a == Ask::Start; m_Popup = Popup::Confirm; Play(Sfx::Decide); }

    Result Confirm(const Pad& p) {
        if (p.left || p.right || p.up || p.down) { m_AskYes = !m_AskYes; Play(Sfx::Cursor); }
        const bool no = p.b || (p.a && !m_AskYes);
        if (!no && !p.a) return Result::Open;
        m_Popup = Popup::None;
        if (no) { Play(Sfx::Cancel); return Result::Open; }
        Play(Sfx::Decide);
        if (m_Ask == Ask::Start) return Result::Start;
        if (m_Target < 0 || m_Target >= static_cast<int>(presets.count)) return Result::Open;
        if (m_Ask == Ask::Overwrite) {
            presets.items[m_Target].values = edit;
            Change(PresetChange::Save, presets.items[m_Target].name);
            Note("Preset saved");
        } else {
            Change(PresetChange::Delete, presets.items[m_Target].name);
            for (unsigned i = static_cast<unsigned>(m_Target); i + 1 < presets.count; ++i) presets.items[i] = presets.items[i + 1];
            --presets.count;
            Note("Preset deleted");
        }
        return Result::Open;
    }

    void OpenKeyboard(Typing t, const char* text, unsigned max) {
        m_Typing = t; m_Popup = Popup::Keyboard;
        if (t == Typing::Number) { OpenKeys(kSettings[m_Target].name, text, max, false, 0); return; }
        if (t == Typing::Import) { OpenKeys("Preset code", text, max, false, 0); return; }
        OpenKeys(t == Typing::Seed ? "Seed" : t == Typing::Save ? "Name this preset" : "Rename preset", text, max, t != Typing::Seed && !*text);
    }
    void FinishTyping() {
        if (!*Typed()) { Note("Type something first", true); Play(Sfx::Error); return; }
        if (m_Typing == Typing::Seed) {
            seed.Clear().Add(m_Field.s); m_SeedTyped = true;
            m_Popup = Popup::None; Play(Sfx::Decide);
            return;
        }
        if (m_Typing == Typing::Number) {
            int v = 0;
            for (const char* k = m_Field.s; *k; ++k) {
                if (*k < '0' || *k > '9') { Note("Type a whole number", true); Play(Sfx::Error); return; }
                v = v * 10 + (*k - '0');
            }
            const SettingInfo& s = kSettings[m_Target];
            edit.v[m_Target] = ClampValue(static_cast<unsigned>(m_Target), v);
            if (v != edit.v[m_Target]) { Str<64> t; t.Add("It goes from ").Num(s.min).Add(" to ").Num(s.max); Note(t.s, true); }
            m_Popup = Popup::None; Play(Sfx::Decide);
            return;
        }
        if (m_Typing == Typing::Import) {                   // a wrong code stays, to be put right
            const PresetCode::Read r = PresetCode::Decode(m_Field.s, edit);
            if (r != PresetCode::Read::Ok) {
                Note(r == PresetCode::Read::Newer ? "This code needs a newer version of the mod" : "That code isn't right: look for a typo", true);
                Play(Sfx::Error);
                return;
            }
            m_Popup = Popup::None;
            Note("Preset imported"); Play(Sfx::Decide);
            return;
        }
        if (!FileNameOk(m_Field.s)) { Note("A file can't have that name", true); Play(Sfx::Error); return; }
        unsigned nb; const BuiltinPreset* b = BuiltinPresets(nb);
        bool taken = SameName(m_Field.s, "Last Used");
        for (unsigned i = 0; i < nb; ++i) taken = taken || SameName(m_Field.s, b[i].name);
        const int same = FindPreset(presets, m_Field.s);
        if (m_Typing == Typing::Rename) taken = taken || (same >= 0 && same != m_Target);
        if (taken) { Note("That name is already used", true); Play(Sfx::Error); return; }
        m_Popup = Popup::None;
        if (m_Typing == Typing::Rename) {
            if (m_Target < 0 || m_Target >= static_cast<int>(presets.count)) return;
            if (!Eq(presets.items[m_Target].name, m_Field.s)) Change(PresetChange::Rename, m_Field.s, presets.items[m_Target].name);
            SetPresetName(presets.items[m_Target], m_Field.s);
            Note("Preset renamed");
        } else if (same >= 0) {
            m_Target = same; AskFor(Ask::Overwrite);
            return;
        } else {
            Preset& n = presets.items[presets.count++];
            SetPresetName(n, m_Field.s); n.values = edit;
            Change(PresetChange::Save, n.name);
            Note("Preset saved");
        }
        Play(Sfx::Decide);
    }

    // ---- drawing ----------------------------------------------------------

    static const char* TabName(unsigned t) {
        return t == 0 ? "Start" : kSections[t - 1].title;
    }

    void DrawSection(Canvas& c, unsigned section) {
        const Font& f = c.fonts->body;
        SectionTitle(c, kSections[section].help);
        // The words to compare, right under the section's title.
        const Phrase words = SectionKeywords(edit, section);
        const float w = c.Width(f, "Keywords", 21) + 16 + c.Width(f, words.s, 27);
        const float kx = 640 - w * 0.5f;
        c.Text(f, kx, 181, 21, "Keywords", Pal::kDim);
        c.Text(f, kx + w, 178, 27, words.s, Pal::kGold, Align::Right);

        const int rows = SectionRows(section), top = m_Scroll[m_Tab], cur = m_Cur[m_Tab] < rows ? m_Cur[m_Tab] : rows - 1;
        for (int r = top; r < rows && r < top + kVisible; ++r) {
            const unsigned i = static_cast<unsigned>(SectionRow(section, r));
            const bool on = r == cur, use = IsOpen(edit, i);
            const float y = kTop + kRowH * static_cast<float>(r - top);
            Row(c, 70, y, 680, on, use);
            const Color name = !use ? Pal::kOff : on ? Pal::kSelect : Pal::kText;
            c.TextFit(f, 92, y + 7, 27, 330, kSettings[i].name, name);
            const bool changed = use && edit.v[i] != kSettings[i].def;
            Str<24> t = ValueText(i, i == static_cast<unsigned>(Id::Dlc) && !use ? 0 : edit.v[i]);
            if (Secret(i)) t.Clear().Ch('?');
            c.TextFit(f, 595, y + 7, 26, 236, t.s, !use ? Pal::kOff : changed ? Pal::kGold : on ? Pal::kSelect : Pal::kText, Align::Center);
            if (on && use) {
                const float d = 2.5f * Pulse();
                if (!kSettings[i].flags) c.Sprite(kArrow, 456 - d, y + 9, 18, 24, Pal::kSelect, true);
                c.Sprite(kArrow, 716 + d, y + 9, 18, 24, Pal::kSelect);
            }
        }
        ScrollBar(c, 760, rows, top);
        if (cur >= 0) DrawHelp(c, static_cast<unsigned>(SectionRow(section, cur)));
    }

    void DrawHelp(Canvas& c, unsigned i) {
        const Font& f = c.fonts->body;
        const SettingInfo& s = kSettings[i];
        constexpr float x = 800, w = 410, in = x + 24, tw = w - 48;
        Panel(c, x, kTop, w, 410);
        c.TextFit(f, in, kTop + 16, 30, tw, s.name, Pal::kText);
        c.Rule(x + 10, kTop + 54, w - 20, Pal::kLine);
        float y = c.Wrapped(f, in, kTop + 66, 23, tw, 28, s.help, Pal::kText) + 12;
        if (!IsOpen(edit, i)) {
            const Id by = Blocker(edit, i);
            Str<96> t;
            if (Secret(i)) t.Add("The seed chooses. You will know once Ganon is defeated.");
            else if (i == static_cast<unsigned>(Id::Dlc)) t.Add("The DLC, version 3.0, isn't installed. The game is played without it.");
            else if (NeedsAll(i)) t.Add("Only counts if all of \"").Add(Info(by).name).Add("\" is picked.");
            else t.Add("Does nothing while \"").Add(Info(by).name).Add("\" is ").Add(ValueText(static_cast<unsigned>(by), Info(by).vanilla).s).Ch('.');
            c.Wrapped(f, in, y, 22, tw, 27, t.s, Pal::kWarn);
        } else if (s.flags) {
            c.Text(f, in, y, 24, edit.v[i] ? "Picked" : "Nothing picked", edit.v[i] ? Pal::kGold : Pal::kDim);
            Str<400> names;
            c.Wrapped(f, in, y + 31, 21, tw, 25, FlagNames(names, s, edit.v[i]).s, Pal::kDim);
        } else if (s.choices && s.choices[0].help[0]) {
            for (int v = 0; v <= Top(s); ++v) {
                const bool on = v == edit.v[i];
                c.Diamond(in + 5, y + 14, on ? 6.0f : 4.0f, on ? Pal::kGold : Pal::kOff);
                c.Text(f, in + 22, y, 24, s.choices[v].name, on ? Pal::kGold : Pal::kDim);
                y += 29;
                if (on) y = c.Wrapped(f, in + 22, y, 21, tw - 22, 25, s.choices[v].help, Pal::kDim) + 5;
            }
        }
        if (s.choices || !IsOpen(edit, i)) return;
        const float k = static_cast<float>(edit.v[i] - s.min) / static_cast<float>(s.max - s.min);
        c.Rect(in, y + 14, tw, 4, {1, 1, 1, 0.18f});
        c.Rect(in, y + 14, tw * k, 4, Pal::kGold);
        c.Diamond(in + tw * k, y + 16, 9, Pal::kSelect);
    }

    void KeywordTable(Canvas& c, float x, float y, float w, const Values& v) {
        const Font& f = c.fonts->body;
        const float col = w * 0.5f;
        for (unsigned s = 0; s < kSectionCount; ++s) {
            const float cx = s % 2 ? x + col + 8 : x, cy = y + 72 * static_cast<float>(s / 2);
            c.Text(f, cx, cy, 20, kSections[s].title, Pal::kDim);
            c.TextFit(f, cx, cy + 22, 23, col - 8, SectionKeywords(v, s).s, Pal::kText);
        }
    }

    void DrawStart(Canvas& c) {
        const Font& f = c.fonts->body;
        const char* names[kStartRows] = {"Start Game", "Seed", "New Random Seed", "New Preset", "Select Preset", "Export Preset", "Import Preset"};
        for (int r = 0; r < kStartRows; ++r) {
            const bool on = m_Cur[0] == r;
            const float y = kTop + (r ? 34 : 0) + kRowH * static_cast<float>(r);
            if (r == kRowStart) {
                Row(c, 70, y, 560, on, true);
                c.Text(c.fonts->title, 350, y + 1, 42, names[r], on ? Pal::kSelect : Pal::kGold, Align::Center);
                continue;
            }
            Row(c, 70, y, 560, on, true);
            c.Text(f, 92, y + 7, 27, names[r], on ? Pal::kSelect : Pal::kText);
            if (r == kRowPresets) c.TextFit(f, 608, y + 7, 27, 300, CurrentPresetName(), Pal::kGold, Align::Right);
            if (r == kRowSeed) c.Text(f, 608, y + 7, 27, seed.s, Pal::kGold, Align::Right);
        }
        const char* help[kStartRows] = {
            "",
            "Decides where everything goes. Letters work, too.",
            "Rolls a new number.",
            "Saves the current settings under a name.",
            "Load, rename or delete a preset.",
            "Shows the current settings as a code. Whoever types it in plays with the same settings.",
            "Type in the code of somebody else's preset.",
        };
        c.Wrapped(f, 80, kTop + 34 + kRowH * kStartRows + 18, 23, 540, 28, help[m_Cur[0]], Pal::kDim);

        Panel(c, 680, kTop, 530, 410);
        c.Text(f, 704, kTop + 14, 21, "Race Code", Pal::kDim);
        c.TextFit(f, 704, kTop + 38, 34, 482, RaceCode(edit, SeedFromText(seed.s)).s, Pal::kGold);
        c.Rule(690, kTop + 90, 510, Pal::kLine);
        KeywordTable(c, 704, kTop + 110, 482, edit);
    }

    void DrawFlags(Canvas& c) {
        const Font& f = c.fonts->body;
        const unsigned u = static_cast<unsigned>(m_Flags);
        const SettingInfo& s = kSettings[u];
        const int rows = CountFlags(s.max), top = m_ListTop, cur = m_ListCur < rows ? m_ListCur : rows - 1;
        for (int r = top; r < rows && r < top + kVisible; ++r) {
            const int bit = FlagAt(s, r);
            const bool on = r == cur, picked = (edit.v[u] >> bit & 1) != 0;
            const float y = kTop + kRowH * static_cast<float>(r - top);
            Row(c, 70, y, 560, on, true);
            c.Frame(94, y + 11, 20, 20, picked ? Pal::kGold : on ? Pal::kSelect : Pal::kDim);
            if (picked) c.Rect(99, y + 16, 10, 10, Pal::kGold);
            c.TextFit(f, 130, y + 7, 27, 380, s.choices[bit].name, on ? Pal::kSelect : picked ? Pal::kText : Pal::kDim);
        }
        ScrollBar(c, 640, rows, top);
        Panel(c, 680, kTop, 530, 410);
        c.TextFit(f, 704, kTop + 16, 30, 340, s.name, Pal::kText);
        c.Text(f, 1186, kTop + 19, 25, ValueText(u, edit.v[u]).s, Pal::kGold, Align::Right);
        c.Rule(690, kTop + 54, 510, Pal::kLine);
        const float y = c.Wrapped(f, 704, kTop + 66, 23, 482, 28, s.help, Pal::kDim) + 18;
        const Choice& at = s.choices[FlagAt(s, cur)];
        c.Text(f, 704, y, 26, at.name, Pal::kSelect);
        c.Wrapped(f, 704, y + 34, 23, 482, 28, at.help, Pal::kText);
    }

    void DrawPresets(Canvas& c) {
        const Font& f = c.fonts->body;
        SectionTitle(c, "Presets");
        const int rows = PresetRows(), top = m_ListTop, cur = m_ListCur < rows ? m_ListCur : rows - 1;
        for (int r = top; r < rows && r < top + kVisible; ++r) {
            const PresetRef p = PresetAt(r);
            const bool on = r == cur;
            const float y = kTop + kRowH * static_cast<float>(r - top);
            Row(c, 70, y, 560, on, true);
            c.TextFit(f, 92, y + 7, 27, 400, p.name, on ? Pal::kSelect : Pal::kText);
            if (Same(*p.values, edit)) c.Text(f, 608, y + 9, 22, "In Use", Pal::kBlue, Align::Right);
            else if (p.user < 0) c.Text(f, 608, y + 9, 22, "Built-in", Pal::kOff, Align::Right);
        }
        ScrollBar(c, 640, rows, top);
        const PresetRef p = PresetAt(cur);
        Panel(c, 680, kTop, 530, 410);
        c.TextFit(f, 704, kTop + 16, 30, 482, p.name, Pal::kText);
        c.Rule(690, kTop + 54, 510, Pal::kLine);
        const float y = c.Wrapped(f, 704, kTop + 66, 23, 482, 28, p.help, Pal::kDim) + 14;
        c.Text(f, 704, y, 21, "Keywords", Pal::kGold);
        KeywordTable(c, 704, y + 30, 482, *p.values);
    }

    void DrawFooter(Canvas& c) {
        H h[5] = {}; int n = 0;
        if (m_Popup != Popup::None) { Footer(c, h, 0); return; }
        if (m_List) {
            h[n++] = {Icon::A, "Load"};
            if (PresetAt(m_ListCur < PresetRows() ? m_ListCur : PresetRows() - 1).user >= 0) { h[n++] = {Icon::X, "Rename"}; h[n++] = {Icon::Y, "Delete"}; }
            h[n++] = {Icon::B, "Back"};
            Footer(c, h, n);
            return;
        }
        if (m_Flags >= 0) {
            const SettingInfo& s = kSettings[m_Flags];
            h[n++] = {Icon::A, "Pick"};
            h[n++] = {Icon::X, edit.v[m_Flags] == s.max ? "None" : "All"};
            h[n++] = {Icon::Y, "Default"};
            h[n++] = {Icon::B, "Back"};
            Footer(c, h, n);
            return;
        }
        if (m_Tab == 0) h[n++] = {Icon::A, "Select"};
        else {
            const int row = SectionRow(m_Tab - 1, m_Cur[m_Tab]);
            if (row >= 0 && !kSettings[row].choices) h[n++] = {Icon::A, "Type"};
            if (row >= 0 && kSettings[row].flags) h[n++] = {Icon::A, "Open List"};
            else h[n++] = {Icon::LeftRight, "Change"};
            h[n++] = {Icon::Y, "Default"};
        }
        h[n++] = {Icon::Plus, "Start Game"};
        h[n++] = {Icon::B, "Back"};
        Footer(c, h, n);
    }

    void DrawCode(Canvas& c) {
        const Font& f = c.fonts->body;
        Box(c, 200, 210, 880, 300);
        c.Text(c.fonts->title, 640, 232, 46, "Preset Code", Pal::kText, Align::Center);
        c.TextFit(f, 640, 306, 36, 820, PresetCode::Write(edit).s, Pal::kGold, Align::Center);
        c.Text(f, 640, 366, 23, "To play with these settings: Import Preset, and type this in.", Pal::kText, Align::Center);
        c.Text(f, 640, 396, 21, "The seed isn't part of it. In the file of a saved preset is its code, too.", Pal::kDim, Align::Center);
        Row(c, 510, 446, 260, true, true);
        c.Text(f, 640, 453, 27, "Go Back", Pal::kSelect, Align::Center);
    }

    void DrawConfirm(Canvas& c) {
        const Font& f = c.fonts->body;
        Box(c, 300, 210, 680, 300);
        const bool named = m_Target >= 0 && m_Target < static_cast<int>(presets.count);
        const char* name = named ? presets.items[m_Target].name : "";
        const char* yes = "Start Game";
        if (m_Ask == Ask::Start) {
            c.Text(c.fonts->title, 640, 232, 46, "Ready", Pal::kText, Align::Center);
            c.TextFit(f, 640, 294, 34, 620, RaceCode(edit, SeedFromText(seed.s)).s, Pal::kGold, Align::Center);
            Str<48> t; t.Add("Seed ").Add(seed.s);
            c.Text(f, 640, 338, 25, t.s, Pal::kText, Align::Center);
        } else {
            const bool del = m_Ask == Ask::Delete;
            yes = del ? "Delete" : "Overwrite";
            c.Text(f, 640, 254, 30, del ? "Delete this preset?" : "Replace this preset?", Pal::kText, Align::Center);
            c.TextFit(f, 640, 308, 32, 620, name, Pal::kGold, Align::Center);
        }
        for (int i = 0; i < 2; ++i) {
            const bool on = m_AskYes == (i == 0);
            const float x = i ? 660.0f : 360.0f;
            Row(c, x, 432, 260, on, true);
            c.Text(f, x + 130, 439, 27, i ? "Go Back" : yes, on ? Pal::kSelect : Pal::kText, Align::Center);
        }
    }

    unsigned m_Tab = 0, m_Rolls = 0;
    int m_Cur[kTabs] = {}, m_Scroll[kTabs] = {};
    int m_Target = -1;
    bool m_List = false;           // the list of presets, over the Start page
    int m_Flags = -1;              // the setting whose list is open, over its section
    int m_ListCur = 0, m_ListTop = 0;
    bool m_Opened = false, m_SeedTyped = false, m_AskYes = false;
    Popup m_Popup = Popup::None;
    Typing m_Typing = Typing::Seed;
    Ask m_Ask = Ask::Start;
    uint64_t m_Entropy = 0;
    PresetChange m_Change;
};

// A short message over the running game (which run was loaded, or a warning).
inline void DrawToast(Canvas& c, const char* title, const char* line, float alpha, bool warn) {
    const Font& f = c.fonts->body;
    const float a = c.Width(f, title, 26), b = c.Width(f, line, 21), w = (a > b ? a : b) + 56;
    c.RectH(30, 40, w, 76, {0, 0, 0, 0.72f * alpha}, {0, 0, 0, 0.45f * alpha});
    c.Rect(30, 40, 3, 76, Alpha(warn ? Pal::kWarn : Pal::kGold, alpha));
    c.Text(f, 52, 48, 26, title, Alpha(warn ? Pal::kWarn : Pal::kSelect, alpha));
    c.Text(f, 52, 81, 21, line, Alpha(Pal::kText, alpha));
}

}  // namespace Rando::Ui
