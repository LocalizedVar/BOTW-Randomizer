#pragma once
// The intended route: from waking up to Calamity Ganon, only what this run takes, in an order in which every step can be done when it comes.
//
// It goes by the logic the abilities were placed with (generate.hpp), so it is on the safe side: a step may ask for more than a good player needs. What
// isn't in the logic is by hand: the quests to the Divine Beasts (beast_quests.hpp), Ganon, and what is no place at all, such as 13 memories.
//
// Of what is still missing, the nearest thing that can be had is always next, the Great Plateau first.
//
// No game access here; spoiler.hpp writes it into the log, debug_menu.hpp shows it, tests/route_test.cpp plays it.
#include <cstdint>
#include "beast_quests.hpp"
#include "generate.hpp"
#include "hints.hpp"
#include "win_places.hpp"

namespace Rando::Route {

// What a step gets. The first 32 are the bits of needs_table.hpp: abilities, then the runes.
enum Goal : uint8_t { kGlider = 32, kLeave, kClear, kPower = kClear + kBeastCount, kMemories = kPower + kBeastCount, kSword, kGanon, kGoals };
inline constexpr unsigned kRunes = NeedsTable::kFirstRune;
inline constexpr uint64_t One(unsigned goal) { return uint64_t{1} << goal; }

struct Step {
    uint8_t goal;
    bool sure;                                             // the logic says it can be done now. Only runs of old versions have others
    uint32_t takes;                                        // abilities that are items in this run, and runes
    Hints::Answer at;                                      // where it is
};
struct Steps {
    Step list[kGoals];
    unsigned count = 0;
};

// The item that is the goal, kNoItem: it isn't one.
inline uint16_t ItemOf(unsigned goal) {
    if (goal == kGlider) return kParagliderItem;
    if (goal == kSword) return kMasterSword;
    if (goal < kRunes) return static_cast<uint16_t>(kFirstAbility + goal);
    return goal >= kPower && goal < kMemories ? kSpecials[3 + goal - kPower] : kNoItem;
}

namespace impl {

struct Need {
    uint32_t all = 0;                                      // each of these bits
    uint32_t any[8] = {};                                  // and one of each of these groups
    unsigned groups = 0;
    uint64_t first = 0;                                    // goals that come before it
    Need& All(uint32_t bits) {
        if (bits & NeedsTable::kHit) Any(BeastQuests::kFight);
        all |= bits & ~NeedsTable::kHit;
        return *this;
    }
    Need& Any(uint32_t bits) { if (bits) any[groups++] = bits; return *this; }
    Need& After(unsigned goal) { first |= One(goal); return *this; }
};

class Planner {
public:
    // `done`: goals he has reached already, a bit each. They only count where there is a choice.
    Planner(const Run& run, Steps& out, uint64_t done) : m_Run(run), m_Doors(Entrances::Build(run.values, run.seed)), m_Out(out) {
        const Values& v = run.values;
        for (unsigned a = 0; a < kAbilityCount; ++a) {
            const Ability it = static_cast<Ability>(a);
            if (!IsAbilityIn(v[Id::LinkAbilities], it, run.logic)) continue;
            m_Items |= Bit(it);
            if (IsStartAbility(v, it, run.logic)) m_Have |= Bit(it);
        }
        for (unsigned i = 0; i < Hints::kItemHints; ++i) {
            const uint16_t item = Hints::kItems[i].item;
            int goal = -1;
            if (item == kParagliderItem) goal = kGlider;
            if (item == kMasterSword && v[Id::MasterSword] == Val::SwordChest) goal = kSword;
            if (IsAbility(item)) goal = item - kFirstAbility;
            for (unsigned b = 0; b < kBeastCount; ++b) if (item == kSpecials[3 + b]) goal = static_cast<int>(kPower + b);
            if (goal >= 0) m_Where[goal] = Hints::FindItem(run, i);
        }
        m_At = {kPlateauRegion, {Win::kOutside[0], Win::kOutside[1], Win::kOutside[2]}};
        if (v[Id::RunLength] == Val::LengthShort) PickHalf(done);
    }

