"""Generate rando/loose_table.hpp (weapons, arrows, ores and food lying around,
and what grows in the wild) and rando/korok_table.hpp (the 900 hidden Koroks).

Usage: python -I gen_loose_table.py <romfs dir> <out loose_table.hpp> <out korok_table.hpp>

Only facts from the game's files go in: map object ids, actor names, and what
kind of place each one is. What lies there instead is decided in game from the
seed (rando/loose_items.hpp).

Left out (they stay what they were):
  - the Master Sword, the Bow of Light, and the Ceremonial Trident a quest needs
  - the Test of Wood's sword, shield and bow: the trial checks for them
  - every shock arrow: a main quest has Link collect them
  - shop goods, rupees and food that belong to minigames, camps or cutscenes
  - fruit that is part of a Korok puzzle, and gardens somebody guards

Plants, mushrooms, fruit and eggs are grouped into patches: everything of one
kind within the same 200 m square becomes the same thing. A tree's fruit stays
alike, and the game never has to load dozens of different things at once.
"""
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from formats import Sarc, byml_load, yaz0_decompress  # noqa: E402
from gen_chest_places import Beco, landmarks, nearest  # noqa: E402
from scan_maps import units  # noqa: E402
from shuffle import english_names  # noqa: E402
from gen_chest_table import lying_weapons  # noqa: E402

KEEP = {'Weapon_Sword_070', 'Weapon_Bow_071', 'Weapon_Spear_049'}
CLASSES = ('Weapon_Sword_', 'Weapon_Lsword_', 'Weapon_Spear_', 'Weapon_Bow_', 'Weapon_Shield_')
ARROWS, SMALL, STUFF = 5, 6, 7
STUFF_FAMILIES = ('Item_Boiled', 'Item_Chilled', 'Item_Enemy_', 'Item_FishGet', 'Item_Material', 'Item_Meat', 'Item_MushroomGet', 'Item_Ore',
                  'Item_Roast')
NATURAL = ('Item_Material_04', 'Item_Enemy_Put')        # bird eggs, Octo Balloons tied to rafts
# Bundles with a name of their own. Shock arrows are fine to find, just not to lose.
BUNDLES = ('Obj_ArrowBundle_A_01', 'Obj_ArrowBundle_A_02', 'Obj_FireArrow_A_02', 'Obj_FireArrow_A_03', 'Obj_IceArrow_A_02', 'Obj_IceArrow_A_03',
           'Obj_ElectricArrow_A_02', 'Obj_ElectricArrow_A_03', 'Obj_BombArrow_A_02', 'Obj_BombArrow_A_03')
SAME, HOT, WILD, HANGS = 1, 2, 4, 8
GROWS = ('Item_Plant_', 'Item_PlantGet', 'Item_Mushroom_', 'Item_Fruit_', 'Item_Material_04')
PATCH = 200


def kind_of(a):
    for i, c in enumerate(CLASSES):
        if a.startswith(c):
            return i
    if a.startswith('Obj_ArrowNormal'):
        return SMALL
    if a.startswith(('Obj_ArrowBundle', 'Obj_FireArrow', 'Obj_IceArrow', 'Obj_BombArrow', 'Obj_ElectricArrow')):
        return ARROWS
    if a.startswith(STUFF_FAMILIES) and not a.startswith(NATURAL):
        return STUFF
    return None


