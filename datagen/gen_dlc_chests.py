"""Lists the treasure chests that only exist with the Expansion Pass.

Usage: python -I gen_dlc_chests.py <romfs dir of the DLC> [out/chests_dlc.json]

With the DLC installed the game loads its own copy of the overworld (Pack/AocMainField.pack).
Every chest of the base game is in there, too, with the same HashId and item, so
chests_190.json holds for both and only what is new is listed here. `group`:
  field   the overworld, the shrines and the Final Trial: shuffled with everything else
  master  IsHardModeActor: they only appear in Master Mode, so they trade among themselves
  trial   the Trial of the Sword, where Link brings nothing: among themselves, too
Left out, so nothing touches them: the chests of the One-Hit Obliterator's camps
(IsIchigekiActor, they are gone once that quest is over), a shrine's small key, and the
Travel Medallion, whose quest is about that very item.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from formats import byml_load  # noqa: E402
from scan_maps import units  # noqa: E402

KEEP = {'KeySmall', 'Obj_WarpDLC'}


def main():
    romfs = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(HERE, 'out', 'chests_dlc.json')
    base = {r['hash_id']: r['drop_actor'] for r in json.load(open(os.path.join(HERE, 'out', 'chests_190.json')))}
    rows, links, same = {}, {}, set()
    for src, name, data in units(romfs):
        root = byml_load(data)
        unit = name.rsplit('/', 1)[-1].replace('.smubin', '')
        for o in root.get('Objs', []) if isinstance(root, dict) else []:
            for link in o.get('LinksToObj') or []:
                links.setdefault(link.get('DestUnitHashId'), set()).add(link.get('DefinitionName'))
            p, h = o.get('!Parameters') or {}, o['HashId']
            if not o['UnitConfigName'].startswith('TBox') or 'DropActor' not in p:
                continue
            if h in base:
                assert base[h] == p['DropActor'], (h, base[h], p['DropActor'])
                same.add(h)
                continue
            if p['DropActor'] in KEEP or p.get('IsIchigekiActor'):
                continue
            row = {'unit': unit, 'hash_id': h, 'actor': o['UnitConfigName'], 'drop_actor': p['DropActor'],
                   'pos': [round(float(v), 2) for v in o['Translate']],
                   'group': 'trial' if '/AocField/' in name else 'master' if p.get('IsHardModeActor') else 'field'}
            assert rows.setdefault(h, row)['drop_actor'] == row['drop_actor']
    rows = sorted(rows.values(), key=lambda r: (r['unit'], r['hash_id']))
    for r in rows:
        r['linked_by'] = sorted(links.get(r['hash_id'], ()))
    json.dump(rows, open(out, 'w'), indent=1)
    print(len(rows), 'new chests:', {g: sum(r['group'] == g for r in rows) for g in ('field', 'master', 'trial')}, '-', len(same), 'of the base game seen again')


if __name__ == '__main__':
    main()
