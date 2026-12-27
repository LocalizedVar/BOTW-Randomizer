"""Generate the in-game chest table header from datagen/out/chests_190.json, and the chests of
the DLC from chests_dlc.json next to it (gen_dlc_chests.py).

Usage: python -I gen_chest_table.py <chests.json> <out chest_table.hpp>

One entry per distinct HashId (the Divine Beast units exist twice, as
*_Static and *_Static_NoGrudgeMerge, with identical chests). Entries are sorted
by HashId so the game can binary-search them. Flags:
  kFixed      the chest keeps its vanilla item (progression keys, quest items)
  kParaglider the chest may receive the Paraglider: on the Great Plateau and
              indestructible (not a wooden chest, which bombs and fire break,
              and not an enemy-camp chest, which only appears once the camp
              is cleared)
  kShrine     inside a shrine (a DungeonNNN map unit)
  kBeast      inside a Divine Beast (a Remains* map unit, or Vah Ruta's
              Set_Dungeon_RemainsWater)
  kBreakable  a wooden chest: fire and bombs destroy it
  kAbility    may hold one of Link's abilities (generate.hpp): a plain iron or stone
              chest out in the world or in a shrine that is simply there. Not one that
              something else makes appear or keeps in ice, that burns, or in a Divine Beast,
              which can't be entered again. What a shrine takes is in needs_table.hpp
  kFirst      the two chests in the Shrine of Resurrection
  kWarm       kAbility, on the Great Plateau and not in its cold part. That is all of Mount
              Hylia and the River of the Dead: area 47 of Ecosystem/FieldMapArea.sbeco; the
              rest is area 46
  kNeedsArmor kAbility, but Link needs armor to get there: on Death Mountain where he catches
              fire (the areas with the climate EldinClimateLv1 or Lv2 in
              Ecosystem/AreaData.sbyml), and in Gerudo Town, which lets no man in
  kDlc        only there with the DLC installed; kMaster, kTrial: see gen_dlc_chests.py. The
              Final Trial counts as a Divine Beast. None of them ever holds anything needed
`shrine` is the number of the shrine a chest is in, or kNoShrine.
The rewards that are not in chests (spirit orbs, heart and stamina vessels, the
champions' abilities, Korok seeds) are in the item list too, at kSpecials, and
so are the ores, foods and monster parts that fill up the pool (kFillers: the
enemy drops of enemy_table.hpp).
The shuffle itself runs in game from the seed (rando/placement.hpp); shuffle.py
mirrors it offline to print a spoiler.
"""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_quest_table import QUESTS  # noqa: E402

# Items that stay where they are. KeySmall opens doors inside its own shrine;
# moving it can lock the shrine. The others are one-off quest/collab items or
# an actor name that does not look like a normal item ("IceArrow").
FIXED_ITEMS = {'KeySmall', 'Obj_Maracas', 'Obj_Armor_115_Head', 'IceArrow'}
PARAGLIDER = 'PlayerStole2'
# Rewards that are only a number or an ability, in the order placement.hpp names them.
SPECIALS = ['Obj_DungeonClearSeal', 'Obj_HeartUtuwa_A_01', 'Obj_StaminaUtuwa_A_01',
            'Obj_HeroSoul_Rito', 'Obj_HeroSoul_Zora', 'Obj_HeroSoul_Goron', 'Obj_HeroSoul_Gerudo', 'Obj_KorokNuts']
# The randomizer's own items (rando/own_items.hpp). Last, so that the other numbers stay
# as they are: the Gossip Shard, Link's abilities, the souls of the Champions.
HINT_ITEM = 'Obj_HintStone'
ABILITIES = ['Obj_Ability_' + n for n in ('Climb', 'Talk', 'Jump', 'Sprint', 'Crouch', 'Whistle', 'Parry', 'Flurry', 'Throw', 'Bow', 'Travel',
                                          'Ride', 'Swim', 'Bullet', 'Charge', 'Shield', 'Weapon', 'Eat', 'Armor', 'Cook')]
