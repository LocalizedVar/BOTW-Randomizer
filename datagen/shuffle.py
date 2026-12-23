"""Spoiler for a seed: an offline mirror of rando/generate.hpp and placement.hpp.

Usage: python -I shuffle.py <chests.json> <seed text> [romfs dir for English names] [setting=value ...]
       python -I shuffle.py <chests.json> --check <data_test.exe>
       python -I shuffle.py <chests.json> --check-log <spoiler_test.exe> <romfs dir>

Settings are the preset file's: chests, progression, old_man_completion, hint_currency, locked_abilities, win_conditions
(sums of bits), shrine_entrances, beast_entrances, dlc; Standard values when left out. Prints where the Paraglider goes, the Old Man's item, the rewards and the new contents of Great Plateau chests.
Must stay in step with Generate() in generate.hpp (--check proves it).
"""
import math
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_chest_table import ABILITIES, HINT_ITEM, RANDO, SOULS, SPECIALS, build, dlc_items, fillers  # noqa: E402

M64 = (1 << 64) - 1


class SplitMix64:
    def __init__(self, seed):
        self.s = seed & M64

    def next(self):
        self.s = (self.s + 0x9E3779B97F4A7C15) & M64
        z = self.s
        z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
        z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
        return z ^ (z >> 31)

    def below(self, n):
        return self.next() % n


def mix64(z):
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
    return z ^ (z >> 31)


def fnv64(data):
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & M64
    return h


def seed_from_text(t):
    if t.isdigit():
        return int(t) & M64
    return mix64(fnv64(t.lower().encode()))


def stream(seed, name):
    return SplitMix64(mix64(seed ^ fnv64(name.encode())))


FIXED, PARA, SHRINE, BEAST, BREAKABLE, ABILITY, FIRST, WARM, NEEDS_ARMOR, DLC, MASTER, TRIAL = (1 << i for i in range(12))
FIRST_KOROK, FIRST_DLC, SPOTS, SEEDS = 158, 1058, 1062, 441
DLC_MONKS = (120, 122, 123, 135)
DEFAULTS = {'chests': 1, 'progression': 1, 'old_man_completion': 3, 'hint_currency': 1, 'locked_abilities': 0, 'win_conditions': 0,
            'shrine_entrances': 0, 'beast_entrances': 0, 'dlc': 1}
JUMP = 2                                    # part of Climb since logic 8


def spot_vanilla(items, s):
    """The usual reward of spot s (monks, statue trades, Champions, Beasts, Koroks)."""
    if FIRST_KOROK <= s < FIRST_DLC:
        return items.index(SPECIALS[7])
    orb, heart, stamina, *souls = (items.index(n) for n in SPECIALS)
    if s < 120 or s >= FIRST_DLC:
        return orb
    if s < 150:
        return heart if s < 140 else stamina
    return souls[s - 150] if s < 154 else heart


def spot_kind(s):
    return 'monks' if s < 120 or s >= FIRST_DLC else 'statues' if s < 150 else 'champions' if s < 154 else 'beast_hearts' if s < FIRST_KOROK else 'koroks'


def in_pool(flags, opt):
    return not flags & (MASTER | TRIAL) and (opt['dlc'] or not flags & DLC)


def shuffle_group(rows, seed, opt, group, name, a):
    """The chests of Master Mode, or of the Trial of the Sword, among themselves."""
    if not opt['dlc'] or not opt['chests']:
        return
    at = [i for i, r in enumerate(rows) if r[2] & group and not r[2] & FIXED]
    has, roll, rng = [rows[i][1] for i in at], opt['chests'] == 2, stream(seed, name)
    if roll:
        has = list(dict.fromkeys(has))
    for i in range(len(at) - 1, -1, -1):
        j = rng.below(len(has) if roll else i + 1)
        a[at[i]] = has[j]
        if not roll:
            has[j] = has[i]


