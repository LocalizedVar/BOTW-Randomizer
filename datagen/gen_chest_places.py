"""Generate rando/chest_places.hpp: where each chest is, for the spoiler log.

Usage: python -I gen_chest_places.py <chests.json> <romfs dir> <out chest_places.hpp>

Region: the Sheikah Tower area the chest is in (Ecosystem/MapTower.sbeco); a
shrine's chests belong to the region of the shrine's map marker. Place: the
shrine or Divine Beast itself, else the nearest named map location or shrine
(Map/MainField/Static LocationMarker / LocationPointer). Only message labels
are written; the game's own text is looked up in the RomFS at run time.
The shrines of the DLC are Dungeon120 to Dungeon135; their markers are in the DLC's own map.
Rows are in reading order. Also lists all the shrines (for the monks' rewards)
and every copy of the four Divine Beasts' heart containers.
"""
import math
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from formats import Sarc, byml_load, dlc_romfs, yaz0_decompress  # noqa: E402
from gen_chest_table import build  # noqa: E402
from scan_maps import units  # noqa: E402

GREAT_PLATEAU = 6
BEAST_ORDER = ['Wind', 'Water', 'Fire', 'Electric']      # as kSpecials: Revali, Mipha, Daruk, Urbosa
BEASTS = 15
# Named like the whole region, so no help as a landmark.
NOT_LANDMARKS = {'HopesPlateau'}
# Map markers that are places (not shops and warp points).
MARKERS = {'Dungeon', 'Village', 'Hatago', 'Tower', 'Labo', 'Castle'}


def msbt(data):
    """label -> text"""
    p, sec = 0x20, {}
    for _ in range(struct.unpack_from('<H', data, 0x0E)[0]):
        tag, size = data[p:p + 4], struct.unpack_from('<I', data, p + 4)[0]
        sec[tag] = data[p + 0x10:p + 0x10 + size]
        p = (p + 0x10 + size + 15) & ~15
    lbl, txt = sec[b'LBL1'], sec[b'TXT2']
    n = struct.unpack_from('<I', txt)[0]
    offs = [struct.unpack_from('<I', txt, 4 + 4 * i)[0] for i in range(n)] + [len(txt)]
    out = {}
    for b in range(struct.unpack_from('<I', lbl)[0]):
        cnt, q = struct.unpack_from('<II', lbl, 4 + 8 * b)
        for _ in range(cnt):
            ln = lbl[q]
            i = struct.unpack_from('<I', lbl, q + 1 + ln)[0]
            out[lbl[q + 1:q + 1 + ln].decode()] = txt[offs[i]:offs[i + 1]].decode('utf-16-le', 'replace').split('\0')[0]
            q += 5 + ln
    return out


def messages(romfs):
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup_USen.pack'), 'rb').read())
    return Sarc(boot['Message/Msg_USen.product.ssarc'])


TRIAL = 'Trial of the Sword'                 # its map has no name of its own: this is not a label
SHRINES = 136


def place_names(romfs):
    msg = messages(romfs)
    names = msbt(msg['StaticMsg/LocationMarker.msbt'])
    more = msbt(msg['StaticMsg/Dungeon.msbt'])       # the only place that names the DLC's shrines
    names.update({n: more[n] for n in (f'Dungeon{i:03}' for i in range(120, SHRINES))})
    return names