SOULS = ['Obj_Soul_' + n for n in ('Revali', 'Mipha', 'Daruk', 'Urbosa')]
SLOTS = ['Obj_Slot_' + n for n in ('Weapon', 'Bow', 'Shield')]
OWN = [HINT_ITEM] + ABILITIES + SOULS + SLOTS
# The abilities the Champions' Ballad makes stronger, in the order of SPECIALS.
BOOSTS = ['Obj_DLC_HeroSoul_' + n for n in ('Rito', 'Zora', 'Goron', 'Gerudo')]
MASTER_SWORD = 'Weapon_Sword_070'
# Every weapon, bow and shield of the game that no chest holds: from enemies, from the ground, from an
# amiibo, from a shop. 502 is the One-Hit Obliterator. What isn't here has no name or no use: the
# Master Swords of cutscenes and trials (080, 081, 500, 501, 503), and test objects.
NEW_WEAPONS = [f'Weapon_{c}_{n}' for c, ns in (
    ('Bow', '004 006 009 011 023 026 027 030 032 038 071 072'),
    ('Lsword', '004 005 006 010 011 012 013 014 015 016 017 018 019 020 023 032 038 045 057 059 060'),
    ('Shield', '001 004 005 006 007 008 009 013 014 015 016 017 021 038 040 057'),
    ('Spear', '004 005 006 007 008 009 010 011 012 013 014 015 016 017 018 021 022 023 036 049'),
    ('Sword', '004 005 007 008 009 013 014 015 016 017 018 019 020 021 022 023 040 044 057 058 059 502'),
) for n in ns.split()]
# The hut the Old Man lives in: that chest comes and goes with his quests.
NOT_FOR_PARAGLIDER = {4141537481}
FIRST_CHESTS = {1122331722, 1335244483}      # Shrine of Resurrection: the old shirt and trousers
WARM_CHESTS = {0x386f5e5b, 0x38acfcef, 0x4e44ed23, 0x68be4d6a, 0xa2a08719, 0xa6c8694c, 0xb6978c9b}
ARMOR_CHESTS = {0x1fcc3f39, 0x243bfece, 0x4eb5c2a4, 0x6b98d275, 0x77cca592, 0x7b576534, 0x812738ce, 0x90c8e74b, 0xa1fbea85, 0xa657edfb,
               0xeb7fd2de, 0xf30dddd7, 0xff88e274,
               0x896a8925}      # Gerudo Town
PARAGLIDER_CHEST_KINDS = {'TBox_Field_Iron', 'TBox_Field_Stone', 'TBox_Dungeon_Iron', 'TBox_Dungeon_Stone'}
SOLID_KINDS = PARAGLIDER_CHEST_KINDS | {'TBox_Field_Iron_NoReaction_Aoc', 'TBox_Dungeon_Iron_FinalTrial'}

RANDO = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'rando')


def fillers():
    """[(item, weight)]: EnemyTable::kDrops, in its order."""
    text = open(os.path.join(RANDO, 'enemy_table.hpp'), encoding='utf-8').read()
    return [(n, int(w)) for n, w in re.findall(r'\{"(\w+)", (\d+)\}', text[text.index('kDrops[kDropCount]'):])]

# enum Flags of chest_table.hpp, in its order.
FIXED, PARA, SHRINE, BEAST, BREAKABLE, ABILITY, FIRST, WARM, NEEDS_ARMOR, DLC, MASTER, TRIAL, LATER = (1 << i for i in range(13))


def load(path):
    rows = json.load(open(path))
    by_hash = {}
    for r in rows:
        h = r['hash_id']
        if h in by_hash:
            assert by_hash[h]['drop_actor'] == r['drop_actor'], h
            by_hash[h]['paraglider_eligible'] |= r['paraglider_eligible']
            continue
        by_hash[h] = dict(r)
    for r in json.load(open(os.path.join(os.path.dirname(path), 'chests_dlc.json'))):
        assert r['hash_id'] not in by_hash
        by_hash[r['hash_id']] = dict(r, paraglider_eligible=False)
    return [by_hash[h] for h in sorted(by_hash)]


