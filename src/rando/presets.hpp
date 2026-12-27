#pragma once
// Named setting presets. Each is a text file of its own on the SD card, called like the preset,
// so sharing one is sending a file:
//
//   BOTW Randomizer/Presets/My Race.txt
//     chests=1
//     enemy_spawns=4
//
// The first line of a file is a comment with the same preset as a code (preset_code.hpp): from there it can be copied.
//
// What the player last started a game with is in a file of the same kind, kLastUsedPath.
//
// A setting missing from a file gets its vanilla value; an unknown key is ignored, and one from
// an older version translated (SettingsReader). Values are clamped. The seed is not part of it.
//
// Up to 1.1.1 all of them were blocks of one file (ReadOldPresets). It is taken apart once.
//
// PresetFiles does the reading and writing, with whatever `Disk` it is given: the SD card
// (title_menu.hpp) or a make-believe one (tests/data_test.cpp).
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include "common.hpp"
#include "preset_code.hpp"
#include "settings.hpp"

namespace Rando {

inline constexpr unsigned kPresetNameMax = 20;       // to type here
inline constexpr unsigned kFileNameMax = 60;         // of a file somebody else made
inline constexpr unsigned kMaxPresets = 64;
inline constexpr unsigned kPresetFileMax = 4 * 1024, kOldPresetFileMax = 32 * 1024;
// Everything the player gets to see on the SD card is in here.
inline constexpr const char* kFolder = "sd:/BOTW Randomizer";
inline constexpr const char* kSpoilerFolder = "sd:/BOTW Randomizer/Spoiler Logs";
inline constexpr const char* kPresetFolder = "sd:/BOTW Randomizer/Presets";
inline constexpr const char* kLastUsedPath = "sd:/BOTW Randomizer/last used.txt";
inline constexpr const char* kOldPresetPath = "sd:/BOTW Randomizer/presets.txt";
inline constexpr const char* kOldLastUsedName = "*last used*";

struct Preset { char name[kFileNameMax + 1]; Values values; };

struct PresetList {
    Preset items[kMaxPresets];
    unsigned count = 0;
    bool hasLast = false;
    Values last;
};

struct BuiltinPreset { const char* name; const char* help; Values values; };
inline const BuiltinPreset* BuiltinPresets(unsigned& count) {
    static BuiltinPreset s[4] = {
        {"Standard", "The recommended way to play.", DefaultValues()},
        {"Chaos", "Every chest and reward rolls its own item.", DefaultValues()},
        {"Mystery", "The seed chooses the settings, and nobody knows them until Ganon is defeated.", DefaultValues()},
        {"Vanilla", "The original game, with nothing changed.", VanillaValues()},
    };
    s[1].values[Id::Chests] = Val::ChestsRandom;
    s[2].values[Id::Mystery] = 1;
    count = 4;
    return s;
}

// ---- names -----------------------------------------------------------------

// An SD card doesn't tell "Race" from "race".
inline bool SameName(const char* a, const char* b) { return CompareNames(a, b) == 0; }
inline bool FileChar(char c) {
    for (const char* p = "\\/:*?\"<>|"; *p; ++p) if (c == *p) return false;
    return static_cast<uint8_t>(c) >= 0x20 && c != 0x7f;
}
// Can a file be called that, on the SD card and on a PC?
inline bool FileNameOk(const char* name) {
    const unsigned n = Len(name);
    if (!n || n > kFileNameMax || name[0] == ' ' || name[0] == '.' || name[n - 1] == ' ' || name[n - 1] == '.') return false;
    for (const char* p = name; *p; ++p) if (!FileChar(*p)) return false;
    Str<8> first;                                    // names of devices on Windows, with any ending
    for (const char* p = name; *p && *p != '.'; ++p) first.Ch(Lower(*p));
    for (const char* d : {"con", "prn", "aux", "nul"}) if (Eq(first.s, d)) return false;
    return !((StartsWith(first.s, "com") || StartsWith(first.s, "lpt")) && first.n == 4 && first.s[3] >= '0' && first.s[3] <= '9');
}

inline void SetPresetName(Preset& p, const char* name) {
    unsigned i = 0;
    for (; i < kFileNameMax && name[i]; ++i) p.name[i] = name[i];
    p.name[i] = '\0';
}

inline int FindPreset(const PresetList& l, const char* name) {
    for (unsigned i = 0; i < l.count; ++i) if (SameName(l.items[i].name, name)) return static_cast<int>(i);
    return -1;
}

// ---- texts -----------------------------------------------------------------

namespace impl {
// "key=value" for `read`; anything else is left alone.
inline void ReadSetting(SettingsReader& read, const char* b, const char* e) {
    Str<32> key;
    while (b < e && *b != '=' && *b != ' ') key.Ch(*b++);
    while (b < e && (*b == '=' || *b == ' ')) ++b;
    const bool neg = b < e && *b == '-';
    if (neg) ++b;
    int32_t v = 0; bool any = false;
    while (b < e && *b >= '0' && *b <= '9' && v < 100000000) { v = v * 10 + (*b++ - '0'); any = true; }
    if (any) read.Put(Fnv32(key.s), neg ? -v : v);
}
// Every line that says something, without the blanks around it.
template <typename F> void EachLine(const char* text, unsigned size, F&& f) {
    unsigned i = size >= 3 && text[0] == '\xEF' && text[1] == '\xBB' && text[2] == '\xBF' ? 3 : 0;       // the byte order mark of some editors
    while (i < size && text[i]) {
        unsigned b = i;
        while (i < size && text[i] && text[i] != '\n') ++i;
        unsigned e = i;
        if (i < size && text[i] == '\n') ++i;
        while (e > b && (text[e - 1] == '\r' || text[e - 1] == ' ')) --e;
        while (b < e && text[b] == ' ') ++b;
        if (b != e && text[b] != '#') f(text + b, text + e);
    }
}
}  // namespace impl

inline Values ReadPreset(const char* text, unsigned size) {
    SettingsReader read;
    impl::EachLine(text, size, [&](const char* b, const char* e) { impl::ReadSetting(read, b, e); });
    Values v = read.Done();
    Retire(v);
    return v;
}

// Returns the size, 0 if it doesn't fit.
inline unsigned WritePreset(const Values& v, char* out, unsigned cap) {
    unsigned n = 0;
    auto put = [&](const char* s) { while (*s && n < cap) out[n++] = *s++; };
    put("# For Import Preset: "); put(PresetCode::Write(v).s); put("\r\n");
    for (unsigned i = 0; i < kSettingCount; ++i) {
        if (kSettings[i].section == Section::Hidden) continue;
        Str<16> num; num.Num(v.v[i]);
        put(kSettings[i].key); put("="); put(num.s); put("\r\n");
    }
    return n < cap ? n : 0;
}

// The one file of 1.1.1 and before: "[Name]", then its settings, and so on.
inline void ReadOldPresets(const char* text, unsigned size, PresetList& out) {
    out.count = 0; out.hasLast = false; out.last = VanillaValues();
    Values* cur = nullptr;
    SettingsReader read;
    auto finish = [&]() { if (cur) { *cur = read.Done(); Retire(*cur); } cur = nullptr; read = SettingsReader(); };
    impl::EachLine(text, size, [&](const char* b, const char* e) {
        if (*b != '[' || e[-1] != ']') { if (cur) impl::ReadSetting(read, b, e); return; }
        Str<kPresetNameMax + 1> name;
        for (const char* k = b + 1; k < e - 1; ++k) name.Ch(*k);
        finish();
        if (Eq(name.s, kOldLastUsedName)) { out.hasLast = true; cur = &out.last; return; }
        for (unsigned k = 0; k < name.n; ++k) if (!FileChar(name.s[k]) || static_cast<uint8_t>(name.s[k]) > 0x7e) name.s[k] = '_';
        while (name.n && (name.s[name.n - 1] == '.' || name.s[name.n - 1] == ' ')) name.s[--name.n] = '\0';
        if (FileNameOk(name.s) && FindPreset(out, name.s) < 0 && out.count < kMaxPresets) {
            Preset& p = out.items[out.count++];
            SetPresetName(p, name.s);
            p.values = VanillaValues();
            cur = &p.values;
        }
    });
    finish();
}

// ---- files -----------------------------------------------------------------

using PresetPath = Str<160>;
inline PresetPath PathOf(const char* name) { PresetPath p; p.Add(kPresetFolder).Ch('/').Add(name).Add(".txt"); return p; }

// What the menu did, for the files to follow. One at a time.
struct PresetChange {
    enum Kind : uint8_t { None, Save, Rename, Delete, LastUsed } kind = None;
    char name[kFileNameMax + 1] = {}, before[kFileNameMax + 1] = {};
    Values values{};
};

// Disk: bool Read(path, to, most, size&), bool Missing(path), bool Write(path, from, size), bool Move(from, to), which refuses if there is one called
// `to`, bool Remove(path), void Folder(path), void List(folder, f(name)).
template <typename Disk>
class PresetFiles {
public:
    explicit PresetFiles(Disk& d) : m_Disk(d) {}

