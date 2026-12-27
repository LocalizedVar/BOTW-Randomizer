"""Writes src/rando/shop_table.hpp: what the shops sell, and what they may sell instead.

Usage: python gen_shop_table.py <romfs dir> <out shop_table.hpp>

Two kinds of shop. COUNTERS: every good is an object of its own on the map, linked to whoever sells
it ("ForSale"); clothes hang on mannequins, whose actor says which piece they sell. TALK SHOPS: a
list the game makes from the seller's .bshop. A seller with goods on a counter has a .bshop too, but
nobody ever sees it: it isn't in here.

Left as they are: the Flamebreaker armor (Goron City) and the Gerudo clothes, which the story needs,
jewelry, dyes, horse gear, pictures, the ancient oven, and what Grante
or the Gerudo sell again once Link has lost it (the goods with a flag, "L" below).
"""
import glob
import os
import re
import struct
import sys
import zlib
from collections import Counter
from concurrent.futures import ProcessPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from formats import Sarc, aamp, byml_load, yaz0_decompress  # noqa: E402
from gen_chest_places import Beco, landmarks, nearest  # noqa: E402
from gen_chest_table import fillers, lying_weapons  # noqa: E402
from scan_maps import units  # noqa: E402
from shuffle import english_names  # noqa: E402

KEEP = {'Npc_goron004', 'Npc_oasis015', 'Npc_oasis001', 'Npc_HatenoVillage001', 'Npc_AncientAssistant001', 'Npc_Assassin_005', 'Npc_SmallOasis008'}
KEEP_START = ('HorseAssociation', 'Npc_AncientDoctor', 'Npc_DressFairy', 'TwnObj_', 'Npc_UMiiVillage010', 'Npc_Zora009',
              'Npc_ValleyVillage010')                # the last: Teba, whose bomb arrows are for Vah Medoh
GOODS = ('Item_', 'Animal_', 'Obj_', 'Weapon_')
ARROWS = ['Obj_ArrowNormal_A_01', 'Obj_ArrowBundle_A_01', 'Obj_ArrowBundle_A_02'] + [
    f'Obj_{k}Arrow_A_{n}' for k in ('Fire', 'Ice', 'Electric', 'Bomb') for n in ('01', '02', '03')]
STUFF, ARROW, WEAPON, HEAD, UPPER, LOWER, ON_HEAD, ON_UPPER, ON_LOWER = range(9)
PARTS = {'Head': 0, 'Upper': 1, 'Lower': 2}


def one(a):
    """One file of the map -> [(who sells, object id, object, place)], and [(who, None, None, place)] for everybody who stands around."""
    name, data = a
    if data[:4] == b'Yaz0':
        data = yaz0_decompress(data)
    if b'ForSale' not in data and b'Npc_' not in data and b'NPC_' not in data:
        return []
    root = byml_load(data)
    objs = root.get('Objs', []) if isinstance(root, dict) else []
    by, out = {o['HashId']: o for o in objs}, []
    for o in objs:
        p = o['Translate']
        p = tuple(p[k] for k in 'XYZ') if isinstance(p, dict) else tuple(p)
        if o['UnitConfigName'].lower().startswith('npc_'):
            out.append((o['UnitConfigName'], None, None, p))
        for lk in o.get('LinksToObj') or []:
            if lk['DefinitionName'] == 'ForSale':
                out.append((by[lk['DestUnitHashId']]['UnitConfigName'], o['HashId'], o['UnitConfigName'], p))
    return out


def shop_objects(d):
    """What a .bshop says: {hash of an object's name: {hash of a value's name: value}}."""
    out = {}
    for name, key, kind, at in aamp(d):
        value = None
        if kind == 0:
            value = d[at] != 0
        elif kind == 2:
            value, = struct.unpack_from('<i', d, at)
        elif kind in (7, 8, 15, 20):                           # texts of any length
            value = d[at:d.index(b'\0', at)].decode()
        out.setdefault(name, {})[key] = value
    return out


def shop_lists(romfs):
    """seller -> (file, {table: [(item, number, needs a flag)]})"""
    # A .bshop names its tables in "Header" (Table01, Table02...); each table has a ColumnNum, and per row ItemName001, ItemNum001 and so on.
    # Everything goes by the crc32 of its name. The seller is the name of the actor's pack.
    h, out = lambda s: zlib.crc32(s.encode()), {}              # noqa: E731
    for p in glob.glob(os.path.join(romfs, 'Actor', 'Pack', '*.sbactorpack')):
        for n, d in Sarc(yaz0_decompress(open(p, 'rb').read())).items() if 'pc_' in p or 'PC_' in p else ():
            if n.endswith('.bshop'):
                o, tables = shop_objects(d), {}
                for i in range(1, (o[h('Header')].get(h('TableNum')) or 0) + 1):
                    name = o[h('Header')][h(f'Table{i:02}')]
                    t = o[h(name)]
                    cells = ('ItemName', 'ItemNum', 'ItemLookGetFlg')
                    tables[name] = [tuple(t.get(h(f'{k}{r:03}')) for k in cells) for r in range(1, t[h('ColumnNum')] + 1)]
                out[os.path.basename(p)[:-12]] = (n, tables)
    return out


