"""Writes rando/needs_table.hpp: what each shrine, and the way to its entrance, may take.

  python -I gen_needs.py <romfs dir> [--list]

placement.hpp puts Link's abilities into shrines, too, and must never put one behind a
shrine that needs it. Nobody wrote down what a shrine needs, so it is worked out from the
objects in its map (PUZZLE), and on the safe side: what could be of use counts as needed.
A wrong "needed" only costs a place, a wrong "not needed" could cost a run.

Climbing (with jumping), Talking and Eating are left out where they are needed everywhere:
Link has them before he leaves the Great Plateau, as all three are always there.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from formats import Sarc, byml_load, yaz0_decompress  # noqa: E402
from gen_chest_places import Beco  # noqa: E402
from gen_chest_table import ABILITIES, RANDO  # noqa: E402
from scan_maps import units  # noqa: E402

OUT = os.path.join(RANDO, 'needs_table.hpp')
NAMES = [a[12:] for a in ABILITIES]
HIT = 'Hit'                 # Weapon or Bow, whichever Link finds on the Great Plateau
# The runes. Each lies at the start of its own shrine, so all it takes is the way in. They only
# count on the Great Plateau: Link has all four before he leaves it.
RUNES = {'Bombs': 41, 'Magnesis': 38, 'Stasis': 9, 'Cryonis': 65}
FIRST_RUNE = 27
# What the chests on the Great Plateau take, by hand from what lies around them, on top of the
# food for those in the cold (gen_chest_table.py, kWarm).
PLATEAU_CHESTS = {
    614466614: 'Magnesis', 1403466912: 'Magnesis', 3273140529: 'Magnesis', 3381003323: 'Magnesis', 3729177928: 'Magnesis',   # iron, under water
    1757302122: 'Bombs Magnesis',           # iron, behind a cracked wall
    2728429337: 'Bombs',                    # behind a cracked wall
    950861039: 'Bombs ' + HIT,              # behind wooden fences
    3817004620: 'Stasis ' + HIT,            # under a boulder
    4125758579: 'Bombs',                    # among breakable rocks
}

# Object in a shrine -> abilities it may take. Bombs and the other runes are always there.
PUZZLE = [
    (r'Enemy_Guardian_Mini|Enemy_Beamos', 'Weapon Shield'),
    (r'IvyBurn|Candlestick|DgnObj_Candle$|HangedLamp|^Rope$|IceBlock|EnableTorch|FirePillar', 'Weapon Bow'),
    (r'SwitchTarget|Balloon|Cannon', 'Weapon Bow Bullet'),
    (r'StoneBall|BoxStone|BoardStone|StoneBarrel|SwitchStake|BitaAttack|SwitchHit|SwitchGear_|SlidingBlock|SliderBlock|GolfCourse|Door(Stone|Iron)', 'Weapon Bow Charge'),
    (r'AncientBall|ElectricBall|Barrel|IronBall|Obj_BoxIron_Light|KibakoDungeon|PutterClub|BowlIron', 'Throw'),
    (r'DungeonWater|BoxWater|WaterMrg|WaterPlane|IceMaker', 'Swim'),
    (r'SwitchTimer|SwitchTimeLimited|BeltConveyor|RotateTag|RockRoll|SpikeBall|WallSpike|SliderSpike|Seesaw|BalanceLift|RailLift', 'Sprint'),
    (r'BeamDevice|WallSpike', 'Crouch'),
    (r'AscendingCurrent|WindGenerator|SwitchWind', 'Bow Bullet'),
    (r'Npc_TutorialDungeon', 'Weapon Shield Parry Flurry Charge'),
]
# "...'s Blessing": a room with a chest, and water that is only there to look at.
BLESSING = set(range(90, 120)) - {99}
# The four of the Great Plateau, by hand: whatever they need has to be on the Plateau. Owa Daim
# has a boulder to be hit, the others work with their rune alone.
INSIDE_PLATEAU = {38: '', 9: HIT, 41: '', 65: ''}
# Owa Daim and Keh Namut are reached through the cold, which costs hearts: food.
GATE_PLATEAU = {38: '', 9: 'Eat', 41: '', 65: 'Eat'}
# Everything a shrine quest may ask for. Nothing of it is about whistling, fast travel, parrying or a
# Flurry Rush.
QUEST = 'Sprint Crouch Throw Bow Ride Swim Bullet Charge Shield Weapon Armor Cook'
# In the way of an entrance that is there from the start (30 m around it).
IN_THE_WAY = [
    (r'^IceWall|IvyBurn|Bramble|Thorn', 'Weapon Bow'),
    (r'SnowBallDoor', 'Throw'),
    (r'Enemy_(Golem|Guardian|Moriblin|Lizalfos|Wizzrobe|Lynel)', 'Weapon Shield Crouch'),
]
# On an island, or in the middle of a lake.
GATE_EXTRA = {33: 'Swim', 82: 'Swim'}


def mask(words):
    m = 0
    for w in words:
        m |= 1 << 31 if w == HIT else 1 << (FIRST_RUNE + list(RUNES).index(w) if w in RUNES else NAMES.index(w))
    return m


def match(rules, names):
    return {w for rx, need in rules if any(re.search(rx, n) for n in names) for w in need.split()}


def main():
    romfs = sys.argv[1]
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup.pack'), 'rb').read())
    load = lambda name: byml_load(yaz0_decompress(boot[name]))

    inside = []
    for n in range(120):
        pack = Sarc(open(os.path.join(romfs, 'Pack', f'Dungeon{n:03}.pack'), 'rb').read())
        names = {o['UnitConfigName'] for f, d in pack.items() if f.endswith('.smubin') for o in byml_load(d).get('Objs', [])}
        inside.append(set(INSIDE_PLATEAU[n].split()) if n in INSIDE_PLATEAU else set() if n in BLESSING else match(PUZZLE, names))

    at = {}
    for e in load('Map/MainField/Static.smubin')['StartPos']:
        m = re.fullmatch(r'StartPos_CDungeon(\d+)', e.get('PosName') or '')
        if m:
            at[int(m[1])] = [e['Translate'][k] for k in 'XYZ']
    assert len(at) == 120
    near, entrance, made = {n: set() for n in at}, {n: set() for n in at}, set()
    for _src, name, data in units(romfs):
        if 'MainField' not in name:
            continue
        root = byml_load(data)
        for o in root.get('Objs', []) if isinstance(root, dict) else []:
            made |= {link['DestUnitHashId'] for link in o.get('LinksToObj') or [] if link['DefinitionName'] == 'Create'}
            x, y, z = (float(v) for v in o['Translate'])
            for n, p in at.items():
                d = (x - p[0]) ** 2 + (z - p[2]) ** 2
                if d < 900 and abs(y - p[1]) < 25:
                    near[n].add(o['UnitConfigName'])
                if d < 1600 and 'DungeonEntrance' in o['UnitConfigName']:
                    entrance[n].add(o['HashId'])
    # Heat that burns: Death Mountain, as for kNeedsArmor in gen_chest_table.py.
    area = Beco(yaz0_decompress(boot['Ecosystem/FieldMapArea.sbeco']))
    climate = {a['AreaNumber']: str(a.get('Climate')) for a in load('Ecosystem/AreaData.sbyml')}
    hidden = {n for n in at if entrance[n] & made}
    gate = []
    for n in range(120):
        assert entrance[n], n
        need = set(GATE_PLATEAU[n].split()) if n in GATE_PLATEAU else match(IN_THE_WAY, near[n]) | set(GATE_EXTRA.get(n, '').split())
        # A shrine that a quest or a riddle brings out of the ground, or whose own trial is outside.
        if n in hidden or n in BLESSING:
            need = set(QUEST.split())
        if climate[area.at(at[n][0], at[n][2])] in ('EldinClimateLv1', 'EldinClimateLv2'):
            need.add('Armor')
        gate.append(need)
    beasts = [set(QUEST.split())] * 4

    if '--list' in sys.argv:
        for n in range(120):
            print(n, 'inside:', ' '.join(sorted(inside[n])) or '-', '| gate:', 'quest' if set(QUEST.split()) <= gate[n] else ' '.join(sorted(gate[n])) or '-')
    print(f'{len(hidden)} hidden entrances, {sum(not g for g in gate)} open without anything, {sum(not i for i in inside)} shrines take nothing, '
          f'{sum("Armor" in g for g in gate if not set(QUEST.split()) <= g)} on Death Mountain')

    def rows(v):
        return '\n'.join('    ' + ' '.join(f'0x{mask(x):x},' for x in v[i:i + 10]) for i in range(0, len(v), 10))
    with open(OUT, 'w', newline='\n') as f:
        f.write(f'''#pragma once
// Generated by datagen/gen_needs.py - do not edit.
// The abilities each shrine may take, and the way to each entrance: a bit each, as in enum
// Ability (own_items.hpp). On the safe side: whatever could be of use.
#include <cstdint>

namespace WiiXLaunch::BotW::Rando::NeedsTable {{

inline constexpr uint32_t kHit = 0x80000000;     // something to hit with: the weapon or the bow
// The runes, from this bit on: {", ".join(RUNES)}. The shrines they are in.
inline constexpr unsigned kFirstRune = {FIRST_RUNE};
inline constexpr uint8_t kRuneShrine[{len(RUNES)}] = {{{", ".join(map(str, RUNES.values()))}}};
// What chests on the Great Plateau take on top of food in the cold.
struct Chest {{ uint32_t hash, need; }};
inline constexpr Chest kPlateauChests[{len(PLATEAU_CHESTS)}] = {{
{chr(10).join(f'    {{{h}u, 0x{mask(w.split()):x}}},' for h, w in sorted(PLATEAU_CHESTS.items()))}
}};
// Inside Dungeon000 - Dungeon119.
inline constexpr uint32_t kInside[120] = {{
{rows(inside)}
}};
// To the entrances, numbered as in entrance_table.hpp: shrines, then Divine Beasts.
inline constexpr uint32_t kGate[124] = {{
{rows(gate + beasts)}
}};

}}  // namespace WiiXLaunch::BotW::Rando::NeedsTable
''')


if __name__ == '__main__':
    main()
