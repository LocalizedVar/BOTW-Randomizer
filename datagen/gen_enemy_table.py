"""Generate rando/enemy_table.hpp: enemy spawns, weapons and drops.

Usage: python -I gen_enemy_table.py <romfs dir> <out enemy_table.hpp>

Only facts from the game's files go in: map object ids, actor names, and what
kind of place each spawn is. Which enemy appears where is decided in game from
the seed (rando/enemies.hpp).

There are two sets of rules, and so two descriptions of a spawn.

`old`, for runs from before 1.2.0. A spawn was left out when something else depended on it or
another enemy couldn't live there: riders, named monsters (Kilton counts them), Guardians, Yiga,
bosses, dragons, night-only skeletons and Keese, enemies on walls or cliffs, the shock-arrow
Lizalfos of the Zora quest, and anything standing in water. The first two lists of the table are
exactly those of 1.1.1: nothing may be added to them or taken away.

`kind`, since 1.2.0: every enemy there is, out in the world, in shrines, Divine Beasts and the Trial
of the Sword. classify() says what kind of place each one has, and stays() which are left alone.

The spawns that only exist with the DLC come after the others in both pairs of lists: mostly
those of Master Mode (IsHardModeActor), on rafts in the sky, where nothing huge fits.
"""
import functools
import json
import os
import struct
import sys
from collections import Counter
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from formats import Sarc, byml_load, dlc_romfs, yaz0_decompress  # noqa: E402
from gen_chest_table import lying_weapons  # noqa: E402
from gen_chest_places import BEASTS, Beco, GREAT_PLATEAU, TRIAL, landmarks, nearest  # noqa: E402
from scan_maps import units  # noqa: E402
from shuffle import english_names  # noqa: E402

GROUND, GUARD, AIR = 0, 1, 2
HOT, NO_BIG, ARMED, SHUFFLE_ONLY = 16, 32, 256, 1 << 14
# In the order of kSpecies in rando/enemies.hpp (the PC test checks it).
SPECIES = ['Bokoblin', 'Moriblin', 'Lizalfos', 'Lizalfos_Fire', 'Lizalfos_Ice', 'Lizalfos_Electric', 'Moriblin_Senior_Volcano',
           'Bokoblin_Bone_Junior_AllDay', 'Wizzrobe_Fire', 'Wizzrobe_Ice', 'Wizzrobe_Electric', 'Lynel', 'Giant', 'Chuchu', 'Chuchu_Fire',
           'Chuchu_Ice', 'Chuchu_Electric', 'Octarock_Forest', 'Octarock_Stone', 'Octarock_Snow', 'Golem_Little', 'Golem_Little_Fire',
           'Golem_Little_Ice', 'Keese', 'Keese_Fire', 'Keese_Ice', 'Keese_Electric']
SMALL, MEDIUM, BIG = 0, 1, 2
RODS = {f'Weapon_Sword_{n:03}' for n in (48, 49, 50, 60, 61, 62)}      # Wizzrobes only
CASTLE = (-650, 150, -1200, -450)          # corridors: nothing huge


def species(a):
    """-> (group, threat, rank) of a spawn we may replace, or None."""
    n = a[len('Enemy_'):]
    rank = 3 if 'Dark' in n or 'Gold' in n else 2 if 'Senior' in n else 1 if 'Middle' in n else 0
    if n in ('Lynel_Junior_Mountain',) or 'Quest' in n:
        return None
    if n.startswith(('Bokoblin', 'Moriblin', 'Lizalfos')):
        if 'Bone' in n and 'AllDay' not in n:
            return None
        if n.startswith(('Lizalfos_Fire', 'Lizalfos_Ice', 'Lizalfos_Electric')):
            rank = 1
        return (GUARD if 'Guard' in n or 'Tower' in n else GROUND, MEDIUM, rank)
    if n.startswith('Lynel') or n in ('Giant_Junior', 'Giant_Middle', 'Giant_Senior'):
        return (GROUND, BIG, rank)
    if n.startswith('Wizzrobe'):
        return (GROUND, MEDIUM, 2 if rank else 1)
    if n.startswith('Chuchu'):
        return (GROUND, SMALL, rank)
    if n in ('Octarock_Forest', 'Octarock_Stone', 'Octarock_Snow') or n.startswith('Golem_Little'):
        return (GROUND, SMALL, 1)
    if n.startswith('Keese') and n.endswith('AllDay') and 'Swarm' not in n:
        return (AIR, SMALL, 1)
    return None