def shuffle(items, rows, seed, opt):
    """distribute(), the abilities, then a third of the common ores, foods and monster parts become the hint item."""
    a, para, old, rewards = distribute(items, rows, seed, opt)
    shuffle_group(rows, seed, opt, MASTER, 'chests/master', a)
    shuffle_group(rows, seed, opt, TRIAL, 'chests/trial', a)
    free_champion_abilities(items, rows, seed, opt, a, rewards)
    place_abilities(items, rows, seed, opt, a, para, entrances(seed, opt))
    if opt['hint_currency'] == 3:
        rare, rng = {n for n, w in fillers() if w == 1}, stream(seed, 'hint_items')
        common, hint = [n.startswith('Item_') and n not in rare for n in items], items.index(HINT_ITEM)
        a = [hint if not r[2] & FIXED and in_pool(r[2], opt) and common[it] and rng.below(3) == 0 else it for it, r in zip(a, rows)]
        rewards = [hint if it >= 0 and common[it] and rng.below(3) == 0 else it for it in rewards]
    return a, para, old, rewards


def free_champion_abilities(items, rows, seed, opt, a, rewards):
    if not opt['progression']:
        return
    champions, rng = {items.index(n) for n in SPECIALS[3:7]}, stream(seed, 'win/champions')
    where = [(rewards, s) for s in range(120, 150) if opt['win_conditions'] & 2]
    where += [(rewards, s) for s in range(FIRST_DLC, SPOTS)] + [(a, i) for i, r in enumerate(rows) if r[2] & DLC]
    for at, s in where:
        if at[s] in champions:
            monk = rng.below(120)
            while rewards[monk] in champions:
                monk = rng.below(120)
            rewards[monk], at[s] = at[s], rewards[monk]


def table(name, header):
    """An array of numbers in one of the generated headers."""
    text = open(os.path.join(RANDO, header), encoding='utf-8').read()
    body = re.search(name + r'\[\d+\] = \{(.*?)\};', text, re.S)[1]
    return [int(n, 0) for n in re.findall(r'0x[0-9a-f]+|\d+', body)]


def plateau_needs():
    text = open(os.path.join(RANDO, 'needs_table.hpp'), encoding='utf-8').read()
    body = re.search(r'kPlateauChests\[\d+\] = \{(.*?)\n\};', text, re.S)[1]
    return {int(h): int(n, 16) for h, n in re.findall(r'\{(\d+)u, (0x[0-9a-f]+)\}', body)}


RUNES, RUNE_SHRINES, PLATEAU_NEEDS = 27, table('kRuneShrine', 'needs_table.hpp'), plateau_needs()
PLATEAU, INSIDE, GATE = table('kPlateau', 'entrance_table.hpp'), table('kInside', 'needs_table.hpp'), table('kGate', 'needs_table.hpp')


def entrances(seed, opt):
    """Inside -> gate, as rando/entrances.hpp."""
    to = list(range(124))

    def mix(pool, name):
        rng, new = stream(seed, name), list(pool)
        for i in range(len(new), 1, -1):
            k = rng.below(i)
            new[i - 1], new[k] = new[k], new[i - 1]
        for gate, inside in zip(pool, new):
            to[gate] = inside

    if opt['shrine_entrances']:
        mix(PLATEAU, 'entrances/plateau')
        mix([i for i in range(124 if opt['beast_entrances'] else 120) if i not in PLATEAU], 'entrances/world')
    return {inside: gate for gate, inside in enumerate(to)}


