"""Checks rando/events.hpp's patch list and talk_table.hpp against the game's event files.

Usage: python -I check_events.py <romfs dir>
Every patched event must exist, be a "receive an item" step and hold the value
the mod expects to replace.
"""
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from evfl import read_bfevfl  # noqa: E402
from formats import Sarc, dlc_romfs, yaz0_decompress  # noqa: E402
import gen_talk_table as talk  # noqa: E402

HEADER = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'rando', 'events.hpp')


def main():
    text = open(HEADER, encoding='utf-8').read()
    seeds = text[text.index('kSeedChecks[] = {'):]
    seeds = seeds[:seeds.index('\n};')]
    text = text[text.index('kPatches[] = {'):]
    want = re.findall(r'\{"(\w+)", (\d+), "(\w+)", "(\w+)"\}', text[:text.index('\n};')])
    assert len(want) == 12, len(want)
    quests = open(os.path.join(os.path.dirname(HEADER), 'quest_table.hpp'), encoding='utf-8').read()
    calls = [(f, i, 'CheckTargetActorName', v) for f, i, v in re.findall(r'\{"(\w+)", (\d+), "(\w+)", \d+\}', quests)]
    assert len(calls) == int(re.search(r'kCallCount = (\d+)', quests)[1])
    seeds = [(f, i, 'PorchItemName', 'Obj_KorokNuts') for f, i in re.findall(r'\{"(\w+)", (\d+)\}', seeds)]
    assert len(seeds) == 18, len(seeds)
    want += calls + seeds
    flows = {w[0] for w in want}
    romfs, events = sys.argv[1], {}
    packs = [p for n in flows for p in glob.glob(os.path.join(romfs, 'Event', n + '.*pack'))]
    dlc = [p for p in glob.glob(os.path.join(dlc_romfs(romfs), 'Event', '*.*pack')) if os.path.basename(p).split('.')[0] in flows] if have_dlc(romfs) else []
    for p in packs + dlc + sorted(glob.glob(os.path.join(romfs, 'Pack', '*.pack'))):
        if flows <= set(events):
            break
        try:
            sarc = Sarc(yaz0_decompress(open(p, 'rb').read()))
        except (AssertionError, ValueError, KeyError, IndexError):
            continue
        for name, data in sarc.items():
            if name.endswith('.bfevfl') and os.path.basename(name)[:-7] in flows:
                for f in read_bfevfl(yaz0_decompress(data)):
                    events[f['name']] = f['events']
    bad = 0
    first = open(os.path.join(romfs, 'System', 'Version.txt')).read().strip() == '1.0.0'          # without the DLC's shrines
    for flow, i, key, value in want:
        e = events[flow][int(i)] if flow in events and int(i) < len(events[flow]) else {}
        if (first or flow not in events) and (flow.startswith('Demo622') and (first or not have_dlc(romfs)) or flow == 'Demo604_0' and first):
            continue
        ok = e.get('query') == 'HasPorchItem' if key == 'PorchItemName' else e.get('type') == 'subflow' and e.get('entry') in ('GetItemByName', 'GetMatome', 'GetItemByNameMatome')
        if not ok or (e.get('params') or {}).get(key) != value:
            print(f'check_events.py: {flow} event {i} is not what the mod expects: {e}')
            bad += 1
    print(f'check_events.py: {len(want) - bad} of {len(want)} patched events match the game files')
    return bad + check_sword(romfs) + check_dlc_monks(romfs) + check_talk(romfs) != 0


def have_dlc(romfs):
    try:
        return bool(dlc_romfs(romfs))
    except AssertionError:
        return False


def check_sword(romfs):
    """sword.hpp: the entry that starts at another of the Great Deku Tree's lines."""
    text = open(os.path.join(os.path.dirname(HEADER), 'sword.hpp'), encoding='utf-8').read()
    count, entry, was, now = map(int, re.search(r'kFlowEvents = (\d+), kEntry = (\d+), kFrom = (\d+), kTo = (\d+)', text).groups())
    for name, data in Sarc(yaz0_decompress(open(os.path.join(romfs, 'Event', 'Get_MasterSword.sbeventpack'), 'rb').read())).items():
        if name.endswith('.bfevfl'):
            f = read_bfevfl(yaz0_decompress(data))[0]
    e, starts = f['events'], list(f['entry_points'].items())
    ok = (f['name'] == 'Get_MasterSword' and len(e) == count and starts[entry][0] == 'NukiGameDekuHint' and starts[entry][1]['event'] == was
          and e[now]['action'] == 'Demo_Talk' and e[now]['params']['MessageId'].startswith('EventFlowMsg/Get_MasterSword:Deku_Cancel'))
    print('check_events.py: the pedestal of the Master Sword is ' + ('what the mod expects' if ok else 'NOT what the mod expects'))
    return not ok


def check_dlc_monks(romfs):
    """placement.hpp's kDlcMonks: the shrines of the DLC that end with Demo604_0's Spirit Orb. Skipped without a dump of the DLC."""
    text = open(os.path.join(os.path.dirname(HEADER), 'placement.hpp'), encoding='utf-8').read()
    want = [int(n) for n in re.search(r'kDlcMonks\[\] = \{(.*?)\}', text)[1].split(',')]
    try:
        packs = os.path.join(dlc_romfs(romfs), 'Pack')
    except AssertionError:
        return 0
    have = []
    for n in range(120, 136):
        for name, data in Sarc(open(os.path.join(packs, f'Dungeon{n}.pack'), 'rb').read()).items():
            if name.endswith(f'Dungeon{n}_Static.smubin') and b'Demo604_0' in yaz0_decompress(data):
                have.append(n)
    print(f'check_events.py: {len(have)} monks of the DLC give a Spirit Orb' + ('' if have == want else f', NOT the ones the mod expects: {have}'))
    return have != want