# ---- the rules since 1.2.0 --------------------------------------------------

FACE, CLIFF, WATER = 3, 4, 5
ANY_SIZE, NOT_HUGE, TIGHT = 0, 1, 2
DESERT = (-5000, -2700, 2300, 4000)         # the Gerudo Desert's dunes
N_HOT, N_NIGHT, N_SAND, N_ARMED, N_INSIDE, N_STAYS = (1 << i for i in range(9, 15))
# Goes on from SPECIES, in the order of kSpecies.
MORE = ['Moriblin_Bone', 'Lizalfos_Bone', 'Giant_Bone', 'Golem', 'Golem_Fire', 'Golem_Ice', 'Sandworm', 'Octarock_Desert', 'Octarock',
        'Guardian_A', 'Guardian_A_Fixed', 'Guardian_B', 'Guardian_C', 'Guardian_Mini_Baby', 'Guardian_Mini', 'Assassin_Junior', 'Assassin_Shooter', 'Assassin_Middle']
ALIAS = {'Bokoblin_Bone_Junior': SPECIES.index('Bokoblin_Bone_Junior_AllDay')}


def stays(a, p):
    """Why a spawn is what it always was, None: it isn't."""
    n = a[len('Enemy_'):]
    if n.startswith(('SiteBoss', 'Ganon', 'Dragon')) or n in ('Assassin_Senior', 'Golem_Fire_R', 'SandwormR'):
        return 'boss'
    if n.startswith('AirOctarock'):
        return 'holds up a raft'
    if 'Quest' in n or 'Practice' in n or n.startswith('Beamos'):
        return 'quest'
    if is_set(p.get('GiantNecklaceActorName')):
        return 'necklace'                       # the orbs of a shrine quest
    if str(p.get('UniqueName', '')).isascii() and is_set(p.get('UniqueName')):
        return 'part of a scene'                # a cutscene looks for it by its name: the Yiga Clan's hideout, ...
    return None


def classify(a, p, where):
    """-> (species, group, size, threat, rank, flags). where: '' out in the world, else shrine, beast, trial or arena."""
    n = a[len('Enemy_'):]
    every = SPECIES + MORE
    sp = ALIAS[n] if n in ALIAS else max((i for i, s in enumerate(every) if n.replace('Azito_', '').startswith(s)), key=lambda i: len(every[i]))
    rank = 3 if ('Dark' in n and 'Mini' not in n) or 'Gold' in n else 2 if 'Senior' in n else 1 if 'Middle' in n else 0
    name = every[sp]
    if name.startswith(('Guardian_A', 'Guardian_B', 'Guardian_C', 'Sandworm', 'Golem_Fire', 'Golem_Ice')) or name in ('Lizalfos_Fire', 'Lizalfos_Ice', 'Lizalfos_Electric'):
        rank = 1 if name.startswith('Lizalfos') else 2
    if name.startswith('Wizzrobe'):
        rank = 2 if rank else 1
    big = name in ('Lynel', 'Giant', 'Giant_Bone', 'Golem', 'Golem_Fire', 'Golem_Ice', 'Sandworm') or name.startswith(('Guardian_A', 'Guardian_B', 'Guardian_C'))
    small = name.startswith(('Chuchu', 'Octarock', 'Golem_Little', 'Keese')) or name == 'Guardian_Mini_Baby'
    threat = BIG if big else SMALL if small else MEDIUM
    if small and not name.startswith(('Chuchu', 'Guardian')):
        rank = 1                                # these come in one strength only
    flies = name.startswith('Keese') or name == 'Guardian_C'
    group = (FACE if p.get('IsCreateOnFace') else AIR) if flies else GUARD if 'Guard_' in n or n.endswith('_Guard') or 'Tower' in n or 'TreeHouse' in n else \
        WATER if name == 'Octarock' else CLIFF if p.get('OnCliff') or (where == 'trial' and name.startswith('Lizalfos')) else GROUND       # some of the trial's are in the water
    size = ANY_SIZE
    if group == GUARD or name == 'Guardian_B' or where in ('shrine', 'beast') or (threat != BIG and (p.get('IsHardModeActor') or where == 'trial')):
        size = TIGHT
    elif where == 'arena':
        size = NOT_HUGE
    flags = 0
    if n.startswith(('Bokoblin', 'Moriblin', 'Lizalfos')) and p.get('EquipItem1') not in (None, 'Default'):
        flags |= N_ARMED
    if name in ('Sandworm', 'Octarock_Desert'):
        flags |= N_SAND
    return sp, group, size, threat, rank, flags