    void Plan() {
        while (!Done(kGanon) && m_Out.count < kGoals) {
            uint64_t wanted = 0;
            Want(kGanon, wanted);
            int best = -1;
            bool sure = false;
            float far_ = 0;
            for (unsigned g = 0; g < kGoals; ++g) {
                if (!(wanted >> g & 1)) continue;
                const bool can = Can(NeedOf(g));
                const float way = Way(g, At(g));
                if (best >= 0 && (can != sure ? sure : way >= far_)) continue;
                best = static_cast<int>(g);
                sure = can;
                far_ = way;
            }
            if (best < 0) return;                          // can't be: Ganon himself is wanted
            Do(static_cast<unsigned>(best), sure);
        }
    }

private:
    // Two Divine Beasts are enough, and two of the Champions' abilities: those that take the least.
    void PickHalf(uint64_t done) {
        const int win = m_Run.values[Id::WinConditions];
        unsigned beasts = 15, powers = 15, least = ~0u;
        for (unsigned b = 0; b < 16; ++b) for (unsigned p = 0; p < 16; ++p) {
            if (CountFlags(static_cast<int>(b)) != 2 || CountFlags(static_cast<int>(p)) != 2) continue;
            if (!(win & Val::WinBeasts) && b != 3) continue;                    // makes no difference
            if (!(win & Val::WinChampions) && p != 3) continue;
            m_Beasts = b;
            m_Powers = p;
            uint64_t wanted = 0;
            Want(kGanon, wanted);
            if (const unsigned n = CountBits(wanted & ~done); n < least) { least = n; beasts = b; powers = p; }
        }
        m_Beasts = beasts;
        m_Powers = powers;
    }

    bool Done(unsigned goal) const { return m_Done >> goal & 1; }
    bool Has(uint32_t bits) const { return ((m_Items | kAllRunes) & ~m_Have & bits) == 0; }
    bool HasAny(uint32_t bits) const { return (((m_Items | kAllRunes) & ~m_Have) & bits) != bits; }

    bool Can(const Need& n) const {
        for (unsigned i = 0; i < n.groups; ++i) if (!HasAny(n.any[i])) return false;
        return Has(n.all) && (n.first & ~m_Done) == 0;
    }

    // `goal` and all it takes that is still missing. Of a group, what adds the least.
    void Want(unsigned goal, uint64_t& wanted) const {
        if (Done(goal) || (wanted & One(goal))) return;
        wanted |= One(goal);
        const Need n = NeedOf(goal);
        for (unsigned a = 0; a < kFirstNoBit; ++a) if ((n.all >> a & 1) && !Has(1u << a)) Want(a, wanted);
        for (unsigned g = 0; g < kGoals; ++g) if (n.first >> g & 1) Want(g, wanted);
        for (unsigned i = 0; i < n.groups; ++i) {
            if (HasAny(n.any[i]) || (wanted & n.any[i])) continue;
            uint64_t least = ~uint64_t{0};
            for (unsigned a = 0; a < kFirstNoBit; ++a) {
                if (!(n.any[i] >> a & 1)) continue;
                uint64_t with = wanted;
                Want(a, with);
                if (least == ~uint64_t{0} || CountBits(with) < CountBits(least)) least = with;
            }
            wanted = least;
        }
    }
    static unsigned CountBits(uint64_t v) { return CountFlags(static_cast<uint32_t>(v)) + CountFlags(static_cast<uint32_t>(v >> 32)); }