def check_talk(romfs):
    """Applies talk_table.hpp to the flows the way talk.hpp does, and looks at the result:
    a locked entry leads to one line and nothing else, a scene that can't be cut short to
    one line and its own ending, every other entry to what it did before. Everything that
    is left has to be reachable in the original flow, or the game knows no action for it."""
    version = open(os.path.join(romfs, 'System', 'Version.txt')).read().strip()
    text = open(os.path.join(os.path.dirname(HEADER), 'talk_table_100.hpp' if version == '1.0.0' else 'talk_table.hpp'), encoding='utf-8').read()
    rows = [(r[0],) + tuple(int(v) for v in r[1:7]) + (r[7],)
            for r in re.findall(r'\{"(\w+)", (\d+), (\d+), (\d+), (\d+), (\d+), (\d+), (kTalk|kRide)\}', text)]
    if version in ('1.5.0', '1.6.0'):                    # talk.hpp knows this one, too
        rows = [r[:5] + (262,) + r[6:] if r[0] == 'MiniGame_HorseRace' else r for r in rows]
    entries = [(int(a), int(b)) for a, b in re.findall(r'\{(\d+), (\d+)\}', text)]
    assert [r[0] for r in rows] == sorted(r[0] for r in rows) and sum(r[4] for r in rows) == len(entries)
    assert len(rows) == int(re.search(r'kRowCount = (\d+)', text).group(1))
    flows, bad, locked, scenes = talk.read_flows(romfs), 0, 0, 0
    for lock in ('kTalk', 'kRide'):
        for name in sorted({r[0] for r in rows if r[7] == lock}):
            fc, mine = flows[name], [r for r in rows if r[0] == name and r[7] == lock]
            names, old = list(fc['entry_points']), [dict(e) for e in fc['events']]
            starts = {n: ep['event'] for n, ep in fc['entry_points'].items()}
            before = {n: talk.order(fc, e) for n, e in starts.items()}
            does = lambda i: (old[i].get('actor'), old[i].get('actor_sub'), old[i].get('action'))      # noqa: E731
            turned, said, changed = {}, set(), set()
            for _, victim, line, first, count, events, follow, _ in mine:
                ok = len(old) == events and victim not in changed
                changed.add(victim)
                if line == talk.NONE:
                    ok = ok and count == 0 and old[victim]['type'] == 'action'
                    fc['events'][victim] = dict(old[victim], next=follow)
                else:
                    ok = ok and talk.is_line(old[line]) and talk.person(old[line]['actor'])
                    ok = ok and len(old[line]['params']) <= 16 and len(old[line]['params']['MessageId'].split(':')[0]) + 12 <= 78     # talk.hpp's room
                    fc['events'][victim] = dict(old[line], next=follow)
                    said.add(victim)
                for i, event in entries[first:first + count]:
                    ok = ok and i < len(names) and starts[names[i]] == event and names[i] not in turned
                    ok = ok and does(line) in {does(e) for e in before[names[i]]}
                    fc['entry_points'][names[i]]['event'] = victim
                    turned[names[i]] = victim
                if not ok:
                    print(f'check_events.py: talk_table.hpp does not fit {name}, event {victim}')
                    bad += 1
            for n in names:
                now = talk.order(fc, fc['entry_points'][n]['event'])
                if n in turned:
                    locked += 1
                    fine = now == [turned[n]]
                elif changed & set(before[n]):
                    # A scene: one line, no choice, nothing new, and it still ends by saving the game.
                    scenes += 1
                    lines = [i for i in now if fc['events'][i].get('action') in ('Demo_Talk', 'Demo_TalkASync') and talk.person(fc['events'][i]['actor'])]
                    fine = (name in talk.SCENES and len(lines) == 1 and lines[0] in said and set(now) <= set(before[n])
                            and not any(str(fc['events'][i].get('query')).startswith('GeneralChoice') for i in now)
                            and {str(e.get('params')) for i in before[n] for e in [old[i]] if e.get('action') in ('Demo_FlagON', 'Demo_FlagOFF', 'Demo_AdvanceQuest', 'Demo_AutoSave')}
                            == {str(e.get('params')) for i in now for e in [old[i]] if e.get('action') in ('Demo_FlagON', 'Demo_FlagOFF', 'Demo_AdvanceQuest', 'Demo_AutoSave')})
                else:
                    fine = now == before[n]
                if not fine:
                    print(f'check_events.py: {name}<{n}> goes wrong: {now}')
                    bad += 1
            fc['events'] = old
            for n in names:
                fc['entry_points'][n]['event'] = starts[n]
    if scenes != len(talk.SCENES):
        print(f'check_events.py: {scenes} scenes')
        bad += 1
    print(f'check_events.py: {locked} conversations in {len({r[0] for r in rows})} flows can be locked and {scenes} scenes cut short, {bad} wrong')
    return bad


if __name__ == '__main__':
    sys.exit(main())