# ---- water ----------------------------------------------------------------

def tiles(romfs):
    """Terrain tiles: name -> (center x, center z, edge), in metres."""
    d = open(os.path.join(romfs, 'Terrain', 'A', 'MainField.tscb'), 'rb').read()
    u = lambda o: struct.unpack_from('>I', d, o)[0]
    f = lambda o: struct.unpack_from('>f', d, o)[0]
    assert d[:4] == b'TSCB' and f(0x10) == 500.0 and f(0x14) == 800.0
    tab, out = 0x30 + u(0x30), {}
    for i in range(u(0x1c)):
        o = tab + 4 * i
        o += u(o)
        p = o + 0x20
        q = p + u(p)
        out[d[q:q + 10].decode()] = (f(o) * 500, f(o + 4) * 500, f(o + 8) * 500)
    return out


def water_file(args):
    romfs, name, want = args
    a = Sarc(yaz0_decompress(open(os.path.join(romfs, 'Terrain', 'A', 'MainField', name + '.water.extm.sstera'), 'rb').read()))
    data = {k.split('.')[0].lower(): a[k] for k in a}
    out = []
    for key, tile, col, row in want:
        w = data.get(tile.lower())
        out.append((key, struct.unpack_from('<H', w, 8 * (row * 64 + col))[0] / 65535 * 800 if w and len(w) == 32768 else -1e9))
    return out


def water_heights(romfs, spots):
    """key -> height of the water surface there (far below when there is none)."""
    t = tiles(romfs)
    by_size = {}
    for n, (x, z, e) in t.items():
        by_size.setdefault(e, {})[(round(x - e / 2, 2), round(z - e / 2, 2))] = n
    have = set(os.listdir(os.path.join(romfs, 'Terrain', 'A', 'MainField')))
    jobs = {}
    for key, x, z in spots:
        for e in sorted(by_size):               # smallest tile = finest data
            cx, cz = x // e * e, z // e * e
            n = by_size[e].get((round(cx, 2), round(cz, 2)))
            if not n:
                continue
            group = f'{int(n, 16) & ~3:010X}'
            if group + '.water.extm.sstera' not in have:
                continue
            jobs.setdefault(group, []).append((key, n, min(63, int((x - cx) / e * 64)), min(63, int((z - cz) / e * 64))))
            break
    out = {}
    with ProcessPoolExecutor(max(1, min(8, (os.cpu_count() or 2) - 1))) as ex:
        for part in ex.map(water_file, [(romfs, g, w) for g, w in jobs.items()], chunksize=16):
            out.update(part)
    return out


# ---- main -----------------------------------------------------------------

def area_of_trial(tower):
    return tower.at(414, -2142)                 # it begins at the Master Sword's pedestal


def is_set(v):
    return v not in (None, '', 'Default', False, 0)


