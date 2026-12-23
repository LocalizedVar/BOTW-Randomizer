#pragma once
// Named setting presets, kept as one readable text file on the SD card so they
// can be shared:
//
//   # BOTW Randomizer presets
//   [My Race]
//   chests=1
//   paraglider=0
//
// A setting missing from a preset gets its vanilla value; an unknown key is
// ignored, and one from an older version translated (SettingsReader). Values are clamped. The seed is not part of a preset.
#include <cstdint>
#include "settings.hpp"

namespace WiiXLaunch::BotW::Rando {

inline constexpr unsigned kPresetNameMax = 20;
inline constexpr unsigned kMaxPresets = 24;
inline constexpr unsigned kPresetFileMax = 32 * 1024;
// Everything the player gets to see on the SD card is in here.
inline constexpr const char* kFolder = "sd:/BOTW Randomizer";
inline constexpr const char* kSpoilerFolder = "sd:/BOTW Randomizer/Spoiler Logs";
inline constexpr const char* kPresetPath = "sd:/BOTW Randomizer/presets.txt";
// Up to 0.18.0. Still read as long as there is no new file.
inline constexpr const char* kOldPresetPath = "sd:/WiiXLaunch/BotwRandomizer/presets.txt";
// Reserved name: what the player last started a game with.
inline constexpr const char* kLastUsedName = "*last used*";

struct Preset { char name[kPresetNameMax + 1]; Values values; };

struct PresetList {
    Preset items[kMaxPresets];
    unsigned count = 0;
    bool hasLast = false;
    Values last;
};

struct BuiltinPreset { const char* name; const char* help; Values values; };
inline const BuiltinPreset* BuiltinPresets(unsigned& count) {
    static BuiltinPreset s[3] = {
        {"Standard", "The recommended way to play.", DefaultValues()},
        {"Chaos", "Every chest and reward rolls its own item.", DefaultValues()},
        {"Vanilla", "The original game, with nothing changed.", VanillaValues()},
    };
    s[1].values[Id::Chests] = Val::ChestsRandom;
    count = 3;
    return s;
}

inline void SetPresetName(Preset& p, const char* name) {
    unsigned i = 0;
    for (; i < kPresetNameMax && name[i]; ++i) p.name[i] = name[i];
    p.name[i] = '\0';
}

inline int FindPreset(const PresetList& l, const char* name) {
    for (unsigned i = 0; i < l.count; ++i) if (Eq(l.items[i].name, name)) return static_cast<int>(i);
    return -1;
}

inline void ParsePresets(const char* text, unsigned size, PresetList& out) {
    out.count = 0; out.hasLast = false; out.last = VanillaValues();
    Values* cur = nullptr;
    SettingsReader read;
    auto finish = [&]() { if (cur) *cur = read.Done(); cur = nullptr; read = SettingsReader(); };
    unsigned i = 0;
    while (i < size && text[i]) {
        unsigned b = i;
        while (i < size && text[i] && text[i] != '\n') ++i;
        unsigned e = i;
        if (i < size && text[i] == '\n') ++i;
        while (e > b && (text[e - 1] == '\r' || text[e - 1] == ' ')) --e;
        while (b < e && text[b] == ' ') ++b;
        if (b == e || text[b] == '#') continue;
        if (text[b] == '[' && text[e - 1] == ']') {
            Str<kPresetNameMax + 1> name;
            for (unsigned k = b + 1; k < e - 1; ++k) name.Ch(text[k] >= 0x20 && text[k] < 0x7f ? text[k] : '?');
            finish();
            if (Eq(name.s, kLastUsedName)) { out.hasLast = true; cur = &out.last; }
            else if (name.n && FindPreset(out, name.s) < 0 && out.count < kMaxPresets) {
                Preset& p = out.items[out.count++];
                SetPresetName(p, name.s);
                p.values = VanillaValues();
                cur = &p.values;
            }
            continue;
        }
        if (!cur) continue;
        Str<32> key; unsigned k = b;
        while (k < e && text[k] != '=' && text[k] != ' ') key.Ch(text[k++]);
        while (k < e && (text[k] == '=' || text[k] == ' ')) ++k;
        const bool neg = k < e && text[k] == '-';
        if (neg) ++k;
        int32_t v = 0; bool any = false;
        while (k < e && text[k] >= '0' && text[k] <= '9' && v < 100000000) { v = v * 10 + (text[k++] - '0'); any = true; }
        if (any) read.Put(Fnv32(key.s), neg ? -v : v);
    }
    finish();
}

inline unsigned WritePresets(const PresetList& l, char* out, unsigned cap) {
    unsigned n = 0; bool ok = true;
    auto put = [&](const char* s) { while (*s) { if (n + 1 >= cap) { ok = false; return; } out[n++] = *s++; } };
    auto block = [&](const char* name, const Values& v) {
        put("\n["); put(name); put("]\n");
        for (unsigned i = 0; i < kSettingCount; ++i) {
            if (kSettings[i].section == Section::Hidden) continue;
            Str<16> num; num.Num(v.v[i]);
            put(kSettings[i].key); put("="); put(num.s); put("\n");
        }
    };
    put("# BOTW Randomizer presets. One [Name] per preset; share it by copying its block.\n");
    if (l.hasLast) block(kLastUsedName, l.last);
    for (unsigned i = 0; i < l.count; ++i) block(l.items[i].name, l.items[i].values);
    if (!ok) return 0;
    out[n] = '\0';
    return n;
}

}  // namespace WiiXLaunch::BotW::Rando