    Need InShrine(unsigned shrine) const {
        Need n;
        n.All(NeedsTable::kInside[shrine] | NeedsTable::kGate[m_Doors.Out(shrine, m_Cleared)] | Bit(Ability::Climb));
        return Entrances::IsPlateau(shrine) ? n : n.After(kLeave);
    }
    Need IntoBeast(unsigned beast) const {
        Need n;
        const unsigned gate = m_Doors.Out(kMonkCount + beast, m_Cleared & ~(1u << beast));
        if (Entrances::IsBeast(gate)) for (uint32_t any : BeastQuests::kQuest[gate - kMonkCount]) n.Any(any);
        else n.All(NeedsTable::kGate[gate]);
        return n.Any(BeastQuests::kFight).After(kLeave);
    }
    Need ToItem(const Hints::Where& w) const {
        using W = Hints::Where;
        Need n;
        if (w.type == W::BeastChest || w.type == W::ShrineChest) if (w.inside < 0) return n.After(kLeave);        // the Trial of the Sword
        switch (w.type) {
            case W::Chest: {
                const Entry& c = kChests[ChestPlaces::kRows[w.index].chest];
                n.All(RawNeeds(ChestPlaces::kRows[w.index].chest, m_Doors));
                const bool walks = IsStartAbility(m_Run.values, Ability::Sprint, m_Run.logic) && IsWalkChest(c);
                if (!(c.flags & kFirst) && !walks) n.All(Bit(Ability::Climb));
                return c.flags & (kParaglider | kFirst) ? n : n.After(kLeave);
            }
            case W::ShrineChest:
            case W::Monk: return InShrine(static_cast<unsigned>(w.inside));
            case W::Champion:
            case W::BeastHeart: return n.After(kClear + static_cast<unsigned>(w.inside) - kMonkCount);
            case W::BeastChest: return IntoBeast(static_cast<unsigned>(w.inside) - kMonkCount);
            case W::Quest: return n.All(Bit(Ability::Talk)).After(kLeave);
            default: return n.After(kLeave);               // a Korok, a statue: what those take depends
        }
    }
    Need NeedOf(unsigned goal) const {
        Need n;
        if (goal >= kRunes && goal < kGlider) return InShrine(NeedsTable::kRuneShrine[goal - kRunes]);
        if (goal < kRunes || goal == kGlider || (goal >= kPower && goal < kMemories)) return ToItem(m_Where[goal]);
        if (goal >= kClear && goal < kPower) return IntoBeast(goal - kClear);
        switch (goal) {
            case kLeave:
                n.All(Bit(Ability::Climb) | Bit(Ability::Talk) | kAllRunes);
                return GliderInChest() ? n.After(kGlider) : n;
            case kMemories: return n.All(Bit(Ability::Talk)).After(kLeave);
            case kSword: return InChest() ? ToItem(m_Where[kSword]) : n.After(kLeave);
            default: break;
        }
        const Values& v = m_Run.values;
        n.All(Bit(Ability::Weapon) | Bit(Ability::Bow)).After(kLeave);
        for (unsigned b = 0; b < kBeastCount; ++b) {
            if ((v[Id::WinConditions] & Val::WinBeasts) && (m_Beasts >> b & 1)) n.After(kClear + b);
            if ((v[Id::WinConditions] & Val::WinChampions) && (m_Powers >> b & 1)) n.After(kPower + b);
        }
        if (v[Id::WinConditions] & Val::WinMemories) n.After(kMemories);
        return v[Id::WinConditions] & Val::WinSword ? n.After(kSword) : n;
    }
    bool GliderInChest() const { return m_Run.placement.paragliderChest >= 0; }
    bool InChest() const { return m_Run.values[Id::MasterSword] == Val::SwordChest; }