def main():
    romfs, dst = sys.argv[1:3]
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup.pack'), 'rb').read())
    climate_of = {r['AreaNumber']: r.get('Climate') for r in byml_load(yaz0_decompress(boot['Ecosystem/AreaData.sbyml']))}
    area = Beco(yaz0_decompress(boot['Ecosystem/FieldMapArea.sbeco']))
    tower = Beco(yaz0_decompress(boot['Ecosystem/MapTower.sbeco']))
    info = {a['name']: a for a in byml_load(open(os.path.join(romfs, 'Actor', 'ActorInfo.product.sbyml'), 'rb').read())['Actors']}

    seen, spawns, why = set(), [], Counter()
    held, hot_held, rods, lynel = Counter(), Counter(), {}, {}
    zora = []
    base = set()
    now, inside, left = {}, [], Counter()       # hash -> what `kind` is made of
    for dlc, (_src, name, data) in ((k, u) for k in (0, 1) for u in units(dlc_romfs(romfs) if k else romfs)):
        unit = name.rsplit('/', 1)[-1]
        if '/MainField/' not in '/' + name or unit[1:2] != '-':
            inside.append((dlc, unit, name, data))
            continue
        root = byml_load(data)
        for o in root.get('Objs', []) if isinstance(root, dict) else []:
            a, h, p = o['UnitConfigName'], o['HashId'], o.get('!Parameters', {})
            if a.startswith('Enemy_') and h not in now and '_Head' not in a:
                x, y, z = (o['Translate'][k] for k in 'XYZ') if isinstance(o['Translate'], dict) else o['Translate']
                why_not = stays(a, dict(p, UniqueName=o.get('UniqueName')))
                left[why_not] += bool(why_not)
                sp, group, size, threat, rank, flags = classify(a, p, '') if not why_not else (0, 0, 0, 0, 0, N_STAYS)
                if CASTLE[0] < x < CASTLE[1] and CASTLE[2] < z < CASTLE[3]:
                    size = max(size, NOT_HUGE)
                if flags & N_SAND and not (DESERT[0] < x < DESERT[1] and DESERT[2] < z < DESERT[3] and y < 200):
                    size = max(size, NOT_HUGE)  # a beach or a ledge: no room for a Molduga
                flags |= N_HOT if climate_of[area.at(x, z)] in ('EldinClimateLv1', 'EldinClimateLv2') else 0
                flags |= N_NIGHT if info[a].get('invalidTimes') else 0
                now[h] = [sp, group, size, threat, rank, flags, a, (x, y, z), dlc, None]
            if not a.startswith('Enemy_') or h in seen or p.get('IsIchigekiActor'):
                continue
            seen.add(h)
            if not dlc:
                base.add(h)
            x, y, z = (o['Translate'][k] for k in 'XYZ') if isinstance(o['Translate'], dict) else o['Translate']
            hot = climate_of[area.at(x, z)] in ('EldinClimateLv1', 'EldinClimateLv2')
            if not dlc and not a.startswith(('Enemy_Guardian', 'Enemy_Assassin', 'Enemy_Wizzrobe')):
                for k in range(1, 6):
                    w = p.get(f'EquipItem{k}')
                    if isinstance(w, str) and w.startswith('Weapon_'):
                        held[w] += 1
                        hot_held[w] += hot
                        if a.startswith('Enemy_Lynel_') and 'Mountain' not in a:
                            lynel.setdefault(a, Counter())[w] += 1
            if a.startswith('Enemy_Wizzrobe') and str(p.get('EquipItem1', '')).startswith('Weapon_'):
                rods.setdefault(a, Counter())[p['EquipItem1']] += 1
            if p.get('DropTable') == 'ZoraSpecial':
                zora.append(h)
            s = species(a)
            reason = ('species' if not s else 'rider' if is_set(p.get('RideHorseName')) else
                      'named' if is_set(p.get('UniqueNameMessageLabel')) and 'Giant' not in a else 'shock arrows' if p.get('DropTable') == 'ZoraSpecial' else
                      'on a wall' if p.get('OnCliff') or p.get('IsCreateOnFace') else
                      'necklace' if is_set(p.get('GiantNecklaceActorName')) else None)
            if reason:
                why[reason] += 1
                continue
            group, threat, rank = s
            flags = HOT if hot else 0
            if group == GUARD or tower.at(x, z) == GREAT_PLATEAU or (CASTLE[0] < x < CASTLE[1] and CASTLE[2] < z < CASTLE[3]):
                flags |= NO_BIG
            if p.get('IsHardModeActor') and threat != BIG:
                flags |= NO_BIG
            if 'Giant' in a:                    # Kilton counts them: only traded, never rolled away
                flags |= SHUFFLE_ONLY
            flags |= max((i for i, n in enumerate(SPECIES) if a[6:].startswith(n)), key=lambda i: len(SPECIES[i])) << 9
            if threat == MEDIUM and 'Wizzrobe' not in a and p.get('EquipItem1') not in (None, 'Default'):
                flags |= ARMED
            spawns.append((h, a, group, threat, rank, flags, (x, y, z), unit.split('.')[0]))
    names_of, _, marks, shrine = landmarks(romfs)
    for dlc, unit, name, data in inside:
        kind = 'trial' if '/AocField/' in name else 'beast' if 'Remains' in unit else 'shrine' if unit.startswith(('Dungeon', 'FinalTrial')) else ''
        root = byml_load(data) if kind else None
        for o in root.get('Objs', []) if isinstance(root, dict) else []:
            a, h, p = o['UnitConfigName'], o['HashId'], o.get('!Parameters', {})
            if not a.startswith('Enemy_') or '_Head' in a:
                continue
            if h in now:                        # the same map in two files
                assert now[h][6] == a and now[h][9], (a, now[h])
                continue
            why_not = stays(a, dict(p, UniqueName=o.get('UniqueName')))
            left[why_not] += bool(why_not)
            if why_not:
                continue
            u = unit.split('_')[0].split('.')[0]
            label, region = (TRIAL, area_of_trial(tower)) if kind == 'trial' else ('Remains' + unit.split('Remains')[1].split('_')[0].split('.')[0], BEASTS) if kind == 'beast' else \
                (u, GREAT_PLATEAU if u == 'FinalTrial' else shrine[u])
            sp, group, size, threat, rank, flags = classify(a, p, 'arena' if p.get('IsAnnihilateDungeonEnemy') else kind)
            pos = tuple(o['Translate'][k] for k in 'XYZ') if isinstance(o['Translate'], dict) else tuple(o['Translate'])
            now[h] = [sp, group, size, threat, rank, flags | N_INSIDE | (N_NIGHT if info[a].get('invalidTimes') else 0), a, pos, dlc, (label, region)]
    water = water_heights(romfs, [(s[0], s[6][0], s[6][2]) for s in spawns if s[2] != AIR] +
                          [(h, n[7][0], n[7][2]) for h, n in now.items() if not n[9] and n[1] in (GROUND, GUARD)])
    for h, n in now.items():
        if not n[9] and n[1] in (GROUND, GUARD) and water.get(h, -1e9) > n[7][1] - 0.3:
            n[1] = WATER
    keep = []
    for s in spawns:
        if water.get(s[0], -1e9) > s[6][1] - 0.3:
            why['in water'] += 1
        else:
            keep.append(s)
    keep.sort(key=lambda s: (s[0] not in base, s[0]))
    n_base = sum(s[0] in base for s in keep)
    kept = {s[0] for s in keep}
    more = sorted((h for h, n in now.items() if h not in kept and not n[5] & N_STAYS), key=lambda h: (now[h][8], h))
    n_more = sum(not now[h][8] for h in more)
    assert not set(more) & kept and kept <= set(now) and all(now[h][8] == (h not in base) for h in kept)
    kind_of = lambda h: (lambda n: n[1] | n[3] << 3 | n[4] << 5 | n[2] << 7 | n[5] | n[0] << 16)(now[h])

    # Weapons enemies hold somewhere in the overworld, by class.
    classes = {'Sword': [], 'Lsword': [], 'Spear': [], 'Bow': [], 'Shield': []}
    for w in sorted(held):
        c = w.split('_')[1]
        if c in classes and w not in RODS:
            classes[c].append((w, bool(hot_held[w]), False))
    for w in lying_weapons():
        if w not in held and w not in RODS:
            classes[w.split('_')[1]].append((w, False, True))
    for ws in classes.values():
        ws.sort()

    names = english_names(romfs)
    # Drops: things that exist as an object you can pick up and sell.
    drops = []
    for n in sorted(info):
        a = info[n]
        price = a.get('itemSellingPrice') or 0
        if not n.startswith(('Item_Ore_', 'Item_Enemy_', 'Item_Fruit_', 'Item_Mushroom', 'Item_Plant', 'Item_Meat', 'Item_Fish',
                             'Item_Material', 'Item_Roast', 'Item_Chilled', 'Item_Boiled', 'Item_Honey')) or price <= 0:
            continue
        same = a.get('systemSameGroupActorName')      # the growing plant stands for the picked one
        if same and same != n or n not in names or '_Put_' in n or n.endswith('_00'):
            continue
        if a.get('profile') != 'Item' or not a.get('bfres') or f'{n}.sbactorpack' not in actor_packs(romfs):
            continue
        drops.append((n, price, 8 if price <= 4 else 5 if price <= 10 else 3 if price <= 30 else 2 if price <= 100 else 1))

    L = ['#pragma once',
         '// GENERATED by datagen/gen_enemy_table.py from the 1.9.0 RomFS. Do not edit by hand.',
         '#include <cstdint>', '',
         'namespace Rando::EnemyTable {', '',
         '// Spawn::old: group | threat << 2 (0 small, 1 medium, 2 big) | kHot | kNoBig | rank << 6 | kArmed',
         '//       | species << kSpeciesShift (kSpecies in enemies.hpp) | kShuffleOnly',
         '// kArmed: a Bokoblin, Moblin or Lizalfos whose weapons (or empty hands) the map spells out.',
         'enum : uint16_t { kGround = 0, kGuard = 1, kAir = 2, kGroupMask = 3, kHot = 16, kNoBig = 32, kArmed = 256,',
         '                 kSpeciesShift = 9, kSpeciesMask = 31, kShuffleOnly = 1 << 14 };',
         '// What a spawn is since 1.2.0 (Spawn::kind). Place: on the ground, on a lookout, in the air, hanging from a ceiling or wall,',
         '// clinging to a cliff, in water. Size: what fits, anything, nothing huge, nothing big.',
         'enum : uint32_t { kPlaceMask = 7, kOnGround = 0, kOnLookout, kInAir, kOnFace, kOnCliff, kInWater, kThreatShift = 3, kRankShift = 5, kSizeShift = 7,',
         f'                  kIsHot = {N_HOT}, kIsNight = {N_NIGHT}, kIsSand = {N_SAND}, kIsArmed = {N_ARMED}, kIsInside = {N_INSIDE}, kStays = {N_STAYS}, kNowSpeciesShift = 16 }};',
         'enum : uint32_t { kAnySize, kNotHuge, kTight };',
         f'inline constexpr unsigned kBaseSpawnCount = {n_base}, kOldSpawnCount = {len(keep)};',
         f'inline constexpr unsigned kNewDlcAt = {len(keep) + n_more}, kSpawnCount = {len(keep) + len(more)};    // from kOldSpawnCount on: only since 1.2.0',
         '// place, region: as in chest_places.hpp. The position is only for the spoiler log.',
         'struct Spawn { uint32_t hash; uint16_t old; uint16_t place; uint8_t region; int16_t x, y, z; uint32_t kind; };',
         '// kShuffleOnly: a Hinox. Kilton counts them, so only the shuffles, which keep them all, may move one.',
         '// Overworld spawns that may become something else, sorted by hash. A shuffle depends on the whole list:',
         '// adding or removing one changes every shuffled world. From kBaseSpawnCount on: those of the DLC,',
         '// sorted on their own.',
         'inline constexpr Spawn kSpawns[kSpawnCount] = {']
    near = {h: n[9] or (nearest(marks, n[7][0], n[7][2]), tower.at(n[7][0], n[7][2])) for h, n in now.items()}
    labels = sorted({near[h][0] for h in list(kept) + more})
    assert all(n in names_of or n == TRIAL for n in labels)
    index = {n: i for i, n in enumerate(labels)}
    row = lambda h, old: (f'    {{ {h}u, {old}, {index[near[h][0]]}, {near[h][1]}, ' + ', '.join(f'{v:.0f}' for v in now[h][7]) + f', {kind_of(h)} }},  // {now[h][6][6:]}')
    L += [row(h, g | t << 2 | r << 6 | fl) for h, a, g, t, r, fl, p, _u in keep] + [row(h, 0) for h in more]
    L += ['};', '', f'inline constexpr unsigned kPlaceCount = {len(labels)};',
          '// Labels in StaticMsg/LocationMarker.msbt.', 'inline constexpr const char* kPlaceLabels[kPlaceCount] = {']
    L += [f'    "{n}",' for n in labels]
    L += ['};', '', '// These drop the shock arrows a main quest asks for.',
          f'inline constexpr unsigned kKeepDropCount = {len(zora)};',
          'inline constexpr uint32_t kKeepDrops[kKeepDropCount] = {']
    L += ['    ' + ' '.join(f'{h}u,' for h in sorted(zora)[i:i + 8]) for i in range(0, len(zora), 8)]
    L += ['};', '', '// Weapons, bows and shields overworld enemies hold. hot: also seen near Death Mountain.',
          '// added: from logic 14 on, so that every weapon there is can turn up.',
          'struct Weapon { const char* name; bool hot, added; };']
    for c, ws in classes.items():
        L += [f'inline constexpr unsigned k{c}Count = {len(ws)};', f'inline constexpr Weapon k{c}s[k{c}Count] = {{']
        L += [f'    {{"{w}", {str(b).lower()}, {str(new).lower()}}},' for w, b, new in ws] + ['};']
    L += ['', '// Physical items only. The weight falls with the selling price.',
          f'inline constexpr unsigned kDropCount = {len(drops)};',
          'struct Drop { const char* name; uint8_t weight; };', 'inline constexpr Drop kDrops[kDropCount] = {']
    L += [f'    {{"{n}", {w}}},  // {names[n]}, {pr}' for n, pr, w in drops]
    L += ['};', '', '}  // namespace Rando::EnemyTable', '']
    open(dst, 'w', newline='\n').write('\n'.join(L))
    changing = [n for h, n in now.items() if h in kept or h in more]
    print(f'since 1.2.0: {sum(not n[5] & N_STAYS for n in changing)} spawns can change, {n_more} new ones and {len(more) - n_more} of the DLC; left alone:', dict(left))
    print('places', dict(Counter(('ground', 'lookout', 'air', 'face', 'cliff', 'water')[n[1]] for n in changing)), 'size', dict(Counter(('any', 'not huge', 'tight')[n[2]] for n in changing)),
          'hot, night, sand, armed, inside', [sum(bool(n[5] & f) for n in changing) for f in (N_HOT, N_NIGHT, N_SAND, N_ARMED, N_INSIDE)])
    print('species', dict(Counter((SPECIES + MORE)[n[0]] for n in changing if not n[5] & N_STAYS)))
    print(f'before: {len(keep)} spawns can change, {sum(why.values())} stay: {dict(why)} -> {dst}')
    print('kinds', dict(Counter((('ground', 'guard', 'air')[s[2]], ('small', 'medium', 'big')[s[3]]) for s in keep)),
          'hot', sum(1 for s in keep if s[5] & HOT))
    print('weapons', {c: (len(w), sum(b for _, b, _ in w)) for c, w in classes.items()}, 'drops', len(drops), 'total weight', sum(d[2] for d in drops))
    print('rods', {k: dict(v) for k, v in rods.items()})
    print('lynel', {k: dict(v) for k, v in lynel.items()})


@functools.lru_cache(None)
def actor_packs(romfs):
    return set(os.listdir(os.path.join(romfs, 'Actor', 'Pack')))


if __name__ == '__main__':
    main()
