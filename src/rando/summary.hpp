#pragma once
// What is told when a run is over: how long it took, when Link found what, how much he searched, and the settings, which nobody knew in a mystery
// run (mystery.hpp). hint_menu.hpp shows it, and it is written to a text file on the SD card.
//
// No game access here: tracker_host.hpp keeps the record, tests/hint_test.cpp checks this.
#include <cstdint>
#include "route.hpp"
#include "run_clock.hpp"
#include "spoiler.hpp"

namespace Rando::Summary {

static_assert(Route::kGoals <= Record::kGoals);
inline constexpr const char* kFolder = "sd:/BOTW Randomizer/Summaries";
inline constexpr uint32_t kTextMax = 12 * 1024;

// `done`: the goals reached by now, a bit each. first: the first look since the run was loaded. What was there before anybody looked has no time.
inline void Look(Record& r, uint64_t done, uint32_t ms, bool first) {
    for (unsigned g = 0; g < Route::kGoals; ++g) if ((done >> g & 1) && !r.found[g]) r.found[g] = first ? Record::kUnknown : ms + 1;
}

struct Line { uint8_t goal; uint32_t ms; bool known; };
struct Lines { Line list[Route::kGoals]; unsigned count = 0; };
// In the order in which he found them; first what nobody knows the time of. Without what he could do from the start, and without the end.
inline Lines Found(const Run& r) {
    Lines l;
    for (unsigned g = 0; g < Route::kGanon; ++g) {
        const uint32_t t = r.record.found[g];
        if (!t || (g >= Route::kRunes + 4 && g < Route::kGlider)) continue;                   // the second: numbers of nothing
        if (g < Route::kRunes) {
            const Ability a = static_cast<Ability>(g);
            if (g >= kAbilityCount || !IsAbilityIn(r.values[Id::LinkAbilities], a, r.logic) || IsStartAbility(r.values, a, r.logic)) continue;
        }
        if (g == Route::kLeave && r.placement.paragliderChest < 0) continue;                 // the Old Man gives it to him: the same moment
        const Line now{static_cast<uint8_t>(g), t == Record::kUnknown ? 0 : t - 1, t != Record::kUnknown};
        unsigned at = l.count++;
        for (; at && l.list[at - 1].ms > now.ms; --at) l.list[at] = l.list[at - 1];
        l.list[at] = now;
    }
    return l;
}
inline Str<40> NameOf(const Run& r, unsigned goal) {
    Route::Step s{};
    s.goal = static_cast<uint8_t>(goal);
    return Route::Name(r, s);
}
inline Str<16> TimeOf(const Line& l) { return l.known ? ClockText(l.ms) : Str<16>().Add("before"); }

// A run of the same seed and settings has the same name, but another time: from the second on there is a number, "ganon - ... (2).txt".
inline constexpr unsigned kMaxCopies = 99;
inline Str<192> Path(const Run& r, unsigned number) {
    Str<128> name = Spoiler::FileName(r);
    name.s[name.n -= 4] = '\0';                            // ".txt"
    Str<192> s;
    s.Add(kFolder).Ch('/').Add(name.s);
    if (number > 1) s.Add(" (").Num(number).Ch(')');
    return s.Add(".txt");
}

// The whole text. Returns the size, 0 if it doesn't fit.
inline uint32_t Write(const Run& r, char* out, uint32_t cap) {
    Spoiler::Text t(out, cap);
    t.Add("Breath of the Wild Randomizer ").Add(VersionText(Unpack(r.version)).s).Line();
    t.Add("Seed: ").Add(r.seedText).Line();
    t.Add("Race code: ").Add(RaceCode(r.values, r.seed, r.logic).s).Line();
    t.Add("Time: ").Add(ClockText(r.playedMs).s).Line();
    t.Add("Searched: ").Num(r.record.chests).Add(" chests, ").Num(r.record.shrines).Add(" shrines, ").Num(r.record.koroks).Add(" Koroks, ")
        .Num(r.record.rest).Add(" other rewards").Line();
    if (r.hints.spent) t.Add("Spent on hints: ").Num(r.hints.spent).Ch(' ').Add(Hints::CurrencyName(r.values[Id::HintCurrency], r.hints.spent == 1)).Line();
    t.Line().Add("FOUND").Line();
    const Lines l = Found(r);
    for (unsigned i = 0; i < l.count; ++i) t.Add(TimeOf(l.list[i]).s).Bar(14).Add(NameOf(r, l.list[i].goal).s).Line();
    t.Line().Add("SETTINGS").Line();
    for (unsigned i = 0; i < kSettingCount; ++i) {
        const SettingInfo& s = kSettings[i];
        if (s.section == Section::Hidden) continue;
        t.Add(s.name).Bar(34);
        const int val = ClampValue(i, r.values.v[i]);
        if (s.flags && val) FlagNames(t, s, val); else t.Add(ValueText(i, val).s);
        if (r.values[Id::Mystery] && IsRolled(i)) t.Add(" (rolled)");
        t.Line();
    }
    return t.Size();
}

}  // namespace Rando::Summary