def main():
    romfs, dst, dst2 = sys.argv[1:4]
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup.pack'), 'rb').read())
    climate_of = {r['AreaNumber']: r.get('Climate') for r in byml_load(yaz0_decompress(boot['Ecosystem/AreaData.sbyml']))}
    area = Beco(yaz0_decompress(boot['Ecosystem/FieldMapArea.sbeco']))
    tower = Beco(yaz0_decompress(boot['Ecosystem/MapTower.sbeco']))
    info = {a['name']: a for a in byml_load(open(os.path.join(romfs, 'Actor', 'ActorInfo.product.sbyml'), 'rb').read())['Actors']}
    packs = set(os.listdir(os.path.join(romfs, 'Actor', 'Pack')))
    names = english_names(romfs)
    marks = landmarks(romfs)[2]

    seen, spots, why, pool = set(), [], Counter(), {}
    patches, koroks = {}, []
    for _src, name, data in units(romfs):
        unit = name.rsplit('/', 1)[-1]
        if '/MainField/' not in '/' + name or unit[1:2] != '-':
            continue
        root = byml_load(data)
        objs = root.get('Objs', []) if isinstance(root, dict) else []
        actor = {o['HashId']: o['UnitConfigName'] for o in objs}
        into = {}
        for o in objs:
            for lk in o.get('LinksToObj', []):
                into.setdefault(lk['DestUnitHashId'], []).append((lk['DefinitionName'], o['UnitConfigName']))
        for o in objs:
            a, h, p = o['UnitConfigName'], o['HashId'], o.get('!Parameters', {})
            grows, korok = a.startswith(GROWS), a.startswith('Npc_HiddenKorok')
            enemy, kind = a.startswith('Enemy_'), STUFF if grows else kind_of(a)
            if h in seen or not enemy and not korok and kind is None:
                continue
            seen.add(h)
            x, y, z = (o['Translate'][k] for k in 'XYZ') if isinstance(o['Translate'], dict) else o['Translate']
            hot = climate_of[area.at(x, z)] in ('EldinClimateLv1', 'EldinClimateLv2')
            if korok:
                koroks.append((h, (x, y, z)))
                continue
            if enemy:
                if not a.startswith(('Enemy_Guardian', 'Enemy_Assassin')):
                    for k in range(1, 6):
                        w = p.get(f'EquipItem{k}')
                        if isinstance(w, str) and w.startswith(CLASSES):
                            pool[w] = pool.get(w, False) or hot
                continue
            weapon = kind < ARROWS
            if weapon and a not in KEEP:
                pool[a] = pool.get(a, False) or hot
            out = [(lk['DefinitionName'], actor.get(lk['DestUnitHashId'], '')) for lk in o.get('LinksToObj', [])]
            inn = into.get(h, [])
            if grows:
                if ('UniqueName' in o or any(d not in ('SyncLink', 'BAndSCs', 'FixedCs') for d, _ in out) or
                        any((d, n) != ('BasicSig', 'LinkTagOr') and d != 'Delete' for d, n in inn)):
                    why['wild, but part of something'] += 1
                    continue
                hangs = any(d != 'SyncLink' for d, _ in out)
                named = a if a in names else info[a].get('systemSameGroupActorName') or a
                patches.setdefault((named, hangs, hot, x // PATCH, z // PATCH), []).append((h, (x, y, z)))
                continue
            reason = ('one of a kind' if a in KEEP else 'shock arrow' if a.startswith('Obj_ElectricArrow') else
                      'for sale' if any(d == 'ForSale' for d, _ in out) else 'used by an event' if 'UniqueName' in o else
                      'Test of Wood' if ('ChangeAtnSig', 'LinkTagOr') in out else
                      'part of a scene' if not weapon and (inn or any(d != 'SyncLink' for d, _ in out)) else None)
            if reason:
                why[reason] += 1
                continue
            same = weapon and (p.get('EnemyOwnItem') or any(d == 'FixedCs' for d, _ in out) or any(d == 'Reference' for d, _ in inn))
            spots.append((h, a, (SAME if same else 0) | (HOT if hot else 0), (x, y, z)))
    spots.sort()
    koroks.sort()
    assert len(koroks) == 900, len(koroks)
    wild = []           # like a spot: (first hash, actor, flags, first position), its members
    for (a, hangs, hot, _cx, _cz), members in patches.items():
        members.sort()
        wild.append((members[0][0], a, WILD | (HANGS if hangs else 0) | (HOT if hot else 0), members[0][1], [m[0] for m in members]))
    wild.sort()

    pool = {w: b for w, b in pool.items() if info.get(w, {}).get('bfres') and w + '.sbactorpack' in packs and w in names and w not in KEEP}
    for b in BUNDLES:
        assert b in names and b + '.sbactorpack' in packs, b
    gear = [(w, kind_of(w), pool[w], 1) for w in sorted(pool)] + [(b, ARROWS, False, 1) for b in BUNDLES]
    gear += [(w, kind_of(w), False, 2) for w in lying_weapons() if w not in pool]
    have = {g[0] for g in gear}
    gear += [(a, STUFF if kind_of(a) is None else kind_of(a), False, 0) for a in sorted({s[1] for s in spots + wild} - have)]
    gear.sort(key=lambda g: (g[1], g[0]))
    index = {g[0]: i for i, g in enumerate(gear)}
    for c in range(5):
        assert any(g[1] == c and g[2] for g in gear), c      # something for hot places in every class

    near = [nearest(marks, s[3][0], s[3][2]) for s in spots]
    near_wild = [nearest(marks, w[3][0], w[3][2]) for w in wild]
    near_korok = [nearest(marks, p[0], p[2]) for _h, p in koroks]
    labels = sorted(set(near + near_wild + near_korok))
    place = {n: i for i, n in enumerate(labels)}
    L = ['#pragma once', '// GENERATED by datagen/gen_loose_table.py from the 1.9.0 RomFS. Do not edit by hand.', '#include <cstdint>', '',
         'namespace Rando::LooseTable {', '',
         '// 0-4 as Enemies::Class, then arrow bundles, single arrows, and ores, food and monster parts.',
         'enum Kind : uint8_t { kArrows = 5, kSmall = 6, kStuff = 7 };',
         '// hot: seen near Death Mountain. given: may turn up somewhere new, 2: from logic 14 on; the rest only name what lay there.',
         f'inline constexpr unsigned kGearCount = {len(gear)};',
         'struct Gear { const char* name; uint8_t kind; bool hot; uint8_t given; };', 'inline constexpr Gear kGear[kGearCount] = {']
    L += [f'    {{"{a}", {k}, {str(h).lower()}, {g}}},  // {names.get(a, "-")}'.encode('ascii', 'replace').decode() for a, k, h, g in gear]
    L += ['};', '', '// kSameKind: enemies pick it up, it hangs on a wall or is frozen in ice, so only the same kind of thing fits.',
          '// kWild: a patch of something that grows. kHangs: it hangs from a tree.',
          'enum : uint8_t { kSameKind = 1, kHot = 2, kWild = 4, kHangs = 8 };', f'inline constexpr unsigned kSpotCount = {len(spots)};',
          '// was: index in kGear. place, region: as in chest_places.hpp. Sorted by hash.',
          'struct Spot { uint32_t hash; uint16_t was; uint8_t flags, region; uint16_t place; int16_t x, y, z; uint8_t count; };',
          'inline constexpr Spot kSpots[kSpotCount] = {']
    row = lambda h, a, f, p, n, k: f'    {{ {h}u, {index[a]}, {f}, {tower.at(p[0], p[2])}, {place[n]}, {p[0]:.0f}, {p[1]:.0f}, {p[2]:.0f}, {k} }},'
    L += [row(h, a, f, p, n, 1) for (h, a, f, p), n in zip(spots, near)]
    assert max(len(w[4]) for w in wild) < 256
    L += ['};', '', f'// Patches of things that grow, {PATCH} m across at most: hash and position of one of them, and how many.',
          f'inline constexpr unsigned kPatchCount = {len(wild)};', 'inline constexpr Spot kPatches[kPatchCount] = {']
    L += [row(h, a, f, p, n, len(m)) for (h, a, f, p, m), n in zip(wild, near_wild)]
    members = sorted((h, i) for i, w in enumerate(wild) for h in w[4])
    L += ['};', '// Every single one of them and its patch, sorted by hash.', f'inline constexpr unsigned kMemberCount = {len(members)};',
          'struct Member { uint32_t hash; uint16_t patch; };', 'inline constexpr Member kMembers[kMemberCount] = {']
    L += ['    ' + ' '.join(f'{{{h}u, {i}}},' for h, i in members[k:k + 6]) for k in range(0, len(members), 6)]
    L += ['};', '', f'inline constexpr unsigned kPlaceCount = {len(labels)};', '// Labels in StaticMsg/LocationMarker.msbt.',
          'inline constexpr const char* kPlaceLabels[kPlaceCount] = {'] + [f'    "{n}",' for n in labels]
    L += ['};', '', '}  // namespace Rando::LooseTable', '']
    open(dst, 'w', newline='\n').write('\n'.join(L))
    K = ['#pragma once', '// GENERATED by datagen/gen_loose_table.py from the 1.9.0 RomFS. Do not edit by hand.', '#include <cstdint>', '',
         'namespace Rando::KorokTable {', '',
         '// The hidden Koroks, sorted by map object id. place: index in LooseTable::kPlaceLabels. region: as in chest_places.hpp.',
         f'inline constexpr unsigned kKorokCount = {len(koroks)};',
         'struct Korok { uint32_t hash; uint16_t place; uint8_t region; int16_t x, y, z; };', 'inline constexpr Korok kKoroks[kKorokCount] = {']
    K += [f'    {{ {h}u, {place[n]}, {tower.at(p[0], p[2])}, {p[0]:.0f}, {p[1]:.0f}, {p[2]:.0f} }},' for (h, p), n in zip(koroks, near_korok)]
    open(dst2, 'w', newline='\n').write('\n'.join(K + ['};', '', '}  // namespace Rando::KorokTable', '']))
    print(f'{len(members)} wild things in {len(wild)} patches ({sum(1 for w in wild if w[2] & HANGS)} hanging), {len(koroks)} Koroks')
    print(f'{len(spots)} loose items can change, {sum(why.values())} stay: {dict(why)} -> {dst}')
    print('kinds', dict(Counter(gear[index[s[1]]][1] for s in spots)), 'same kind only', sum(s[2] & SAME for s in spots), 'hot', sum(1 for s in spots if s[2] & HOT))
    print('pool', dict(Counter(g[1] for g in gear if g[3])), 'hot', dict(Counter(g[1] for g in gear if g[2])))
    print('not in the pool', [(g[0], names.get(g[0])) for g in gear if not g[3]])
    print('weapons', [names[g[0]] for g in gear if g[1] < 5])


if __name__ == '__main__':
    main()