# What came after 1.0.0 without the DLC: the chests with the Switch shirt, the Xenoblade 2 set and
# two more, and the actors of ours that 1.0.0 doesn't know (compared with its own files, 2026-12-25).
LATER_CHESTS = {473644037, 696414052, 759164510, 1367988891, 3715709569, 4093217196}
LATER_ITEMS = ['Armor_170_Upper', *(f'Armor_171_{p}' for p in ('Head', 'Lower', 'Upper')), 'Armor_172_Head', 'Armor_173_Head',
               *(f'Armor_174_{p}' for p in ('Head', 'Lower', 'Upper')), 'Armor_175_Upper', 'Armor_176_Head', 'Armor_177_Head', 'Armor_178_Head',
               *(f'Armor_{n}_{p}' for n in (179, 180, 185) for p in ('Head', 'Lower', 'Upper')), 'GameRomHorseReins_10', 'GameRomHorseSaddle_10',
               *(f'Obj_DLC_HeroSoul_{n}' for n in ('Gerudo', 'Goron', 'Rito', 'Zora')), 'Weapon_Sword_502']


def build(path):
    chests = load(path)
    items = sorted({c['drop_actor'] for c in chests} | {PARAGLIDER} | set(SPECIALS) | {n for n, _ in fillers()})
    items = sorted(set(items) | set(BOOSTS) | set(NEW_WEAPONS) | {MASTER_SWORD} | {q[1] for q in QUESTS}) + OWN
    index = {n: i for i, n in enumerate(items)}
    group = {None: 0, 'field': DLC, 'master': DLC | MASTER, 'trial': DLC | TRIAL}
    out = []
    for c in chests:
        glide = c['paraglider_eligible'] and c['actor'] in PARAGLIDER_CHEST_KINDS and c['hash_id'] not in NOT_FOR_PARAGLIDER
        flags = group[c.get('group')]
        for flag, yes in ((FIXED, c['drop_actor'] in FIXED_ITEMS), (PARA, glide), (SHRINE, c['unit'].startswith('Dungeon')),
                          (BEAST, c['unit'].startswith(('Remains', 'Set_Dungeon_Remains', 'FinalTrial'))), (BREAKABLE, c['actor'] not in SOLID_KINDS),
                          (FIRST, c['hash_id'] in FIRST_CHESTS), (WARM, c['hash_id'] in WARM_CHESTS), (NEEDS_ARMOR, c['hash_id'] in ARMOR_CHESTS),
                          (LATER, c['hash_id'] in LATER_CHESTS)):
            if yes:
                flags |= flag
        if not flags & (DLC | FIXED | BEAST) and c['actor'] in PARAGLIDER_CHEST_KINDS and not c['linked_by']:
            flags |= ABILITY
        # What it takes to get there is only asked of places for abilities out in the world.
        assert not flags & (WARM | NEEDS_ARMOR) or flags & (ABILITY | SHRINE) == ABILITY
        out.append((c['hash_id'], index[c['drop_actor']], flags, c))
    return items, out


def lying_weapons():
    """What may lie around or be held by an enemy: all of them but for the One-Hit Obliterator, the Bow of Light and the Master Sword."""
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'out', 'chests_190.json')
    return sorted(({c['drop_actor'] for c in load(here) if c['drop_actor'].startswith('Weapon_')} | set(NEW_WEAPONS)) - {MASTER_SWORD, 'Weapon_Sword_502', 'Weapon_Bow_071'})


def dlc_items(items, rows):
    """Indices of the items that only the DLC has. Not its weapons: those are in everyone's game."""
    base = {r[1] for r in rows if not r[2] & DLC} | {items.index(n) for n in [PARAGLIDER] + SPECIALS + [f for f, _ in fillers()]}
    return sorted({i for i in {r[1] for r in rows} - base if not items[i].startswith('Weapon_')} | {items.index(n) for n in BOOSTS})