def main():
    romfs, dst = sys.argv[1:3]
    boot = Sarc(open(os.path.join(romfs, 'Pack', 'Bootup.pack'), 'rb').read())
    tower = Beco(yaz0_decompress(boot['Ecosystem/MapTower.sbeco']))
    climate_of = {r['AreaNumber']: r.get('Climate') for r in byml_load(yaz0_decompress(boot['Ecosystem/AreaData.sbyml']))}
    area = Beco(yaz0_decompress(boot['Ecosystem/FieldMapArea.sbeco']))
    info = {a['name']: a for a in byml_load(open(os.path.join(romfs, 'Actor', 'ActorInfo.product.sbyml'), 'rb').read())['Actors']}
    names, marks = english_names(romfs), landmarks(romfs)[2]
    with ProcessPoolExecutor(6) as ex:
        found = [r for rs in ex.map(one, ((n, d) for _, n, d in units(romfs)), chunksize=8) for r in rs]
    stands, on_sale = {}, {}
    for who, h, actor, p in found:
        if h is None:
            stands.setdefault(who, p)
        else:
            on_sale.setdefault((who, actor), {})[h] = p
    counters = {who for who, _ in on_sale}

    # 1. The counters. 2. The lists. What a seller has in several of them counts once.
    goods, objects = [], []         # (seller, what, kind, at a counter, few of them, hot, position)
    for (who, actor), at in sorted(on_sale.items()):
        if who in KEEP:
            continue
        kind = ON_HEAD + PARTS[actor.rsplit('_', 1)[1]] if actor.startswith('Mannequin_') else STUFF
        assert kind != STUFF or actor.startswith(GOODS), actor
        p = at[min(at)]
        hot = climate_of[area.at(p[0], p[2])] in ('EldinClimateLv1', 'EldinClimateLv2')
        objects += [(h, len(goods)) for h in at]
        goods.append((who, actor, kind, True, False, hot, p))
    lists, same = shop_lists(romfs), {}
    for who in sorted(lists, key=lambda w: (w.lower(), w)):
        path, tables = lists[who]
        if who in counters or who in KEEP or who.startswith(KEEP_START):
            continue
        if path in same:            # the same shop at another time of day
            same[path].append(who)
            continue
        same[path] = [who]
        most = {}
        for table, rows in tables.items():
            if table in ('Compound', 'Cooking', 'Ancient', 'Update_Additional_Shop', 'AoC_Additional_Shop'):
                continue
            for item, n, flag in rows:
                if not flag:
                    most[item] = max(most.get(item, 0), n)
        for item, n in most.items():
            if item.startswith('Armor_') and re.match(r'Armor_(014|046|048|049|141)_', item) or item.startswith('GameRomHorse') or not item.startswith(GOODS + ('Armor_',)):
                continue
            kind = HEAD + PARTS[item.rsplit('_', 1)[1]] if item.startswith('Armor_') else STUFF
            goods.append((who, item, kind, False, kind == STUFF and 0 < n <= 3, False, stands.get(who)))

    # What may be sold instead: what the shops cook with, the fillers, arrows, weapons, and the clothes they have now.
    wares, armor = [], lambda a: info[a]['systemSameGroupActorName'] if a.startswith('Mannequin_') else a
    cooking = sorted({g[1] for g in goods if g[1].startswith('Item_Material_')})
    for n in sorted({f for f, _ in fillers()} | set(cooking)):
        wares.append((n, n, STUFF))
    wares += [(n, n, ARROW) for n in ARROWS] + [(n, n, WEAPON) for n in lying_weapons()]
    wares += [(a, armor(a), k) for a, k in sorted({(g[1], g[2]) for g in goods if g[2] >= HEAD})]
    index, price = {w[0]: i for i, w in enumerate(wares)}, []
    for a, item, kind in wares:
        d = info.get(item, {})
        buy, sell, mon = (d.get(k) or 0 for k in ('itemBuyingPrice', 'itemSellingPrice', 'monsterShopBuyMamo'))
        if kind == WEAPON and buy <= 0:
            buy = 20 + 10 * (d.get('attackPower') or 5)
        price.append((max(buy, 0), max(sell, 0), max(mon, 0)))
    staple = {index[n] for n in cooking}

    # Where the sellers stand, for the spoiler log.
    where = {}
    for g in goods:
        where.setdefault(g[0], (nearest(marks, g[6][0], g[6][2]), tower.at(g[6][0], g[6][2])) if g[6] else (None, 255))
    labels, sellers = sorted({w[0] for w in where.values() if w[0]}), sorted(where)
    also = [(b, sellers.index(v[0])) for v in same.values() if v[0] in where for b in v[1:]]
    others = sorted({g[1] for g in goods if g[1] not in index})
    L = ['#pragma once', '// GENERATED by datagen/gen_shop_table.py from the 1.9.0 RomFS, which says what is in here and what isn\'t. Do not edit by hand.',
         '#include <cstdint>', '', 'namespace Rando::ShopTable {', '',
         '// kOnHead and so on: a mannequin that wears it.',
         'enum Kind : uint8_t { kStuff, kArrow, kWeapon, kHead, kUpper, kLower, kOnHead, kOnUpper, kOnLower, kKindCount };', '',
         '// What a shop can sell. actor: what stands on the counter, or its name in a list; item: what Link gets.',
         '// Prices of the original game, 0: none. mon: Kilton\'s. staple: used for cooking and hard to find, so somebody always has it.',
         'struct Ware { const char* actor; const char* item; Kind kind; bool staple; uint16_t buy, sell, mon; };',
         f'inline constexpr unsigned kWareCount = {len(wares)};', 'inline constexpr Ware kWares[kWareCount] = {']
    kinds = ['kStuff', 'kArrow', 'kWeapon', 'kHead', 'kUpper', 'kLower', 'kOnHead', 'kOnUpper', 'kOnLower']
    L += [f'    {{"{a}", "{i}", {kinds[k]}, {str(n in staple).lower()}, {b}, {s}, {m}}},  // {names.get(i, "-")}'.encode('ascii', 'replace').decode()
          for n, ((a, i, k), (b, s, m)) in enumerate(zip(wares, price))]
    L += ['};', '', '// Who sells. place: index in kPlaceLabels, region: as in chest_places.hpp; 65535 and 255: they travel.',
          'struct Seller { const char* actor; uint16_t place; uint8_t region; };', f'inline constexpr unsigned kSellerCount = {len(sellers)};',
          'inline constexpr Seller kSellers[kSellerCount] = {']
    L += [f'    {{"{s}", {labels.index(where[s][0]) if where[s][0] else 65535}, {where[s][1]}}},  // {names.get(s, "-")}'.encode('ascii', 'replace').decode() for s in sellers]
    L += ['};', '// The same shop under another name.', 'struct Alias { const char* actor; uint8_t seller; };', f'inline constexpr unsigned kAliasCount = {len(also)};',
          'inline constexpr Alias kAliases[kAliasCount] = {'] + [f'    {{"{a}", {s}}},' for a, s in also]
    L += ['};', '', '// What changes. was: what it is in the original game; item: what Link got. few: at most three of them, so it can be a weapon. hot: near Death Mountain.',
          'struct Good { uint8_t seller; const char* was; const char* item; Kind kind; bool counter, few, hot; };', f'inline constexpr unsigned kGoodCount = {len(goods)};',
          'inline constexpr Good kGoods[kGoodCount] = {']
    L += [f'    {{{sellers.index(w)}, "{a}", "{info.get(a, {}).get('systemSameGroupActorName') or a}", {kinds[k]}, {str(c).lower()}, {str(f).lower()}, {str(h).lower()}}},' for w, a, k, c, f, h, _p in goods]
    objects.sort()
    L += ['};', '', '// The objects on the counters: map object id, and which good it is. Sorted.', 'struct Object { uint32_t hash; uint16_t good; };',
          f'inline constexpr unsigned kObjectCount = {len(objects)};', 'inline constexpr Object kObjects[kObjectCount] = {']
    L += ['    ' + ' '.join(f'{{{h}u, {g}}},' for h, g in objects[i:i + 6]) for i in range(0, len(objects), 6)]
    L += ['};', '', f'inline constexpr unsigned kPlaceCount = {len(labels)};', '// Labels in StaticMsg/LocationMarker.msbt.',
          'inline constexpr const char* kPlaceLabels[kPlaceCount] = {'] + [f'    "{n}",' for n in labels] + ['};', '', '}  // namespace Rando::ShopTable', '']
    open(dst, 'w', newline='\n').write('\n'.join(L))
    print(f'{len(goods)} goods ({sum(g[3] for g in goods)} on counters, {len(objects)} objects) of {len(sellers)} sellers, {len(wares)} wares, {len(staple)} staples -> {dst}')
    print('kinds', dict(Counter(kinds[g[2]] for g in goods)), 'few', sum(g[4] for g in goods), 'hot', sum(g[5] for g in goods), 'not wares:', others)
    print('left alone:', sorted(w for w in lists if w not in where and w not in {a for a, _ in also}), sorted(counters - set(where)))
    print('without a price:', [w[0] for w, p in zip(wares, price) if not p[0]])


if __name__ == '__main__':
    main()
