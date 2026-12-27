"""Spoiler for a seed: an offline mirror of rando/generate.hpp and placement.hpp.

Usage: python -I shuffle.py <chests.json> <seed text> [romfs dir for English names] [setting=value ...]
       python -I shuffle.py <chests.json> --check <data_test.exe>
       python -I shuffle.py <chests.json> --check-log <spoiler_test.exe> <romfs dir>

Settings are the preset file's: chests, reward_sources, old_man_completion, hint_currency, locked_abilities, win_conditions
(sums of bits), shrine_entrances, beast_entrances, dlc, master_sword, inventory_slots, ability_start, run_length, needed_regions; Standard values when left out.
Prints where the Paraglider goes, the Old Man's item, the rewards and the new contents of Great Plateau chests.
Must stay in step with Generate() in generate.hpp (--check proves it).
Each function here names the one of the mod it does the same as; whoever changes one has to change the other. The order in which numbers are drawn
is part of that. rows: the chests of gen_chest_table.py, (hash, item, flags, more); opt: the settings; a: the item in each chest.
"""
import math
import os
import re
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_chest_table import (ABILITIES, ABILITY, BEAST, BOOSTS, BREAKABLE, DLC, FIRST, FIXED, MASTER, MASTER_SWORD, NEEDS_ARMOR,  # noqa: E402
                             OWN, PARA, RANDO, SHRINE, SLOTS, SOULS, SPECIALS, TRIAL, WARM, build, dlc_items, fillers)
from gen_quest_table import BALLAD, QUESTS  # noqa: E402

M64 = (1 << 64) - 1


class SplitMix64:
    """The mod's random numbers (ui/text_util.hpp of the SDK, SplitMix64)."""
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
    """Mix64 of the same file."""
    z = ((z ^ (z >> 30)) * 0xBF58476D1CE4E5B9) & M64
    z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & M64
    return z ^ (z >> 31)


def fnv64(data):
    """Fnv64 of the same file."""
    h = 14695981039346656037
    for b in data:
        h = ((h ^ b) * 1099511628211) & M64
    return h


def seed_from_text(t):
    """What is typed as the seed: a number is itself."""
    if t.isdigit():
        return int(t) & M64
    return mix64(fnv64(t.lower().encode()))


def stream(seed, name):
    """Numbers of its own for each part of the world (Stream), so that a change in one leaves the others as they are."""
    return SplitMix64(mix64(seed ^ fnv64(name.encode())))


FIRST_KOROK, FIRST_DLC, FIRST_QUEST, SEEDS = 158, 1058, 1062, 300
ALL_QUESTS = QUESTS + BALLAD
FIRST_BALLAD, SPOTS = FIRST_QUEST + len(QUESTS), FIRST_QUEST + len(ALL_QUESTS)
SLOT_KINDS, NEAR_HEARTS = ((8, 19), (5, 13), (4, 20)), 15
DLC_MONKS = (120, 122, 123, 135)
FROM_SHRINES, FROM_STATUES, FROM_BEASTS, FROM_KOROKS, FROM_QUESTS = 1, 2, 4, 8, 16
DEFAULTS = {'chests': 1, 'reward_sources': 31, 'old_man_completion': 3, 'hint_currency': 1, 'locked_abilities': 0, 'win_conditions': 0,
            'shrine_entrances': 0, 'beast_entrances': 0, 'dlc': 1, 'master_sword': 0, 'inventory_slots': 0, 'ability_start': 0, 'run_length': 1, 'needed_regions': 0}
ALL_LOCKED = 0xFFFFB                        # what 'ability_start' is about
WALK_CHESTS = (946822747, 1313140003)          # kWalkChests
JUMP = 2                                    # part of Climb since logic 8


def spot_vanilla(items, s):
    """The usual reward of spot s (monks, statue trades, Champions, Beasts, Koroks, quests)."""
    if s >= FIRST_QUEST:
        return items.index(ALL_QUESTS[s - FIRST_QUEST][1])
    if FIRST_KOROK <= s < FIRST_DLC:
        return items.index(SPECIALS[7])
    orb, heart, stamina, *souls = (items.index(n) for n in SPECIALS)
    if s < 120 or s >= FIRST_DLC:
        return orb
    if s < 150:
        return heart if s < 140 else stamina
    return souls[s - 150] if s < 154 else heart


