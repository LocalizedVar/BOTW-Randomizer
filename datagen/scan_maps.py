"""Scan every map unit in a BotW RomFS dump and list item-bearing objects.

Usage: python -I scan_maps.py <romfs dir> <out.json>

Sources: loose Map/**/*.smubin, plus every *.smubin inside every Pack/*.pack
(the overworld Static units live in TitleBG.pack on Switch; shrines in
DungeonNNN.pack; Divine Beasts in Remains*.pack).

Output: every object that has a !Parameters.DropActor, with its map unit,
HashId, actor, position and parameters. A map unit can appear both loose and
in a pack (the pack copy is what the game loads first); duplicates by
(unit, HashId) are kept once, the pack copy preferred.
"""
import json
import os
import sys
from collections import Counter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from formats import Sarc, byml_load  # noqa: E402


def units(romfs):
    for dp, _dn, fns in os.walk(os.path.join(romfs, 'Map')):
        for fn in fns:
            if fn.endswith('.smubin'):
                p = os.path.join(dp, fn)
                yield 'loose', os.path.relpath(p, romfs).replace('\\', '/'), open(p, 'rb').read()
    pack_dir = os.path.join(romfs, 'Pack')
    for fn in sorted(os.listdir(pack_dir)):
        if not fn.endswith('.pack'):
            continue
        try:
            sarc = Sarc(open(os.path.join(pack_dir, fn), 'rb').read())
        except Exception as ex:          # noqa: BLE001 - report and continue
            print('  skip', fn, ex)
            continue
        for name, data in sarc.items():
            if name.endswith('.smubin'):
                yield 'Pack/' + fn, name, data


def add_links(romfs, path):
    """Adds `linked_by` to a finished list: what other objects do to each one. 'Create' makes
    it appear, 'Freeze' keeps it in ice, ... (scan_maps.py <romfs> <list> --links)"""
    by = {}
    for _src, _name, data in units(romfs):
        root = byml_load(data)
        for o in root.get('Objs', []) if isinstance(root, dict) else []:
            for link in o.get('LinksToObj') or []:
                by.setdefault(link.get('DestUnitHashId'), set()).add(link.get('DefinitionName'))
    rows = json.load(open(path))
    for r in rows:
        r['linked_by'] = sorted(by.get(r['hash_id'], ()))
    json.dump(rows, open(path, 'w'), indent=1)
    print(len(rows), 'objects,', sum(1 for r in rows if r['linked_by']), 'with something linked to them')


def main():
    romfs, out = sys.argv[1], sys.argv[2]
    if '--links' in sys.argv:
        return add_links(romfs, out)
    found = {}
    unit_count = Counter()
    for src, name, data in units(romfs):
        unit = name.rsplit('/', 1)[-1].replace('.smubin', '')
        unit_count[src.split('/')[0]] += 1
        root = byml_load(data)
        if not isinstance(root, dict):
            unit_count['non-dict root'] += 1
            continue
        for o in root.get('Objs', []):
            p = o.get('!Parameters') or {}
            if 'DropActor' not in p:
                continue
            key = (unit, o.get('HashId'))
            if key in found and found[key]['source'].startswith('Pack/'):
                continue
            found[key] = {
                'unit': unit,
                'file': name,
                'source': src,
                'hash_id': o.get('HashId'),
                'actor': o.get('UnitConfigName'),
                'drop_actor': p.get('DropActor'),
                'pos': [round(v, 2) for v in o.get('Translate', [0, 0, 0])],
                'params': p,
                'links': [l.get('DefinitionName') for l in o.get('LinksToObj', [])],
            }
    rows = sorted(found.values(), key=lambda r: (r['unit'], r['hash_id'] or 0))
    json.dump(rows, open(out, 'w'), indent=1)
    print('map units scanned:', dict(unit_count))
    print('objects with DropActor:', len(rows))
    kinds = Counter(r['actor'].split('_')[0] + '_' + r['actor'].split('_')[1] if r['actor'].count('_') else r['actor'] for r in rows)
    print('by actor family:', kinds.most_common(25))


if __name__ == '__main__':
    main()