    bool WriteValues(const char* path, const Values& v) {
        static char s_Text[kPresetFileMax];
        const unsigned n = WritePreset(v, s_Text, sizeof(s_Text));
        return n && m_Disk.Write(path, s_Text, n);
    }

    bool Follow(const PresetChange& c) {
        m_Disk.Folder(kFolder); m_Disk.Folder(kPresetFolder);
        switch (c.kind) {
            case PresetChange::Save: return WriteValues(PathOf(c.name).s, c.values);
            case PresetChange::Delete: return m_Disk.Remove(PathOf(c.name).s);
            case PresetChange::LastUsed: return WriteValues(kLastUsedPath, c.values);
            case PresetChange::Rename: return Rename(PathOf(c.before), PathOf(c.name), SameName(c.before, c.name));
            default: return true;
        }
    }

    void Load(PresetList& out) {
        static char s_Text[kOldPresetFileMax];
        size_t n = 0;
        out.count = 0; out.last = VanillaValues();
        m_Disk.Folder(kFolder); m_Disk.Folder(kPresetFolder);
        Import(s_Text, sizeof(s_Text));
        m_Disk.List(kPresetFolder, [&](const char* file) {
            Str<kFileNameMax + 8> name; name.Add(file);
            if (out.count >= kMaxPresets || name.n < 5 || !SameName(name.s + name.n - 4, ".txt") || Len(file) != name.n) return;
            name.s[name.n - 4] = '\0';
            if (!FileNameOk(name.s)) return;
            unsigned at = out.count++;                       // in order of their names
            for (; at && CompareNames(out.items[at - 1].name, name.s) > 0; --at) SetPresetName(out.items[at], out.items[at - 1].name);
            SetPresetName(out.items[at], name.s);
        });
        unsigned good = 0;
        for (unsigned i = 0; i < out.count; ++i) {
            if (!m_Disk.Read(PathOf(out.items[i].name).s, s_Text, kPresetFileMax, n)) continue;
            if (good != i) SetPresetName(out.items[good], out.items[i].name);
            out.items[good++].values = ReadPreset(s_Text, static_cast<unsigned>(n));
        }
        out.count = good;
        out.hasLast = m_Disk.Read(kLastUsedPath, s_Text, kPresetFileMax, n);
        if (out.hasLast) out.last = ReadPreset(s_Text, static_cast<unsigned>(n));
    }

private:
    // Only capitals changed: to the disk the new name is the old one, and taken. So it goes through another, which can be seen in the list if the
    // game stops in between.
    bool Rename(const PresetPath& from, const PresetPath& to, bool same) {
        if (!same) return m_Disk.Move(from.s, to.s);
        const PresetPath other = PathOf("_renaming");
        if (!m_Disk.Move(from.s, other.s)) return false;
        if (m_Disk.Move(other.s, to.s)) return true;
        m_Disk.Move(other.s, from.s);
        return false;
    }
    // Never writes over a file that is there. The old file is only put aside once all of it is safe.
    void Import(char* text, unsigned cap) {
        size_t n = 0;
        if (!m_Disk.Read(kOldPresetPath, text, cap, n)) return;
        static PresetList s_Old;
        ReadOldPresets(text, static_cast<unsigned>(n), s_Old);
        bool ok = true;
        for (unsigned i = 0; i < s_Old.count; ++i) {
            const PresetPath path = PathOf(s_Old.items[i].name);
            if (m_Disk.Missing(path.s)) ok &= WriteValues(path.s, s_Old.items[i].values);
        }
        if (s_Old.hasLast && m_Disk.Missing(kLastUsedPath)) ok &= WriteValues(kLastUsedPath, s_Old.last);
        if (!ok) return;
        for (unsigned i = 1; i < 10; ++i) {
            Str<96> to; to.Add(kFolder).Add("/presets (old");
            if (i > 1) to.Ch(' ').Num(i);
            if (m_Disk.Move(kOldPresetPath, to.Add(").txt").s)) return;
        }
    }

    Disk& m_Disk;
};

}  // namespace Rando
