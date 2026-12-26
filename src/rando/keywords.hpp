#pragma once
// Zelda words that stand for a set of settings, so players can compare setups
// at a glance or read them out loud before a race.
//
//   SectionKeywords  3 words per menu section: same words = same settings there.
//   RaceCode         4 words for everything: all sections, the seed, and the
//                    shuffle logic version. Same words = same game.
//
// 256 words, so 24 bits per section and 32 for the race code. NEVER reorder or
// replace a word: that changes every phrase already written down somewhere.
#include "settings.hpp"
#include "version.hpp"

namespace Rando {

inline constexpr const char* kWords[] = {
    "Link","Zelda","Ganon","Impa","Purah","Robbie","Paya","Sidon",
    "Mipha","Daruk","Revali","Urbosa","Teba","Yunobo","Riju","Kass",
    "Beedle","Hestu","Bolson","Hudson","Kilton","Malon","Talon","Epona",
    "Navi","Tatl","Midna","Fi","Ghirahim","Zant","Vaati","Agahnim",
    "Saria","Mido","Darunia","Ruto","Nabooru","Rauru","Sheik","Tingle",
    "Batreaux","Groose","Linebeck","Tetra","Medli","Makar","Komali","Aryll",
    "Skull","Majora","Anju","Kafei","Romani","Cremia","Dampe","Koume",
    "Kotake","Twinrova","Marin","Tarin","Ravio","Hilda","Yuga","Lorule",
    "Hyrule","Kakariko","Hateno","Lurelin","Tarrey","Rito","Goron","Zora",
    "Gerudo","Korok","Sheikah","Hylian","Yiga","Kokiri","Twili","Fairy",
    "Deku","Minish","Picori","Mogma","Kikwi","Parella","Oocca","Termina",
    "Holodrum","Labrynna","Koholint","Skyloft","Ordon","Outset","Windfall","Dragon",
    "Faron","Eldin","Lanayru","Hebra","Akkala","Necluda","Tabantha","Plateau",
    "Lomei","Eventide","Satori","Dueling","Blatchery","Tanagar","Gleeok","Karusa",
    "Bokoblin","Moblin","Lizalfos","Lynel","Hinox","Talus","Molduga","Wizzrobe",
    "Chuchu","Keese","Octorok","Pebblit","Guardian","Stalfos","Stalkoblin",
    "Redead","Gibdo","Poe","Tektite","Leever","Likelike","Peahat","Dodongo",
    "Gohma","Volvagia","Morpha","Phantom","Barinade","Argorok","Stallord",
    "Manhandla","Moldorm","Helmasaur","Kholdstare","Vitreous","Trinexx","Mothula",
    "Naydra","Dinraal","Farosh","Medoh","Rudania","Ruta","Naboris","Calamity",
    "Triforce","Power","Wisdom","Courage","Master","Sword","Shield","Bow",
    "Arrow","Boomerang","Hookshot","Bomb","Hammer","Slingshot","Lantern","Bottle",
    "Ocarina","Harp","Lyre","Baton","Flute","Mask","Boots","Tunic",
    "Gauntlet","Bracelet","Mirror","Glider","Slate","Magnesis","Stasis","Cryonis",
    "Rupee","Heart","Stamina","Orb","Shrine","Tower","Temple","Dungeon",
    "Forest","Fire","Water","Shadow","Spirit","Light","Wind","Earth",
    "Ice","Thunder","Sand","Snow","Lava","Desert","Lake","River",
    "Castle","Village","Stable","Horse","Wolf","Loftwing","Cucco",
    "Bear","Fox","Owl","Crow","Trout","Carp","Crab",
    "Radish","Mushroom","Pepper","Pumpkin","Durian","Banana","Apple","Honey",
    "Elixir","Potion","Curry","Omelet","Milk","Amber","Opal",
    "Topaz","Ruby","Sapphire","Diamond","Luminous","Flint","Sundelion","Safflina",
    "Princess","Nightshade","Truffle","Acorn","Chestnut","Voltfruit",
};
inline constexpr unsigned kWordCount = sizeof(kWords) / sizeof(kWords[0]);
static_assert(kWordCount == 256, "exactly 256, one byte each");

using Phrase = Str<64>;

inline Phrase WordsFor(uint64_t h, unsigned words) {
    Phrase p;
    h = Mix64(h);
    for (unsigned i = 0; i < words; ++i) {
        if (i) p.Ch(' ');
        p.Add(kWords[(h >> (8 * i)) & 0xFF]);
    }
    return p;
}

inline uint64_t HashSection(const Values& v, unsigned section, uint64_t h) {
    for (unsigned i = 0; i < kSettingCount; ++i) {
        if (static_cast<unsigned>(kSettings[i].section) != section) continue;
        // A setting at its vanilla value adds nothing, so a setting added in a
        // later version leaves the words of older runs as they were.
        const int32_t x = Effective(v, i);
        if (x == kSettings[i].vanilla) continue;
        if (i == static_cast<unsigned>(Id::Progression) && x == Val::FromAll) {       // all or nothing until 1.1.1: the same words
            h = Fnv64U32(Fnv64("progression", h), 1);
            continue;
        }
        h = Fnv64(kSettings[i].key, h);
        h = Fnv64U32(h, static_cast<uint32_t>(x));
    }
    return h;
}

inline Phrase SectionKeywords(const Values& v, unsigned section) {
    return WordsFor(HashSection(v, section, Fnv64U32(kFnv64Init, kSections[section].wordId)), 3);
}

// For a run that exists already: with its own logic version.
inline Phrase RaceCode(const Values& v, uint64_t seed, uint32_t logic = kLogicVersion) {
    uint64_t h = Fnv64U32(kFnv64Init, logic);
    h = Fnv64U32(h, static_cast<uint32_t>(seed));
    h = Fnv64U32(h, static_cast<uint32_t>(seed >> 32));
    for (unsigned s = 0; s < kSectionCount; ++s) h = HashSection(v, s, h);
    if (g_FirstVersion) h = Fnv64("1.0.0", h);          // fewer chests: another world for the same seed
    return WordsFor(h, 4);
}

}  // namespace Rando