def spot_kind(s):
    """Which of reward_sources spot s belongs to (RewardGroup)."""
    return 'monks' if s < 120 or FIRST_DLC <= s < FIRST_QUEST else 'statues' if s < 150 else 'champions' if s < 154 else 'beast_hearts' if s < FIRST_KOROK else 'koroks' if s < FIRST_DLC else 'quests'


def picked_spot(s, opt):
    """Is it part of the shuffle with these settings? (SpotPicked)"""
    group = {'monks': FROM_SHRINES, 'statues': FROM_STATUES, 'koroks': FROM_KOROKS, 'quests': FROM_QUESTS}.get(spot_kind(s), FROM_BEASTS)
    return bool(opt['reward_sources'] & group) and (bool(opt['dlc']) or not is_dlc_spot(s))


def is_dlc_spot(s):
    """IsDlcSpot."""
    return FIRST_DLC <= s < FIRST_QUEST or s >= FIRST_BALLAD


def slots_to_find(opt):
    """Per kind, 40% more than there is use for (SlotsToFind)."""
    return [(most - (1 if opt['inventory_slots'] else usual)) * 7 // 5 for usual, most in SLOT_KINDS]


def in_pool(flags, opt):
    """Does a chest with these flags trade with the others? (InPool)"""
    return not flags & (MASTER | TRIAL) and (opt['dlc'] or not flags & DLC)


def shuffle_group(rows, seed, opt, group, name, a):
    """The chests of Master Mode, or of the Trial of the Sword, among themselves (ShuffleGroup)."""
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
    """The whole world of a seed (Generate). -> as distribute()."""
    a, para, old, rewards = distribute(items, rows, seed, opt)
    shuffle_group(rows, seed, opt, MASTER, 'chests/master', a)
    shuffle_group(rows, seed, opt, TRIAL, 'chests/trial', a)
    free_champion_abilities(items, rows, seed, opt, a, rewards)
    spread_hearts(items, rows, seed, opt, a, rewards, para)
    add_slots(items, rows, seed, opt, a)
    door = entrances(seed, opt)
    region, keys = [chest_region(i, r, door, opt) for i, r in enumerate(rows)], key_regions(seed, opt)
    place_abilities(items, rows, seed, opt, a, para, door, region, keys)
    place_master_sword(items, rows, seed, opt, a, para, region, keys)
    add_weapons(items, rows, seed, opt, a, old)
    gather_champion_abilities(items, rows, seed, opt, a, rewards, para, door, region, keys)
    return a, para, old, rewards


def takes_specials(flags):
    """May what must be found lie in it? (ChestTakesSpecials)"""
    return not flags & (FIXED | BREAKABLE | BEAST | MASTER | TRIAL)


def common_chest(items, rows, a, rng):
    """A random chest with something nobody misses, or -1 (CommonChest)."""
    base = [i for i, r in enumerate(rows) if not r[2] & DLC]
    count = Counter(a[i] for i in base)
    plenty = {i for i, n in enumerate(items) if not must_stay(n) or n.startswith(('Weapon_', 'Armor_')) and count[i] > 1}
    c = [i for i in base if takes_specials(rows[i][2]) and a[i] in plenty]
    return c[rng.below(len(c))] if c else -1


RARE = frozenset(n for n, w in fillers() if w == 1)


def must_stay(name):
    """Not one of the things there is plenty of (IsPlenty)."""
    if name.startswith('PutRupee_'):
        return name == 'PutRupee_Gold'
    return not name.startswith(('Obj_ArrowBundle', 'Obj_FireArrow', 'Obj_IceArrow', 'Obj_ElectricArrow', 'Obj_BombArrow')) and (not name.startswith('Item_') or name in RARE)


def spread_hearts(items, rows, seed, opt, a, rewards, para):
    """Hearts to places that are quick to get to (SpreadHearts)."""
    if not opt['reward_sources'] & FROM_STATUES or opt['master_sword']:
        return
    heart, nut, rng = items.index(SPECIALS[1]), items.index(SPECIALS[7]), stream(seed, 'hearts')
    where = [(a, i, not r[2] & DLC, opt['chests'] and takes_specials(r[2]) and i != para) for i, r in enumerate(rows)]
    where += [(rewards, s, s < 120 or 150 <= s < FIRST_KOROK, True) for s in range(SPOTS)]
    have = sum(at[i] == heart for at, i, close, _ in where if close)
    have += sum(rewards[s] < 0 and spot_vanilla(items, s) == heart for s in range(150, FIRST_KOROK))
    common = {i for i, n in enumerate(items) if n.startswith('Item_') and n not in RARE}
    makes_way = {nut} if opt['reward_sources'] & FROM_KOROKS else common | {items.index(SPECIALS[0])}
    where = [(at, i, close) for at, i, close, free in where if free or not close]
    near = [(at, i) for at, i, close in where if close and at[i] in makes_way]
    far = [(at, i) for at, i, close in where if not close and at[i] == heart]
    while have < NEAR_HEARTS and near and far:
        x, y = rng.below(len(near)), rng.below(len(far))
        near[x][0][near[x][1]], far[y][0][far[y][1]] = heart, near[x][0][near[x][1]]
        near[x], far[y] = near[-1], far[-1]
        near.pop()
        far.pop()
        have += 1


def add_slots(items, rows, seed, opt, a):
    """Slots for gear, if the Koroks don't have them (AddSlots)."""
    if opt['reward_sources'] & FROM_KOROKS or not opt['chests']:
        return
    rng = stream(seed, 'slots')
    for name, n in zip(SLOTS, slots_to_find(opt)):
        for _ in range(n):
            at = common_chest(items, rows, a, rng)
            if at >= 0:
                a[at] = items.index(name)


def place_master_sword(items, rows, seed, opt, a, para, region, keys):
    """The Master Sword into a chest (PlaceMasterSword)."""
    if not opt['master_sword']:
        return
    rng = stream(seed, 'master_sword')
    c = [i for i, r in enumerate(rows) if region[i] in keys and takes_specials(r[2]) and not r[2] & (DLC | FIRST) and i != para and items[a[i]] not in ABILITIES]
    at = c[rng.below(len(c))]
    was, a[at] = a[at], items.index(MASTER_SWORD)
    if must_stay(items[was]):
        to = common_chest(items, rows, a, rng)
        if to >= 0:
            a[to] = was


def add_weapons(items, rows, seed, opt, a, old):
    """One of each weapon that no chest had (AddWeapons)."""
    if not opt['chests']:
        return
    there, rng = {a[i] for i, r in enumerate(rows) if in_pool(r[2], opt)} | {old}, stream(seed, 'weapons')
    for w, name in enumerate(items):
        if name.startswith('Weapon_') and name != MASTER_SWORD and w not in there:
            at = common_chest(items, rows, a, rng)
            if at >= 0:
                a[at] = w


def free_champion_abilities(items, rows, seed, opt, a, rewards):
    """The Champions' abilities away from their Divine Beasts (FreeChampionAbilities)."""
    if not opt['reward_sources'] & FROM_BEASTS:
        return
    first, count = (0, 120) if opt['reward_sources'] & FROM_SHRINES else (150, 8)
    champions, rng = {items.index(n) for n in SPECIALS[3:7]}, stream(seed, 'win/champions')
    where = [(rewards, s) for s in range(120, 150) if opt['win_conditions'] & 2]
    where += [(rewards, s) for s in range(FIRST_QUEST, FIRST_BALLAD) if opt['win_conditions'] & 2]
    where += [(rewards, s) for s in range(FIRST_DLC, SPOTS) if is_dlc_spot(s)] + [(a, i) for i, r in enumerate(rows) if r[2] & DLC]
    for at, s in where:
        if at[s] in champions:
            to = first + rng.below(count)
            while rewards[to] in champions or rewards[to] >= 0 and items[rewards[to]] in SOULS:
                to = first + rng.below(count)
            rewards[to], at[s] = at[s], rewards[to]


def table(name, header):
    """An array of numbers in one of the generated headers."""
    text = open(os.path.join(RANDO, header), encoding='utf-8').read()
    body = re.search(name + r'\[\d+\] = \{(.*?)\};', text, re.S)[1]
    return [int(n, 0) for n in re.findall(r'0x[0-9a-f]+|\d+', body)]


def plateau_needs():
    """What needs_table.hpp says, as lists."""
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


def regions():
    """Regions in the generated headers: {number of a chest: its own}, {gate: its own}, those of the Koroks."""
    text = open(os.path.join(RANDO, 'chest_places.hpp'), encoding='utf-8').read()
    chests, shrines = text[text.index('kRows[kRowCount] = {'):text.index('struct Shrine')], text[text.index('kShrines[136] = {'):]
    gates = [int(r) for r in re.findall(r'\{ \d+, (\d+), -?[\d.]+f', shrines)][:120]
    beasts = open(os.path.join(RANDO, 'entrance_table.hpp'), encoding='utf-8').read()
    gates += [int(r) for r in re.findall(r'\{ (\d+), ', beasts[beasts.index('kBeastGates['):])][:4]
    koroks = open(os.path.join(RANDO, 'korok_table.hpp'), encoding='utf-8').read()
    return ({int(c): int(r) for c, r in re.findall(r'\{ (\d+), \d+, (\d+), ', chests)}, gates,
            [int(r) for r in re.findall(r'\{ \d+u, \d+, (\d+), -?\d+, -?\d+, -?\d+ \}', koroks)])


CHEST_REGIONS, GATE_REGIONS, KOROK_REGIONS = regions()
ALL_REGIONS, PLATEAU_REGION = range(15), 6


def gate_region(inside, door, opt):
    """The region of the entrance to a shrine or a Divine Beast. -1: another one once a beast is cleared (InKeyRegions)."""
    gate = door[inside]
    return -1 if opt['needed_regions'] and gate >= 120 and gate != inside else GATE_REGIONS[gate]


def chest_region(i, row, door, opt):
    """Of what is in a shrine, the region of the entrance leading there (ChestRegion)."""
    unit = row[3]['unit']
    inside = int(unit[7:10]) if row[2] & SHRINE else 999
    return gate_region(inside, door, opt) if inside < 120 else CHEST_REGIONS[i]


def key_regions(seed, opt):
    """Where what is needed can be (KeyRegions)."""
    if not opt['needed_regions']:
        return set(ALL_REGIONS)
    left, rng, picked = [r for r in ALL_REGIONS if r != PLATEAU_REGION], stream(seed, 'regions'), {PLATEAU_REGION}
    for _ in range((14, 8, 5, 3)[opt['needed_regions']]):
        k = rng.below(len(left))
        picked.add(left[k])
        left[k] = left[-1]
        left.pop()
    return picked


def gather_champion_abilities(items, rows, seed, opt, a, rewards, para, door, region, keys):
    """The Champions' abilities into those regions, if they are needed to win (GatherChampionAbilities)."""
    if not opt['needed_regions'] or not opt['win_conditions'] & 2 or not opt['reward_sources'] & FROM_BEASTS:
        return
    powers, rng = {items.index(n) for n in SPECIALS[3:7]}, stream(seed, 'regions/champions')
    stays = powers | {items.index(n) for n in OWN} | {items.index(MASTER_SWORD), items.index(SPECIALS[1])}
    to = [(a, i) for i, r in enumerate(rows) if takes_specials(r[2]) and not r[2] & DLC and i != para and region[i] in keys] if opt['chests'] else []
    to += [(rewards, s) for s in range(120) if gate_region(s, door, opt) in keys] if opt['reward_sources'] & FROM_SHRINES else []
    to = [(at, i) for at, i in to if at[i] not in stays]

    def takes(s, it):
        name = items[it]
        return name in SPECIALS + BOOSTS + OWN or name.startswith('Item_') or (not 154 <= s < FIRST_KOROK and name.startswith('Armor_'))

    def move(at, i, spot):
        for _ in range(1000 if to else 0):
            k = rng.below(len(to))
            other, j = to[k]
            if spot and not takes(i, other[j]):
                continue
            other[j], at[i] = at[i], other[j]
            to[k] = to[-1]
            to.pop()
            return

    for i in range(len(rows)):
        if a[i] in powers and region[i] not in keys:
            move(a, i, False)
    for s in range(SPOTS):
        if rewards[s] in powers:
            there = gate_region(s, door, opt) if s < 120 else gate_region(120 + (s - 150) % 4, door, opt) if 150 <= s < FIRST_KOROK else \
                KOROK_REGIONS[s - FIRST_KOROK] if FIRST_KOROK <= s < FIRST_DLC else -1
            if there not in keys:
                move(rewards, s, True)


def place_abilities(items, rows, seed, opt, a, para, door, region, keys):
    """Link's abilities into chests he can get to without them (PlaceAbilities)."""
    rng, own = stream(seed, 'abilities'), {items.index(n) for n in ABILITIES}
    names = [n[12:] for n in ABILITIES]
    bit = {n: 1 << i for i, n in enumerate(names)}
    picked = [n for i, n in enumerate(names) if i != JUMP and opt['locked_abilities'] >> i & 1]
    given = [] if opt['locked_abilities'] != ALL_LOCKED else ['Sprint', 'Crouch'] if opt['ability_start'] else ['Climb']      # IsStartAbility
    hit = None
    if 'Weapon' in picked:
        hit = 'Bow' if 'Bow' in picked and stream(seed, 'abilities/hit').below(2) else 'Weapon'
    takes = {}

    def pick(fits):
        c = [i for i in range(len(rows)) if fits(i)]
        if opt['run_length'] == 1 or not c:
            return c[rng.below(len(c))] if c else -1
        some = [c[rng.below(len(c))] for _ in range(8)]
        return (min if opt['run_length'] == 0 else max)(some, key=lambda i: (everything(needs(i)) & asks).bit_count())

    def needs(i):            # ChestNeeds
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

    def everything(need):    # with what that takes, and so on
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

    asks = 15 << RUNES | sum(bit[n] for n in picked if n not in given)
    first = ['Climb', 'Eat', 'Talk'] + [hit] * bool(hit)
    rest = [n for n in names if n not in first]
    if opt['run_length'] == 2:
        rest.sort(key=lambda n: n in ('Weapon', 'Bow'))
    for n in first + rest:
        if n not in picked or n in given:
            continue

        def fits(i):
            fl = rows[i][2]
            return (fl & ABILITY and i != para and a[i] not in own and (rows[i][0] in WALK_CHESTS if n == 'Climb' and 'Sprint' in given else bool(fl & FIRST) == (n == 'Climb'))
                    and (n not in ('Eat', 'Talk', hit) or fl & PARA) and not everything(needs(i)) & bit[n])

        shrine = n != 'Climb' and rng.below(3) < (2 if opt['run_length'] == 2 else 1)
        at = pick(lambda i: region[i] in keys and bool(rows[i][2] & SHRINE) == shrine and fits(i))
        if at < 0 and len(keys) < len(ALL_REGIONS):
            at = pick(lambda i: region[i] in keys and fits(i))
        if at < 0:
            at = pick(fits)
        takes[n] = needs(at)
        was, a[at] = a[at], items.index('Obj_Ability_' + n)
        if must_stay(items[was]):
            to = common_chest(items, rows, a, rng)
            if to >= 0:
                a[to] = was


def distribute(items, rows, seed, opt):
    """-> (item index per chest, Paraglider chest or -1, Old Man item or -1, item per spot or -1) (Distribute)."""
    chests = len(rows)
    special = {items.index(n) for n in SPECIALS + BOOSTS + OWN}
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

    def filler():                                       # Handout::Common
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
    spots = [s for s in range(SPOTS) if picked_spot(s, opt)]
    koroks = bool(opt['reward_sources'] & FROM_KOROKS)
    things, nth = [], Counter()
    for s in spots:
        was = spot_vanilla(items, s)
        if was in special:
            if not koroks and not opt['chests'] and items[was] in SPECIALS[:3]:
                nth[was] += 1
                if nth[was] % 3 == 0:
                    continue
            things += [was] * (not FIRST_KOROK + SEEDS <= s < FIRST_DLC)
        elif not roll or was not in bag:
            bag.append(was)
    for name, n in zip(SLOTS, slots_to_find(opt) if koroks else ()):
        things += [items.index(name)] * n
    if opt['win_conditions'] & 1 and opt['reward_sources'] & FROM_BEASTS:                     # the Champions give their souls
        spots = [s for s in spots if not 150 <= s < 154]
        placed.update({chests + 150 + i: items.index(n) for i, n in enumerate(SOULS)})
    rng, done = stream(seed, 'chests/main'), set()

    def mix(v):
        for i in range(len(v) - 1, 0, -1):
            j = rng.below(i + 1)
            v[i], v[j] = v[j], v[i]

    if spots and not koroks and not opt['chests']:
        for k in range(len(things) - 1, -1, -1):
            if len(things) > len(spots) and items[things[k]] == SPECIALS[1]:
                things[k] = things[-1]
                things.pop()
    if things:
        mix(things)
        free = [i for i in members if not rows[i][2] & (BREAKABLE | BEAST) and i != para]
        free += [chests + s for s in spots]
        mix(free)
        for at, it in zip(free, things):
            placed[at] = it
            done.add(at)
    if spots:
        while not roll and len(bag) < len(members) + len(spots) - len(things):
            bag.append(filler())
        spare = stream(seed, 'chests/spare')
        while not roll and len(bag) > len(members) + len(spots) - len(things):
            k = spare.below(len(bag))
            if not must_stay(items[bag[k]]):
                bag[k] = bag[-1]
                bag.pop()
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
    """Compares with the mod's own code (tests/data_test.cpp)."""
    import random
    import subprocess
    rnd = random.Random(5)
    n = 0
    for k in range(126):
        seed = rnd.choice(['Zelda', 'ganon 7', 'x', str(rnd.randrange(10 ** 9)), '0'])
        opt = {'chests': k % 3, 'reward_sources': (31, 0, 31, 0, 1, 2, 4, 8, 16, 7, 21, 30, 23, 6)[k // 3 % 14], 'old_man_completion': k // 6 % 4, 'hint_currency': k // 24 % 2,
               'locked_abilities': LOCKS[k % 7], 'win_conditions': k % 7 % 2 + k % 4 // 2 * 2 + k % 3 // 2 * 12,
               'shrine_entrances': k % 4 % 3 and 1, 'beast_entrances': k % 8 // 4, 'dlc': int(k % 5 < 3),
               'master_sword': k // 2 % 2, 'inventory_slots': k // 5 % 2, 'ability_start': k // 7 % 2, 'run_length': (1, 1, 0, 2)[k // 9 % 4],
               'needed_regions': (0, 0, 3, 1, 2)[k // 2 % 5]}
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
    from gen_quest_table import rows as quest_rows
    title = {q[0]: q[3] for q in quest_rows(romfs)}
    items, rows = build(path)
    where, names = places(path, romfs)
    en = english_names(romfs)
    en.update(own_names())
    en.update({n.replace('_HeroSoul', '_DLC_HeroSoul'): en[n] + ' +' for n in SPECIALS[3:7]})
    en.update({ 'Obj_DungeonClearSeal': 'Spirit Orb', 'PlayerStole2': 'Paraglider', 'Obj_AncientArrow_A_01': 'Ancient Arrow', 'Obj_BombArrow_A_01': 'Bomb Arrow'})
    for i in items:
        en.setdefault(i, i)
    name = lambda i: en[items[i]].replace('\u2019', "'")
    spots = re.findall(r'\{ \d+u, \d+, \d+, (-?\d+), (-?\d+), (-?\d+) \}', open(os.path.join(RANDO, 'korok_table.hpp')).read())
    assert len(spots) == FIRST_DLC - FIRST_KOROK
    n = 0
    with tempfile.TemporaryDirectory(prefix='rando_log_') as tmp:
        out = os.path.join(tmp, 'log.txt')
        for k in range(12):
            seed, opt = f'seed {k}', dict(zip(DEFAULTS, (k % 3, (0, 31, 31, 7, 31, 31, 4, 31, 24, 31, 0, 19)[k], k % 4, 1, LOCKS[k % 7], k // 2 % 2 + k // 3 % 2 * 2,
                                                     int(k % 4 > 1), int(k % 4 > 2), int(k % 3 > 0 or k == 9), k // 2 % 2, k // 4 % 2,
                                                     int(k % 7 == 1), (1, 0, 2)[k // 2 % 3], k // 3 % 4)))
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
                if s >= FIRST_QUEST:
                    if it >= 0:
                        want.append((title[ALL_QUESTS[s - FIRST_QUEST][0]], name(it)))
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
    assert len(names) == len(OWN)
    return dict(zip(OWN, names))


def english_names(romfs):
    """Item actor -> English name, from Msg_USen ActorType/*.msbt (best effort)."""
    from formats import Sarc, msbt
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup_USen.pack'), 'rb').read())
    msg = Sarc(boot[next(n for n in boot if n.endswith('.ssarc'))])
    names = {}
    for fn, data in msg.items():
        if not fn.startswith('ActorType/'):
            continue
        for label, name in msbt(data).items():
            if label.endswith('_Name'):
                names[label[:-5]] = ''.join(ch for ch in name if ch.isprintable())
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