def place_abilities(items, rows, seed, opt, a, para, door):
    rng, own = stream(seed, 'abilities'), {items.index(n) for n in ABILITIES}
    rare = {n for n, w in fillers() if w == 1}
    names = [n[12:] for n in ABILITIES]
    bit = {n: 1 << i for i, n in enumerate(names)}
    picked = [n for i, n in enumerate(names) if i != JUMP and opt['locked_abilities'] >> i & 1]
    hit = None
    if 'Weapon' in picked:
        hit = 'Bow' if 'Bow' in picked and stream(seed, 'abilities/hit').below(2) else 'Weapon'
    takes = {}

    def pick(fits):
        c = [i for i in range(len(rows)) if fits(i)]
        return c[rng.below(len(c))] if c else -1

    def needs(i):
        fl, unit = rows[i][2], rows[i][3]['unit']
        if fl & SHRINE:
            n = int(unit[7:10])
            need = INSIDE[n] | GATE[door[n]]
        elif fl & NEEDS_ARMOR:
            need = bit['Armor']
        else:
            need = bit['Eat'] if fl & PARA and not fl & (WARM | FIRST) else 0
            if fl & PARA:
                need |= PLATEAU_NEEDS.get(rows[i][0], 0)
        if need >> 31:
            need = need & 0x7FFFFFFF | (bit[hit] if hit else 0)
        return need

    def everything(need):
        was = None
        while was != need:
            was = need
            for n, more in takes.items():
                if was & bit[n]:
                    need |= more
            for r, shrine in enumerate(RUNE_SHRINES):
                if was >> RUNES + r & 1:
                    need |= GATE[door[shrine]]
        return need

    first = ['Climb', 'Eat', 'Talk'] + [hit] * bool(hit)
    for n in first + [n for n in names if n not in first]:
        if n not in picked:
            continue

        def fits(i):
            fl = rows[i][2]
            return (fl & ABILITY and i != para and a[i] not in own and bool(fl & FIRST) == (n == 'Climb')
                    and (n not in ('Eat', 'Talk', hit) or fl & PARA) and not everything(needs(i)) & bit[n])

        shrine = n != 'Climb' and rng.below(3) == 0
        at = pick(lambda i: bool(rows[i][2] & SHRINE) == shrine and fits(i))
        if at < 0:
            at = pick(fits)
        takes[n] = needs(at)
        was, a[at] = a[at], items.index('Obj_Ability_' + n)
        if items[was] in SPECIALS or items[was].startswith(('Weapon_', 'Armor_')):
            to = pick(lambda i: not rows[i][2] & (FIXED | BREAKABLE | BEAST | DLC) and items[a[i]].startswith('Item_') and items[a[i]] not in rare)
            a[to] = was


def distribute(items, rows, seed, opt):
    """-> (item index per chest, Paraglider chest or -1, Old Man item or -1, item per spot or -1)."""
    chests = len(rows)
    special = {items.index(n) for n in SPECIALS}
    placed = {i: r[1] for i, r in enumerate(rows)}      # chests, then spots
    placed.update({chests + s: -1 for s in range(SPOTS)})

    para = -1
    old, roll = opt['old_man_completion'], opt['chests'] != 1
    if old:
        elig = [i for i, r in enumerate(rows) if r[2] & PARA and not r[2] & FIXED and (old == 3 or bool(r[2] & SHRINE) == (old == 1))]
        para = elig[stream(seed, 'paraglider').below(len(elig))]

    def takes(place, it):
        if place < chests or it in special:
            return True
        return items[it].startswith('Item_') or (not chests + 154 <= place < chests + FIRST_KOROK and items[it].startswith('Armor_'))

    fill, fill_rng = [(items.index(n), w) for n, w in fillers()], stream(seed, 'fillers')
    fill_total = sum(w for _, w in fill)

    def filler():
        r = fill_rng.below(fill_total)
        for i, w in fill:
            if r < w:
                return i
            r -= w

    movable = [i for i, r in enumerate(rows) if not r[2] & FIXED and in_pool(r[2], opt)]
    members = movable if opt['chests'] else []
    bag = [rows[i][1] for i in movable]
    if roll:
        bag = list(dict.fromkeys(bag))
    spots = list(range(SPOTS if opt['dlc'] else FIRST_DLC)) if opt['progression'] else []
    things = [spot_vanilla(items, s) for s in spots if s < FIRST_KOROK + SEEDS or s >= FIRST_DLC]
    if opt['win_conditions'] & 1 and spots:                     # the Champions give their souls
        spots = [s for s in spots if not 150 <= s < 154]
        placed.update({chests + 150 + i: items.index(n) for i, n in enumerate(SOULS)})
    rng, done = stream(seed, 'chests/main'), set()

    def mix(v):
        for i in range(len(v) - 1, 0, -1):
            j = rng.below(i + 1)
            v[i], v[j] = v[j], v[i]

    if spots:
        mix(things)
        free = [i for i in members if not rows[i][2] & (BREAKABLE | BEAST) and i != para]
        free += [chests + s for s in spots]
        mix(free)
        for at, it in zip(free, things):
            placed[at] = it
            done.add(at)
        while not roll and len(bag) < len(members) + len(spots) - len(things):
            bag.append(filler())
    if not roll:
        mix(bag)
    for at in [chests + s for s in spots] + members:
        if at in done:
            continue
        if roll and chests + FIRST_KOROK <= at < chests + FIRST_DLC:
            placed[at] = filler()
        elif roll:
            it = bag[rng.below(len(bag))]
            while not takes(at, it):
                it = bag[rng.below(len(bag))]
            placed[at] = it
        else:
            k = next((k for k, it in enumerate(bag) if takes(at, it)), None)
            if k is None:
                placed[at] = filler()
                continue
            bag[k], bag[0] = bag[0], bag[k]
            placed[at] = bag.pop(0)

    assigned = [placed[i] for i in range(chests)]
    rewards = [placed[chests + s] for s in range(SPOTS)]
    if para < 0:
        return assigned, -1, -1, rewards
    safe = ('Weapon_', 'Armor_', 'Item_')
    if opt['chests'] == 1 and not items[assigned[para]].startswith(safe):
        fits = [i for i, r in enumerate(rows) if not r[2] & FIXED and in_pool(r[2], opt) and items[assigned[i]].startswith(safe) and assigned[i] not in special]
        k = fits[stream(seed, 'old_man/trade').below(len(fits))]
        assigned[para], assigned[k] = assigned[k], assigned[para]
    displaced, assigned[para] = assigned[para], items.index('PlayerStole2')
    if opt['chests'] != 2 and items[displaced].startswith(('Weapon_', 'Armor_', 'Item_')):
        return assigned, para, displaced, rewards
    no = set() if opt['dlc'] else set(dlc_items(items, rows))
    gifts = [i for i, n in enumerate(items) if n.startswith(('Weapon_', 'Armor_', 'Item_')) and i not in special and i not in no]
    return assigned, para, gifts[stream(seed, 'old_man').below(len(gifts))], rewards