    Hints::Answer Gate(unsigned inside) const { return Hints::Ask(m_Run, m_Doors, m_Cleared, inside); }
    Hints::Answer At(unsigned goal) const {
        using W = Hints::Where;
        if (goal >= kRunes && goal < kGlider) return Gate(NeedsTable::kRuneShrine[goal - kRunes]);
        if (goal >= kClear && goal < kPower) return Gate(kMonkCount + goal - kClear);
        Hints::Answer a{{W::Nowhere, 0, -1}, -1, false, {}};
        if (goal == kLeave) { a.spot = {kPlateauRegion, {-832, 222, 1963}}; a.star = true; return a; }        // the Temple of Time
        if (goal == kGanon) { a.spot = {RegionAt(Win::kSanctum), {Win::kSanctum[0], Win::kSanctum[1], Win::kSanctum[2]}}; a.star = true; return a; }
        if (goal == kSword && !InChest()) {                // Korok Forest: outside its nearest shrine
            constexpr float kPedestal[3] = {436, 0, -2126};
            float best = 0;
            for (unsigned g = 0; g < kMonkCount; ++g) {
                const Hints::Spot s = Hints::GateSpot(g);
                if (const float d = Between(s.at, kPedestal); !g || d < best) { best = d; a.spot = s; }
            }
            a.star = true;
            return a;
        }
        if (goal == kMemories) return a;
        for (unsigned i = 0; i < Hints::kItemHints; ++i)
            if (Hints::kItems[i].item == ItemOf(goal)) return Hints::Ask(m_Run, m_Doors, m_Cleared, Hints::kFirstItem + i);
        return a;
    }
    static float Between(const float* a, const float* b) { const float x = a[0] - b[0], z = a[2] - b[2]; return x * x + z * z; }
    static uint8_t RegionAt(const float* at) {             // of the nearest chest
        float best = -1;
        uint8_t region = 0;
        for (const ChestPlaces::Row& r : ChestPlaces::kRows) {
            if (kChests[r.chest].flags & (kShrine | kBeast | kTrial)) continue;
            const float spot[3] = {static_cast<float>(r.x), 0, static_cast<float>(r.z)}, d = Between(spot, at);
            if (best < 0 || d < best) { best = d; region = static_cast<uint8_t>(r.region); }
        }
        return region;
    }
    // Something without a place comes after what is near. What takes the whole world comes last: memories, and hearts for the pedestal.
    float Way(unsigned goal, const Hints::Answer& a) const {
        if (goal == kMemories || (goal == kSword && !InChest())) return 1e9f;
        return a.star ? Between(a.spot.at, m_At.at) : 3000.0f * 3000.0f;
    }

    void Do(unsigned goal, bool sure) {
        const Need n = NeedOf(goal);
        Step& s = m_Out.list[m_Out.count++];
        s = {static_cast<uint8_t>(goal), sure, n.all & (m_Items | kAllRunes) & ~Bit(Ability::Climb), At(goal)};        // all out there takes climbing
        for (unsigned i = 0; i < n.groups; ++i) {
            const uint32_t mine = n.any[i] & m_Items & m_Have;
            if (mine && (n.any[i] & ~m_Items) == 0 && !(mine & s.takes)) s.takes |= mine & (0u - mine);       // the first one he has
        }
        m_Done |= One(goal);
        if (goal < kGlider) m_Have |= 1u << goal;
        if (goal >= kClear && goal < kPower) m_Cleared |= 1u << (goal - kClear);
        if (goal == kLeave && !GliderInChest()) m_Done |= One(kGlider);
        if (s.at.star) m_At = s.at.spot;
    }

    static constexpr uint32_t kAllRunes = 15u << kRunes;
    static constexpr unsigned kFirstNoBit = kRunes + 4;    // no goal has bit 31: it is kHit