def main():
    src, dst = sys.argv[1], sys.argv[2]
    items, rows = build(src)
    L = ['#pragma once',
         '// GENERATED by datagen/gen_chest_table.py from the 1.9.0 RomFS map units.',
         '// Do not edit by hand.',
         '#include <cstdint>',
         '',
         'namespace Rando::ChestTable {',
         '',
         'enum : uint16_t { kFixed = 1, kParaglider = 2, kShrine = 4, kBeast = 8, kBreakable = 16, kAbility = 32, kFirst = 64, kWarm = 128, kNeedsArmor = 256,',
         '                 kDlc = 512, kMaster = 1024, kTrial = 2048, kLater = 4096 };                       // kLater: not in 1.0.0',
         f'inline constexpr unsigned kItemCount = {len(items)};',
         f'inline constexpr unsigned kChestCount = {len(rows)};',
         f'inline constexpr uint16_t kParagliderItem = {items.index(PARAGLIDER)};',
         '// Spirit orb, heart vessel, stamina vessel, Revali, Mipha, Daruk, Urbosa, Korok seed.',
         f'inline constexpr uint16_t kSpecials[{len(SPECIALS)}] = {{{", ".join(str(items.index(n)) for n in SPECIALS)}}};',
         '// The randomizer\'s own items, see own_items.hpp. All from kHintItem on are.',
         f'inline constexpr uint16_t kHintItem = {items.index(HINT_ITEM)};',
         f'inline constexpr uint16_t kFirstAbility = {items.index(ABILITIES[0])}, kFirstSoul = {items.index(SOULS[0])}, kFirstSlot = {items.index(SLOTS[0])};',
         f'inline constexpr unsigned kAbilityCount = {len(ABILITIES)}, kSoulCount = {len(SOULS)}, kSlotCount = {len(SLOTS)};',
         '// What the Champions\' Ballad gives: Revali, Mipha, Daruk, Urbosa.',
         f'inline constexpr uint16_t kBoosts[{len(BOOSTS)}] = {{{", ".join(str(items.index(n)) for n in BOOSTS)}}};',
         f'inline constexpr uint16_t kMasterSword = {items.index(MASTER_SWORD)};',
         '',
         'inline constexpr const char* kItemNames[kItemCount] = {']
    L += [f'    "{n}",  // {i}' for i, n in enumerate(items)]
    fill = fillers()
    L += ['};', '', '// Ores, foods and monster parts, by index in kItemNames. The weight falls with the price.',
          'struct Filler { uint16_t item; uint8_t weight; };', f'inline constexpr Filler kFillers[{len(fill)}] = {{']
    L += ['    ' + ' '.join(f'{{{items.index(n)}, {w}}},' for n, w in fill[i:i + 10]) for i in range(0, len(fill), 10)]
    only = dlc_items(items, rows)
    L += ['};', '', '// Items that only the DLC has.', f'inline constexpr uint16_t kDlcItems[{len(only)}] = {{{", ".join(map(str, only))}}};']
    later = sorted(items.index(n) for n in LATER_ITEMS)
    assert not [c for _, i, f, c in rows if i in later and not f & (DLC | LATER) and items[i] != 'Weapon_Sword_502']
    L += ['// Items that version 1.0.0 of the game doesn\'t know, those of the DLC among them.', f'inline constexpr uint16_t kLaterItems[{len(later)}] = {{{", ".join(map(str, later))}}};']
    L += ['', 'inline constexpr uint8_t kNoShrine = 255;',
          'struct Entry { uint32_t hash; uint16_t item, flags; uint8_t shrine; };',
          '// Sorted by hash. Comment: map unit, position, vanilla item.',
          'inline constexpr Entry kChests[kChestCount] = {']
    for h, it, fl, c in rows:
        x, y, z = c['pos']
        L.append(f'    {{ {h}u, {it}, {fl}, {int(c["unit"][7:10]) if fl & 4 else 255} }},  // {c["unit"]} ({x:.0f},{y:.0f},{z:.0f}) {c["drop_actor"]}')
    L += ['};', '', '}  // namespace Rando::ChestTable', '']
    open(dst, 'w', newline='\n').write('\n'.join(L))
    print(f'{len(rows)} chests, {len(items)} item names, '
          f'{sum(1 for r in rows if r[2] & 1)} fixed, {sum(1 for r in rows if r[2] & 2)} Paraglider-eligible, '
          f'{sum(1 for r in rows if r[2] & 4)} shrine, {sum(1 for r in rows if r[2] & 8)} Divine Beast, {sum(1 for r in rows if r[2] & 16)} breakable, '
          f'{sum(1 for r in rows if r[2] & DLC)} of the DLC with {len(only)} new items, '
          f'{sum(1 for r in rows if r[2] & ABILITY)} for abilities ({sum(1 for r in rows if r[2] & (ABILITY | SHRINE) == ABILITY | SHRINE)} in shrines), {sum(1 for r in rows if r[2] & 34 == 34)} of them on the Great Plateau -> {dst}')


if __name__ == '__main__':
    main()