LOCKS = (0, 0xFFFFB, 0x60001, 0x30002, 0x9A5A8, 0x200, 0xFFFFB)     # all; Climb, Eat and Armor; Talk, Weapon and Eat; some; Bow; all


def check(items, rows, exe):
    """Compares with the mod's own code (tools/rando_test/data_test.cpp)."""
    import random
    import subprocess
    rnd = random.Random(5)
    n = 0
    for k in range(72):
        seed = rnd.choice(['Zelda', 'ganon 7', 'x', str(rnd.randrange(10 ** 9)), '0'])
        opt = {'chests': k % 3, 'progression': k // 3 % 2, 'old_man_completion': k // 6 % 4, 'hint_currency': k // 24 % 2 * 2 + 1,
               'locked_abilities': LOCKS[k % 7], 'win_conditions': k % 7 % 2 + k % 4 // 2 * 2 + k % 3 // 2 * 12,
               'shrine_entrances': k % 4 % 3 and 1, 'beast_entrances': k % 8 // 4, 'dlc': int(k % 5 < 3)}
        out = subprocess.run([exe, seed] + [str(opt[o]) for o in DEFAULTS], capture_output=True, text=True).stdout.split()
        a, p, o, r = shuffle(items, rows, seed_from_text(seed), opt)
        if [int(v) for v in out] != [p, o] + a + r:
            print(f'shuffle.py: DIFFERS from the mod for seed {seed!r} {opt}')
            return 1
        n += 1
    print(f'shuffle.py: same result as the mod for {n} seed/settings combinations')
    return 0


def read_log(path):
    """The mod's spoiler log: {part: [{column: text}]}. The format is described in rando/spoiler.hpp."""
    parts, rows, names = {}, None, None
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if not line:
            rows = None
        elif line.startswith('#'):
            continue
        elif rows is None:
            rows, names = parts.setdefault(line.strip('[]'), []), None
        else:
            cells = [c.strip() for c in line.split('|')]
            if names is None:
                names = cells
            else:
                rows.append(dict(zip(names, cells)))
    return parts


def check_log(path, exe, romfs):
    """Rebuilds the chests, Koroks and rewards of the mod's spoiler log from the raw data."""
    import subprocess
    import tempfile
    from gen_chest_places import places
    items, rows = build(path)
    where, names = places(path, romfs)
    en = english_names(romfs)
    en.update(own_names())
    en.update({ 'Obj_DungeonClearSeal': 'Spirit Orb', 'PlayerStole2': 'Paraglider', 'Obj_AncientArrow_A_01': 'Ancient Arrow', 'Obj_BombArrow_A_01': 'Bomb Arrow'})
    for i in items:
        en.setdefault(i, i)
    name = lambda i: en[items[i]].replace('\u2019', "'")
    out = os.path.join(tempfile.mkdtemp(prefix='rando_log_'), 'log.txt')
    spots = re.findall(r'\{ \d+u, \d+, \d+, (-?\d+), (-?\d+), (-?\d+) \}', open(os.path.join(RANDO, 'korok_table.hpp')).read())
    assert len(spots) == FIRST_DLC - FIRST_KOROK
    n = 0
    for k in range(12):
        seed, opt = f'seed {k}', dict(zip(DEFAULTS, (k % 3, int(k % 5 > 0), k % 4, 1 + k % 2 * 2, LOCKS[k % 7], k // 2 % 2 + k // 3 % 2 * 2,
                                                 int(k % 4 > 1), int(k % 4 > 2), int(k % 3 > 0 or k == 9))))
        subprocess.run([exe, os.path.join(romfs, 'Pack', 'Bootup_USen.pack'), out, seed] + [str(v) for v in opt.values()],
                       check=True, capture_output=True)
        log = read_log(out)
        a, para, old, rewards = shuffle(items, rows, seed_from_text(seed), opt)
        parts = {}
        parts['KOROKS'] = (sorted((r['X'], r['Y'], r['Z'], r['Item']) for r in log.get('KOROKS', [])),
                           sorted((x, y, z, name(it)) for (x, y, z), it in zip(spots, rewards[FIRST_KOROK:FIRST_DLC]) if it >= 0))
        want = [('Old Man', name(old))] if para >= 0 else []
        for s, it in enumerate(rewards):
            if FIRST_KOROK <= s < FIRST_DLC:
                continue
            shrine = s if s < FIRST_DLC else DLC_MONKS[s - FIRST_DLC]
            who = names[f'Dungeon{shrine:03}'].replace('\u2019', "'") if s < 120 or s >= FIRST_DLC else f'Trade {s - 119}' if s < 150 else \
                ('Revali', 'Mipha', 'Daruk', 'Urbosa', 'Vah Medoh', 'Vah Ruta', 'Vah Rudania', 'Vah Naboris')[s - 150]
            if it >= 0:
                want.append((who, name(it)))
        parts['REWARDS'] = ([(r['Who'], r['Item']) for r in log.get('REWARDS', [])], want)
        want, master = [], []
        for i, region, label, (x, y, z) in where:
            if rows[i][2] & DLC and not opt['dlc']:
                continue
            place = f'{"In" if rows[i][2] & (SHRINE | BEAST | TRIAL) else "Near"} {names[label]}'.replace('\u2019', "'")
            (master if rows[i][2] & MASTER else want).append((place, name(a[i]), str(x), str(y), str(z), name(rows[i][1])))
        for part, rowset in (('CHESTS', want), ('MASTER MODE CHESTS', master)):
            parts[part] = ([tuple(r[c] for c in ('Place', 'Item', 'X', 'Y', 'Z', 'Original')) for r in log.get(part, [])], rowset)
        for part, (got, want) in parts.items():
            if got != want:
                bad = next((w for w in zip(got, want) if w[0] != w[1]), (len(got), len(want)))
                print('shuffle.py: spoiler log DIFFERS in', part, seed, opt, bad)
                return 1
            n += len(got)
    print(f'shuffle.py: {n} spoiler log lines match the raw game data')
    return 0


def own_names():
    """Item actor -> name, for the mod's own items (own_items.hpp)."""
    text = open(os.path.join(RANDO, 'own_items.hpp'), encoding='utf-8').read()
    names = re.findall(r'^    \{u"([^"]+)", u"', text[text.index('kOwnItems[] = {'):], re.M)
    own = [HINT_ITEM] + ABILITIES + SOULS
    assert len(names) == len(own)
    return dict(zip(own, names))


def english_names(romfs):
    """Item actor -> English name, from Msg_USen ActorType/*.msbt (best effort)."""
    import struct
    from formats import Sarc
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup_USen.pack'), 'rb').read())
    msg = Sarc(boot[next(n for n in boot if n.endswith('.ssarc'))])
    names = {}
    for fn, data in msg.items():
        if not fn.startswith('ActorType/'):
            continue
        p, sec = 0x20, {}
        for _ in range(struct.unpack_from('<H', data, 0x0E)[0]):
            mag, size = data[p:p + 4], struct.unpack_from('<I', data, p + 4)[0]
            sec[mag] = data[p + 0x10:p + 0x10 + size]; p = (p + 0x10 + size + 15) & ~15
        lbl, txt = sec[b'LBL1'], sec[b'TXT2']
        n = struct.unpack_from('<I', txt, 0)[0]
        offs = [struct.unpack_from('<I', txt, 4 + 4 * i)[0] for i in range(n)] + [len(txt)]
        texts = [txt[offs[i]:offs[i + 1]].decode('utf-16-le', 'replace').split('\0')[0] for i in range(n)]
        for b in range(struct.unpack_from('<I', lbl, 0)[0]):
            cnt, q = struct.unpack_from('<II', lbl, 4 + 8 * b)
            for _ in range(cnt):
                ln = lbl[q]; label = lbl[q + 1:q + 1 + ln].decode()
                idx = struct.unpack_from('<I', lbl, q + 1 + ln)[0]; q += 1 + ln + 4
                if label.endswith('_Name'):
                    names[label[:-5]] = ''.join(ch for ch in texts[idx] if ch.isprintable())
    return names


def main():
    path, text = sys.argv[1], sys.argv[2]
    items, rows = build(path)
    if text == '--check':
        return check(items, rows, sys.argv[3])
    if text == '--check-log':
        return check_log(path, sys.argv[3], sys.argv[4])
    opt = dict(DEFAULTS)
    romfs = None
    for a in sys.argv[3:]:
        k, eq, v = a.partition('=')
        if eq and k in opt:
            opt[k] = int(v)
        else:
            romfs = a
    assigned, para, old_man, rewards = shuffle(items, rows, seed_from_text(text), opt)
    en = english_names(romfs) if romfs else {}
    en.update(own_names())
    en.setdefault('PlayerStole2', 'Paraglider')

    def label(i):
        return f'{items[i]} ({en[items[i]]})' if items[i] in en else items[i]

    print(f'seed {text!r}, {opt}')
    if para >= 0:
        p = rows[para][3]
        print(f'Paraglider -> chest {rows[para][0]} in {p["unit"]} at {p["pos"]} (vanilla {label(rows[para][1])})')
        print(f'Old Man gives {label(old_man)}')
    else:
        print('Paraglider -> the Old Man, as usual')
    for s, it in enumerate(rewards):
        if it >= 0:
            print(f'{spot_kind(s)} {s}: {label(it)}')
    print('Great Plateau chests (Paraglider-eligible pool, plus anything within 700 of the start):')
    start = (-1099, 1876)
    near = []
    for i, (h, it, fl, c) in enumerate(rows):
        x, _, z = c['pos']
        overworld = not c['unit'].startswith(('Dungeon', 'Remains', 'Set_'))
        d = math.hypot(x - start[0], z - start[1]) if overworld else -1
        if fl & 2 or (overworld and d < 700):
            near.append((c['unit'], d, i))
    for unit, d, i in sorted(near, key=lambda t: (t[1] < 0, t[1], t[0])):
        h, it, fl, c = rows[i]
        where = f'{unit:12} ({c["pos"][0]:6.0f},{c["pos"][1]:4.0f},{c["pos"][2]:6.0f})'
        print(f'  {where}  {label(it):45} -> {label(assigned[i])}')


if __name__ == '__main__':
    sys.exit(main())