    const Run& m_Run;
    const Entrances::Map m_Doors;
    Steps& m_Out;
    Hints::Where m_Where[kGoals] = {};
    uint32_t m_Items = 0, m_Have = 0;                      // abilities that are items; what he has got, abilities and runes
    uint64_t m_Done = 0;
    unsigned m_Cleared = 0, m_Beasts = 15, m_Powers = 15;  // the last two: what Ganon takes of each
    Hints::Spot m_At{};
};

}  // namespace impl

inline void Build(const Run& run, Steps& out, uint64_t done = 0) {
    out.count = 0;
    impl::Planner(run, out, done).Plan();
}

// The regions with a step that is still to be done, a bit each. What is in no one place doesn't count (memories, the orbs for a statue, a side quest),
// nor does the end of it all: everybody knows where Ganon is.
inline uint32_t RegionsLeft(const Steps& steps, uint64_t done) {
    uint32_t left = 0;
    for (unsigned i = 0; i < steps.count; ++i)
        if (const Step& s = steps.list[i]; !(done >> s.goal & 1) && s.goal != kGanon && s.at.star) left |= 1u << s.at.spot.region;
    return left;
}
// Memories are all over Hyrule: while some are missing, a region without a step may still have one.
inline bool MemoriesLeft(const Steps& steps, uint64_t done) {
    for (unsigned i = 0; i < steps.count; ++i) if (steps.list[i].goal == kMemories) return !(done >> kMemories & 1);
    return false;
}

// What a step gets, in words. The Old Man gives the Paraglider, if no chest has it.
inline Str<40> Name(const Run& run, const Step& s) {
    static constexpr const char* kRuneNames[4] = {"Remote Bombs", "Magnesis", "Stasis", "Cryonis"};
    static constexpr const char* kBeastNames[kBeastCount] = {"Vah Medoh", "Vah Ruta", "Vah Rudania", "Vah Naboris"};
    static constexpr const char* kPowers[kBeastCount] = {"Revali's Gale", "Mipha's Grace", "Daruk's Protection", "Urbosa's Fury"};
    Str<40> t;
    if (s.goal < kRunes) return t.Add(OwnName(kFirstAbility + s.goal).s);
    if (s.goal < kGlider) return t.Add(kRuneNames[s.goal - kRunes]);
    if (s.goal == kGlider) return t.Add("Paraglider");
    if (s.goal == kLeave) return t.Add(run.placement.paragliderChest >= 0 ? "Leave the Great Plateau" : "Paraglider");
    if (s.goal < kPower) return t.Add(kBeastNames[s.goal - kClear]);
    if (s.goal < kMemories) return t.Add(kPowers[s.goal - kPower]);
    if (s.goal == kMemories) return t.Num(Win::HowMany(run.values, 2)).Add(" Memories");
    return t.Add(s.goal == kSword ? "Master Sword" : "Calamity Ganon");
}
inline const char* From(const Step& s) {
    using W = Hints::Where;
    if (s.goal >= kRunes && s.goal < kGlider) return "Shrine";
    if (s.goal == kLeave) return "Old Man";
    if (s.goal >= kClear && s.goal < kPower) return "Divine Beast";
    if (s.goal == kMemories) return "Pictures";
    if (s.goal == kGanon) return "The End";
    if (s.goal == kSword && s.at.where.type == W::Nowhere) return "Pedestal";
    return Hints::From(s.at.where.type);
}
// Where it is, if that isn't a chest, a shrine and so on.
inline const char* PlaceOf(const Step& s) {
    if (s.goal == kLeave) return "Temple of Time";
    if (s.goal == kMemories) return "All over Hyrule";
    if (s.goal == kGanon) return "Hyrule Castle";
    return s.goal == kSword && s.at.where.type == Hints::Where::Nowhere ? "Korok Forest" : nullptr;
}
// The step's answer, with the shrine or Divine Beast it is about as the place.
inline Hints::Answer Inside(const Step& s) {
    Hints::Answer a = s.at;
    int in = -1;
    if (s.goal >= kRunes && s.goal < kGlider) in = NeedsTable::kRuneShrine[s.goal - kRunes];
    if (s.goal >= kClear && s.goal < kPower) in = static_cast<int>(kMonkCount) + s.goal - kClear;
    if (in >= 0) a.where = {Hints::Where::Monk, 0, static_cast<int8_t>(in)};
    return a;
}
// "Climbing, Archery": every bit of `takes`, and what isn't a bit.
inline Str<400> Takes(const Run& run, const Step& s) {
    Str<400> t;
    const auto add = [&](const char* what) { if (t.n) t.Add(", "); t.Add(what); };
    for (unsigned g = 0; g < kGlider; ++g) {
        if (!(s.takes >> g & 1)) continue;
        Step one{};
        one.goal = static_cast<uint8_t>(g);
        add(Name(run, one).s);
    }
    if (s.goal == kSword && s.at.where.type == Hints::Where::Nowhere) add("13 Hearts");
    if (s.at.where.type == Hints::Where::Statue) {
        Str<24> orbs;
        add(orbs.Num(4 * (s.at.where.index + 1)).Add(" Spirit Orbs").s);
    }
    if (!s.sure) add("maybe more");
    return t;
}

}  // namespace Rando::Route
