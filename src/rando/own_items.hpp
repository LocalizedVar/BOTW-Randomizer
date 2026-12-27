#pragma once
// The items that only exist in the randomizer: everything from kHintItem on in
// chest_table.hpp (datagen/gen_chest_table.py adds them).
//
//   Gossip Shard   a currency for hints, in runs from before 1.1.1
//   abilities      Climbing, Talking, ...: what Link can't do without them (abilities.hpp)
//   souls          "Soul of Revali", ...: a Champion's thanks, when the Divine Beasts are
//                  a win condition (win.hpp)
//   slots          "Weapon Slot Up", ...: room for one more (slots.hpp)
//
// This is what they are called and look like. own_item_hooks.hpp makes them real.
#include <cstdint>
#include "chest_table.hpp"
#include "text_util.hpp"

namespace Rando {

using namespace ChestTable;

// Order of kItemNames from kFirstAbility on. Never reorder: saves and hints go by it.
// Climb is climbing and jumping since logic 8. Jump is only in worlds older than that.
// From Ride on: since logic 9. From Shield on: since logic 10.
enum class Ability : uint8_t {
    Climb,
    Talk,
    Jump,
    Sprint,
    Crouch,
    Whistle,
    Parry,
    Flurry,
    Throw,
    Bow,
    Travel,
    Ride,
    Swim,
    Bullet,
    Charge,
    Shield,
    Weapon,
    Eat,
    Armor,
    Cook,
    Count
};
static_assert(static_cast<unsigned>(Ability::Count) == kAbilityCount);
// Is it an item to find in a world of that logic version, with these picked (setting
// locked_abilities, a bit each)? What isn't, Link can always do, except for jumping, which
// comes and goes with climbing. Climb stands for both in the setting.
inline constexpr bool IsAbilityIn(int32_t picked, Ability a, uint32_t logic) {
    if (a == Ability::Jump) return logic < 8 && (picked & 1);
    return (picked >> static_cast<unsigned>(a) & 1) && (a < Ability::Ride || logic >= (a < Ability::Shield ? 9u : 10u));
}

struct OwnItem {
    const char16_t* name;
    const char16_t* desc;       // three lines of up to 44 letters, like the game's own
    const char* icon;           // an item whose icon it has
    const char* cant;           // abilities: what he is told when he tries without it
};
inline constexpr OwnItem kOwnItems[] = {
    {u"Gossip Shard", u"A shard of an old stone that tells secrets\nto those who listen. It trades for hints.\nPress L and Down on the D-Pad to use them.",
     "Item_Ore_G", nullptr},
    {u"Climbing & Jumping", u"Link's hands and legs remember their work.\nHe can climb walls, cliffs and trees,\nand jump when you press X.", "Armor_014_Head",
     "You do not yet remember how to climb."},
    {u"Talking", u"The words of Hyrule make sense again.\nLink can talk to people, and they no\nlonger speak in riddles.", "Obj_ProofBook",
     "You do not yet understand their words."},
    {u"Jumping", u"Link's legs remember their spring.\nPress X to jump.\nMind the landing.", "Animal_Insect_H", "You do not yet remember how to jump."},
    {u"Sprinting", u"Link's legs remember their speed.\nHold B to sprint\nfor as long as his stamina lasts.", "Item_MushroomGet_D",
     "You do not yet remember how to sprint."},
    {u"Crouching", u"Link remembers how to stay low.\nHe can crouch again\nand move without a sound.", "Armor_012_Head",
     "You do not yet remember how to crouch."},
    {u"Whistling", u"Link remembers the old tune.\nPress Down on the D-Pad to whistle\nfor a horse that is close by.", "GameRomHorseReins_00",
     "You do not yet remember how to whistle."},
    {u"Parrying", u"Link's shield arm remembers its strength.\nPress A while guarding\nto throw an attack back.", "Weapon_Shield_030",
     "You do not yet remember how to parry."},
    {u"Flurry Rush", u"Link remembers how to slow the moment.\nDodge right before an attack hits,\nthen press Y to strike back.", "Weapon_Sword_031",
     "You do not yet remember the Flurry Rush."},
    {u"Throwing", u"Link remembers how to aim a throw.\nHold R to throw a weapon,\nor whatever he is carrying.", "Weapon_Sword_051",
     "You do not yet remember how to throw."},
    {u"Archery", u"Link remembers how to draw a bow.\nHold ZR to aim,\nand let go to shoot.", "Weapon_Bow_001", "You do not yet remember how to use a bow."},
    {u"Fast Travel", u"The Sheikah Slate remembers the way.\nPick a shrine or a tower on the map\nto travel there.", "Obj_DRStone_Get",
     "You do not yet remember how to travel fast."},
    {u"Riding", u"Link remembers how to sit in a saddle.\nHe can ride horses and other animals,\nand cross the water on Sidon's back.", "GameRomHorseSaddle_00",
     "You do not yet remember how to ride."},
    {u"Swimming", u"Link remembers how to stay afloat.\nDeep water no longer\npulls him under.", "Armor_006_Head", "You do not yet remember how to swim."},
    {u"Bullet Time", u"Link remembers how to hold his breath.\nDraw a bow in mid-air\nand time slows down.", "Weapon_Bow_017",
     "You do not yet remember how to slow time."},
    {u"Charged Attack", u"Link remembers how to gather his strength.\nHold Y with a weapon in hand,\nthen let go to strike.", "Weapon_Lsword_001",
     "You do not yet remember how to charge an attack."},
    {u"Using Shields", u"Link's arm remembers the weight of a shield.\nHold ZL to guard with the one you wear,\nor surf on it.", "Weapon_Shield_001",
     "You do not yet remember how to use a shield."},
    {u"Using Weapons", u"Link's hands remember their training.\nPress Y to draw the weapon you wear,\nand to attack with it.", "Weapon_Sword_001",
     "You do not yet remember how to use a weapon."},
    {u"Eating", u"Link remembers what his stomach is for.\nHe can eat food and drink elixirs\nfrom his inventory.", "Item_Fruit_A",
     "You do not yet remember how to eat."},
    {u"Wearing Armor", u"Link remembers how to put on armor.\nWhat he has found so far\ncan be worn from now on.", "Armor_001_Upper",
     "You do not yet remember how to wear armor."},
    {u"Cooking", u"Link remembers the joy of cooking.\nHold ingredients next to a lit pot\nto make a meal of them.", "Item_Cook_A_01",
     "You do not yet remember how to cook."},
    {u"Soul of Revali", u"The Rito Champion's soul is free again,\nand so is Vah Medoh.\nIt will stand by you against Ganon.", "Weapon_Bow_028", nullptr},
    {u"Soul of Mipha", u"The Zora Champion's soul is free again,\nand so is Vah Ruta.\nIt will stand by you against Ganon.", "Weapon_Spear_050", nullptr},
    {u"Soul of Daruk", u"The Goron Champion's soul is free again,\nand so is Vah Rudania.\nIt will stand by you against Ganon.", "Weapon_Lsword_054", nullptr},
    {u"Soul of Urbosa", u"The Gerudo Champion's soul is free again,\nand so is Vah Naboris.\nIt will stand by you against Ganon.", "Weapon_Sword_052", nullptr},
    {u"Weapon Slot Up", u"A blessing from the forest.\nEach one of these makes room\nfor one more weapon.", "Weapon_Sword_002", nullptr},
    {u"Bow Slot Up", u"A blessing from the forest.\nEach one of these makes room\nfor one more bow.", "Weapon_Bow_002", nullptr},
    {u"Shield Slot Up", u"A blessing from the forest.\nEach one of these makes room\nfor one more shield.", "Weapon_Shield_003", nullptr},
};
inline constexpr unsigned kOwnItemCount = sizeof(kOwnItems) / sizeof(kOwnItems[0]);
static_assert(kHintItem + kOwnItemCount == kItemCount && kFirstAbility == kHintItem + 1 && kFirstSoul == kFirstAbility + kAbilityCount &&
              kFirstSoul + kSoulCount == kFirstSlot && kFirstSlot + kSlotCount == kItemCount);

inline constexpr bool IsOwn(unsigned item) { return item >= kHintItem && item < kItemCount; }
inline constexpr bool IsAbility(unsigned item) { return item >= kFirstAbility && item < kFirstSoul; }
inline constexpr bool IsSoul(unsigned item) { return item >= kFirstSoul && item < kFirstSlot; }
inline constexpr bool IsSlot(unsigned item) { return item >= kFirstSlot && item < kItemCount; }
inline constexpr uint16_t AbilityItem(Ability a) { return static_cast<uint16_t>(kFirstAbility + static_cast<unsigned>(a)); }
inline constexpr const OwnItem& Own(unsigned item) { return kOwnItems[item - kHintItem]; }
inline Str<32> OwnName(unsigned item) {                 // plain ASCII, all of them
    Str<32> s;
    for (const char16_t* c = Own(item).name; *c; ++c) s.Ch(static_cast<char>(*c));
    return s;
}

// The own item an actor name stands for, -1: none. Called for every lookup in the
// game, and all of ours start with "Obj_".
inline int FindOwn(const char* actor) {
    if (!actor || actor[0] != 'O' || actor[1] != 'b' || actor[2] != 'j' || actor[3] != '_') return -1;
    for (unsigned i = kHintItem; i < kItemCount; ++i) if (Eq(actor, kItemNames[i])) return static_cast<int>(i);
    return -1;
}

// People speak like this while Link can't talk (talk.hpp). The labels of these texts
// are kBabbleLabel and a digit.
inline constexpr const char* kBabbleLabel = "RandoTalk";
inline constexpr const char16_t* kBabble[] = {
    u"#%&! ?@*~ $+=/ %#&@ !?", u"@$# &*% ~+? #!/= *&% $...", u"%!~ #@& +*$? /=#% &!!", u"?#* $%@! ~&= +/# %?*",
    u"&@+ =/%# !*? $~# @%& ?!", u"*#$ ~@! %&+ /?=# $@...", u"!%& #*~ @$?+ =&# /%!", u"$?/ @&# *!%~ +#= &@?",
};
inline constexpr unsigned kBabbleCount = sizeof(kBabble) / sizeof(kBabble[0]);

inline constexpr const char16_t* kShortBabble[] = {u"#%&!", u"@$# ?", u"~+?!", u"%!~ #"};     // in the place of short texts: names, choices
// Sidon, while Link can't ride (kBabbleLabel and an R).
inline constexpr const char16_t* kNoRide = u"But wait... You do not know how to\nride, do you? Come back once you\nhave learned it, and climb on!";

// The text of one of our labels: "<item>_Name", "<item>_Desc" or a kBabbleLabel. Null: not ours.
inline const char16_t* FindText(const char* label) {
    if (!label) return nullptr;
    if (StartsWith(label, kBabbleLabel)) {
        const char* n = label + Len(kBabbleLabel);
        if (Eq(n, "R")) return kNoRide;
        return *n >= '0' && *n < static_cast<char>('0' + kBabbleCount) && !n[1] ? kBabble[*n - '0'] : nullptr;
    }
    if (!StartsWith(label, "Obj_")) return nullptr;
    for (unsigned i = kHintItem; i < kItemCount; ++i) {
        if (!StartsWith(label, kItemNames[i])) continue;
        const char* rest = label + Len(kItemNames[i]);
        if (Eq(rest, "_Name")) return Own(i).name;
        if (Eq(rest, "_Desc")) return Own(i).desc;
    }
    return nullptr;
}

}  // namespace Rando