class Beco:
    """Area map: rows of (value, length) runs, 1 unit per column, `div` per row."""
    def __init__(self, data):
        self.d = data
        magic, self.rows, self.div, _ = struct.unpack_from('<IIII', data)
        assert magic == 0x00112233
        self.off = struct.unpack_from(f'<{self.rows}I', data, 0x10)
        self.base = 0x10 + 4 * self.rows

    def at(self, x, z):
        r = min(self.rows - 1, max(0, int((z + 4000) // self.div)))
        p, col = self.base + 2 * self.off[r], min(9999, max(0, int(x + 5000)))
        while True:
            v, n = struct.unpack_from('<HH', self.d, p)
            if col < n:
                return v
            col -= n
            p += 4


def dlc_static(romfs):
    return byml_load(yaz0_decompress(open(os.path.join(dlc_romfs(romfs), 'Map', 'MainField', 'Static.smubin'), 'rb').read()))


def landmarks(romfs):
    """-> names, tower area map, [(label, x, z)], shrine label -> region"""
    names = place_names(romfs)
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup.pack'), 'rb').read())
    area = Beco(yaz0_decompress(boot['Ecosystem/MapTower.sbeco']))
    static = byml_load(yaz0_decompress(boot['Map/MainField/Static.smubin']))
    pos = lambda m: (m['Translate']['X'], m['Translate']['Z'])
    marks = [(m['MessageID'], *pos(m)) for m in static['LocationMarker']
             if m.get('Icon') in MARKERS and m.get('MessageID') in names]
    for m in marks:         # the area map and the tower markers must agree
        if m[0].startswith('Tower'):
            assert area.at(*m[1:]) == int(m[0][5:]) - 1, m
    shrine = {m[0]: area.at(*m[1:]) for m in marks if m[0].startswith('Dungeon')}
    shrine.update({m['MessageID']: area.at(*pos(m)) for m in dlc_static(romfs)['LocationMarker'] if str(m.get('MessageID', '')).startswith('Dungeon1')
                   and m['MessageID'] not in shrine})
    marks += [(m['MessageID'], *pos(m)) for m in static['LocationPointer']
              if m.get('MessageID') in names and m['MessageID'] not in NOT_LANDMARKS]
    return names, area, marks, shrine


def shrine_entrances(romfs):
    """shrine label -> where Link appears when he warps to it on the map."""
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup.pack'), 'rb').read())
    static = byml_load(yaz0_decompress(boot['Map/MainField/Static.smubin']))
    more = dlc_static(romfs)
    static = {k: static[k] + more[k] for k in ('StartPos', 'LocationMarker')}
    start = {(m.get('Map'), m.get('PosName')): m['Translate'] for m in static['StartPos']}
    out = {}
    for m in static['LocationMarker']:
        if m.get('Icon') == 'Dungeon' and str(m.get('MessageID', '')).startswith('Dungeon'):
            t = start[m['WarpDestMapName'].split('/')[-1], m['WarpDestPosName']]
            assert math.hypot(t['X'] - m['Translate']['X'], t['Z'] - m['Translate']['Z']) < 20
            out[m['MessageID']] = (t['X'], t['Y'], t['Z'])
    return out


def nearest(marks, x, z):
    return min(marks, key=lambda m: (m[1] - x) ** 2 + (m[2] - z) ** 2)[0]


def beast_hearts(romfs):
    """[(hash, beast)] of the heart containers a beaten Divine Beast leaves:
    inside it, and in the field for those who walked past."""
    out = {}
    for _src, name, data in units(romfs):
        root = byml_load(data) if name.startswith(('Map/MainField', 'Map/SetData/Set_Dungeon_Remains')) else None
        objs = root.get('Objs', []) if isinstance(root, dict) else []
        flag = {o['HashId']: o.get('!Parameters', {}).get('SaveFlag', '') for o in objs}
        for o in objs:
            if o['UnitConfigName'] != 'Obj_HeartUtuwa_A_01':
                continue
            got = {flag.get(lk['DestUnitHashId'], '') for lk in o.get('LinksToObj', [])}
            got = {f for f in got if f.startswith('Get_HeartUtuwa_')}
            unit = name.rsplit('/', 1)[-1]
            if got:
                beast = got.pop()[len('Get_HeartUtuwa_'):]
            elif 'Remains' in unit:
                beast = unit.split('Remains')[1].split('_')[0].split('.')[0]
            else:
                continue                        # a Goddess Statue's prop
            assert out.setdefault(o['HashId'], beast) == beast
    assert {b for b in out.values()} == set(BEAST_ORDER), out
    return sorted(out.items())


def places(path, romfs):
    """-> rows (chest index, region, label, (x, y, z)) in reading order, names."""
    names, area, marks, shrine = landmarks(romfs)
    rows = []
    for i, (h, it, fl, c) in enumerate(build(path)[1]):
        x, y, z = c['pos']
        unit = c['unit'].split('_')[0]
        if fl & 4:
            region, label = shrine[unit], unit
        elif fl & 2048:                         # the Trial of the Sword begins at the Master Sword's pedestal
            region, label = area.at(414, -2142), TRIAL
        elif unit == 'FinalTrial':
            region, label = GREAT_PLATEAU, unit
        elif fl & 8:
            region, label = BEASTS, 'Remains' + c['unit'].split('Remains')[1].split('_')[0]
        else:
            region = area.at(x, z)
            label = nearest(marks, x, z)
        assert label in names or label == TRIAL, label
        rows.append((i, region, label, (round(x), round(y), round(z))))
    region_name = [names[f'Tower{r + 1:02}'] for r in range(15)] + ['~']
    names[TRIAL] = TRIAL
    rows.sort(key=lambda r: (r[1] != GREAT_PLATEAU, region_name[r[1]], r[2].startswith('Dungeon') and bool(build_flags(path)[r[0]] & 4),
                             names[r[2]], r[2], r[3], r[0]))
    return rows, names


_flags = {}


def build_flags(path):
    if path not in _flags:
        _flags[path] = [r[2] for r in build(path)[1]]
    return _flags[path]


def main():
    src, romfs, dst = sys.argv[1:4]
    rows, names = places(src, romfs)
    shrine = landmarks(romfs)[3]
    monks = [f'Dungeon{n:03}' for n in range(SHRINES)]
    hearts = beast_hearts(romfs)
    door = shrine_entrances(romfs)
    labels = sorted({r[2] for r in rows} | set(monks))
    index = {n: i for i, n in enumerate(labels)}
    L = ['#pragma once',
         '// GENERATED by datagen/gen_chest_places.py from the 1.9.0 RomFS. Do not edit by hand.',
         '// Where each chest is, in the order the spoiler log lists them.',
         '#include <cstdint>',
         '',
         'namespace WiiXLaunch::BotW::Rando::ChestPlaces {',
         '',
         '// 0-14: the area of tower "Tower01".."Tower15"; 15: the Divine Beasts.',
         f'inline constexpr unsigned kRegionCount = {BEASTS + 1}, kBeastRegion = {BEASTS};',
         f'inline constexpr unsigned kPlaceCount = {len(labels)}, kRowCount = {len(rows)};',
         '',
         '// Labels in StaticMsg/LocationMarker.msbt, or else in StaticMsg/Dungeon.msbt.',
         'inline constexpr const char* kPlaceLabels[kPlaceCount] = {']
    L += [f'    "{n}",  // {i}' for i, n in enumerate(labels)]
    L += ['};', '', '// chest: index into ChestTable::kChests',
          'struct Row { uint16_t chest; uint16_t place; uint8_t region; int16_t x, y, z; };',
          'inline constexpr Row kRows[kRowCount] = {']
    L += [f'    {{ {i}, {index[lb]}, {r}, {x}, {y}, {z} }},' for i, r, lb, (x, y, z) in rows]
    L += ['};', '', '// Shrine Dungeon000 to Dungeon135; those of the DLC begin with 120. x, y, z: where Link stands after warping there.',
          'struct Shrine { uint16_t place; uint8_t region; float x, y, z; };',
          f'inline constexpr Shrine kShrines[{SHRINES}] = {{']
    L += [f'    {{ {index[m]}, {shrine[m]}, {door[m][0]:.1f}f, {door[m][1]:.1f}f, {door[m][2]:.1f}f }},  // {names[m]}' for m in monks]
    L += ['};', '', '// The heart containers the Divine Beasts leave. beast: 0 Wind, 1 Water, 2 Fire, 3 Electric',
          'struct Heart { uint32_t hash; uint8_t beast; };', f'inline constexpr Heart kHearts[{len(hearts)}] = {{']
    L += [f'    {{ {h}u, {BEAST_ORDER.index(b)} }},' for h, b in hearts]
    L += ['};', '', '}  // namespace WiiXLaunch::BotW::Rando::ChestPlaces', '']
    open(dst, 'w', newline='\n').write('\n'.join(L))
    print(f'{len(rows)} chests, {len(labels)} places, hearts {hearts} -> {dst}')


if __name__ == '__main__':
    main()
