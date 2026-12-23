"""Generate the table of conversations the Talk item locks (rando/talk_table.hpp).

Usage: python -I gen_talk_table.py <romfs> <out talk_table.hpp>

Pressing A next to someone starts an entry point of an event flow, named Talk or
..._Talk. While Link can't talk, such an entry has to lead to one line of nonsense
and nothing else. The mod does that in memory (rando/talk.hpp): it turns one event of
the flow into a copy of a Demo_Talk action the flow already has, with its own text and
nothing after it, and points the entries there.

Per flow and speaker this table says:
  line    the Demo_Talk action to copy: the first one the conversation can reach
  victim  the event that is overwritten: one that only locked entries can reach, so
          that nothing else in the flow changes
  entries which entry points to turn, by index, with the event they start at

  next    where the flow goes on after that event; none for a conversation
  lock    what Link is missing: Talk, or Ride

Scenes that start by themselves and move the story on (SCENES) can't be cut short like
that: the Old Man says one line of nonsense in them, and then the scene goes on with its
own ending. Such a row turns no entries. With line = none, only `next` of the event changes.

A flow's actions are only known to the game if they can be reached when the event is set
up. talk.hpp shows it the original flow then. So a line has to be one that every entry of
its row can reach, by the same speaker (check_events.py).

kFiles are the message files people speak from, by the hash of their name, kOthers the
lines in them that belong to a book, an oven and so on. While Link can't talk, everything
else in them is nonsense, too, whoever starts it: calls from afar, shops, cutscenes.

Left alone: cutscenes (Demo*), shrine monks, statues, books, signs and everything
else that isn't a person, and conversations that something else than Link starts.
A conversation that goes on in another flow before anyone speaks is locked there.
"""
import os
import sys
from collections import defaultdict
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from evfl import read_bfevfl  # noqa: E402
from formats import Sarc, yaz0_decompress  # noqa: E402

NONE = 0xFFFF
PEOPLE = ('Npc_', 'NPC_', 'subchallnpc', 'TwnObj_Village_Korok_DekuTree', 'Dm_Npc_Hyrule_KingSoul')
NOT_PEOPLE = ('Npc_DungeonPriest',)
SKIP_FLOWS = ('Demo', 'Test_', 'Dummy', 'InitTalk')
# These start by themselves. Each sets its flags later on, so it starts again the next time
# Link comes near: the Old Man on the Temple of Time, and by his fire, once Link has taken
# his apple or torch.
ALSO = {('FindDungeon', 'Demo154_0'), ('Npc_King_Vagrant001', 'Apple'), ('Npc_King_Vagrant001', 'Torch')}

# The Old Man after the tower, the first and the last shrine: (event, line or None, next).
SCENES = {
    'Npc_King_Parasail002': [(1, 1, 51), (97, None, 112)],
    'Npc_King_Parasail004': [(6, 6, 61)],
    'Npc_King_Parasail005': [(31, None, 23), (13, 13, NONE)],
}
# Sidon asks Link to climb on. Without Riding he says so instead: what he usually says
# without the armor, with our text.
RIDES = [('Water_Relic', 'Step1_1_Npc_ZoraB001_Talk', 467)]
# Lines for everyone: beds, pots, monks.
NOT_FILES = ('Common',)
TALK, RIDE = 0, 1


def fnv32(text, h=2166136261):
    for b in text.encode():
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def spoken(flows):
    """-> (message files people speak from, [(file, label)] of what others say in them)."""
    who = defaultdict(lambda: defaultdict(set))
    for k, fc in flows.items():
        for e in fc['events']:
            text = (e.get('params') or {}).get('MessageId') if e['type'] == 'action' else None
            if isinstance(text, str) and text.startswith('EventFlowMsg/') and ':' in text:
                file, label = text[13:].split(':', 1)
                who[file][label].add((person(e['actor']), k.startswith(SKIP_FLOWS)))
    files = sorted(f for f, labels in who.items() if f not in NOT_FILES and (True, False) in set().union(*labels.values()))
    return files, sorted((f, n) for f in files for n, by in who[f].items() if not any(p for p, _ in by))


def read_pack(path):
    out = {}
    for name, data in Sarc(open(path, 'rb').read()).items():
        if name.endswith('.bfevfl'):
            for fc in read_bfevfl(yaz0_decompress(data)):
                out[fc['name']] = fc
    return out


def read_flows(romfs):
    folder = os.path.join(romfs, 'Event')
    paths = [os.path.join(folder, f) for f in sorted(os.listdir(folder)) if f.endswith('pack')]
    paths += [os.path.join(romfs, 'Pack', f) for f in ('Bootup.pack', 'TitleBG.pack')]
    flows = {}
    with Pool(4) as pool:
        for found in pool.imap(read_pack, paths, 8):
            for k, fc in found.items():
                assert k not in flows or len(flows[k]['events']) == len(fc['events']), k
                flows.setdefault(k, fc)
    return flows


def after(e):
    t = e['type']
    if t in ('action', 'join', 'subflow'):
        return [e['next']]
    if t == 'switch':
        return list(e['cases'].values())
    return e['forks'] + [e['join']]


def order(fc, start):
    """Every event an entry can reach in its own flow, nearest first."""
    seen, queue = [], [start]
    done = set()
    while queue:
        i = queue.pop(0)
        if i == NONE or i in done:
            continue
        done.add(i)
        seen.append(i)
        e = fc['events'][i]
        if e['type'] == 'subflow' and not e['flowchart'] and e['entry'] in fc['entry_points']:
            queue.append(fc['entry_points'][e['entry']]['event'])
        queue += after(e)
    return seen


def is_line(e):
    p = e.get('params') or {}
    return (e['type'] == 'action' and e['action'] == 'Demo_Talk' and isinstance(p.get('MessageId'), str) and ':' in p['MessageId']
            and 'IsCloseMessageDialog' in p)


def person(name):
    return name.startswith(PEOPLE) and not name.startswith(NOT_PEOPLE)


def is_talk(flow, entry):
    return (entry.endswith('Talk') and not flow.startswith(SKIP_FLOWS)) or (flow, entry) in ALSO


def build(flows):
    reach = {(k, en): order(fc, ep['event']) for k, fc in flows.items() for en, ep in fc['entry_points'].items()}
    line = {}
    for key, events in reach.items():
        hit = [i for i in events if is_line(flows[key[0]]['events'][i])]
        if hit:
            line[key] = hit[0]
    # who starts an entry: (flow, its entries that lead there)
    callers, cutscene = defaultdict(set), set()
    for k, fc in flows.items():
        for i, e in enumerate(fc['events']):
            p = e.get('params') or {}
            if e['type'] == 'subflow':
                target = (e['flowchart'] or k, e['entry'])
                callers[target] |= {(k, en) for en in fc['entry_points'] if i in reach[(k, en)]}
            elif e.get('action') == 'Demo_CallDemo':
                cutscene.add((p.get('DemoName'), p.get('EntryPointName')))

    talks = {key for key in reach if is_talk(*key) and reach[key]}
    chosen = {key for key in talks if key in line}
    # Conversations that are handed on to another flow before anyone speaks.
    for key in sorted(talks - chosen):
        todo, seen = [key], set()
        while todo:
            k, en = todo.pop(0)
            if (k, en) in seen or (k, en) not in reach:
                continue
            seen.add((k, en))
            if (k, en) in line and (k, en) != key:
                chosen.add((k, en))
                continue
            todo += [(e['flowchart'], e['entry']) for e in (flows[k]['events'][i] for i in reach[(k, en)])
                     if e['type'] == 'subflow' and e['flowchart'] and e['flowchart'] != 'InitTalk']
    def speaker(key):
        e = flows[key[0]]['events'][line[key]]
        return e['actor'], e.get('actor_sub') or ''

    chosen = {key for key in chosen if person(speaker(key)[0]) and not key[0].startswith(SKIP_FLOWS)}
    # Only what Link starts himself: every way in has to be a conversation, too.
    dropped = set()
    while True:
        bad = {key for key in chosen if key in cutscene or (not is_talk(*key) and not callers[key] <= talks | chosen)
               or any(c not in talks and c not in chosen for c in callers[key])}
        if not bad:
            break
        dropped |= bad
        chosen -= bad

    rows, lost = [], []
    for k in sorted({k for k, _ in chosen}):
        fc = flows[k]
        names = list(fc['entry_points'])
        mine = [en for en in names if (k, en) in chosen]
        others = set()
        for en in names:
            if en not in mine:
                others |= set(reach[(k, en)])
        taken = set()
        lines = {line[(k, en)] for en in mine}
        for who in sorted({speaker((k, en)) for en in mine}):
            group = [en for en in mine if speaker((k, en)) == who]
            free = [i for en in group for i in reach[(k, en)] if i not in others and i not in taken]
            free = [i for i in free if i not in lines] or free
            if not free:
                lost += [(k, en) for en in group]
                continue
            taken.add(free[0])
            rows.append((k, free[0], line[(k, group[0])], [(names.index(en), fc['entry_points'][en]['event'], en) for en in group], NONE, TALK))
    for k, scene in SCENES.items():
        rows += [(k, event, NONE if said is None else said, [], follow, TALK) for event, said, follow in scene]
    for k, en, event in RIDES:
        ep = flows[k]['entry_points']
        rows.append((k, event, event, [(list(ep).index(en), ep[en]['event'], en)], NONE, RIDE))
    # One event, one row.
    assert len({r[:2] for r in rows}) == len(rows)
    return sorted(rows, key=lambda r: r[0]), sorted(dropped), lost, talks


def main():
    romfs, dst = sys.argv[1], sys.argv[2]
    flows = read_flows(romfs)
    rows, dropped, lost, talks = build(flows)
    # The copy may only be made if the flow is what it was when this was written.
    entries, first = [], 0
    files, others = spoken(flows)
    file_ids, other_ids = sorted(fnv32(f) for f in files), sorted(fnv32(':' + n, fnv32(f)) for f, n in others)
    assert len(set(file_ids)) == len(files) and len(set(other_ids)) == len(others)
    L = ['#pragma once',
         '// GENERATED by datagen/gen_talk_table.py from the 1.9.0 RomFS event flows.',
         '// Do not edit by hand. What the columns mean is explained there and in talk.hpp.',
         '#include <cstdint>', '',
         'namespace WiiXLaunch::BotW::Rando::TalkTable {', '',
         'struct Entry { uint16_t index, event; };        // entry point, and the event it starts at',
         f'inline constexpr uint16_t kNone = {NONE};',
         'enum : uint8_t { kTalk, kRide };',
         'struct Row { const char* flow; uint16_t victim, line, first, count, events, next; uint8_t lock; };',
         f'inline constexpr unsigned kRowCount = {len(rows)}, kEntryCount = {sum(len(r[3]) for r in rows)};',
         f'inline constexpr unsigned kFileCount = {len(files)}, kOtherCount = {len(others)};', '',
         '// Sorted by flow.', 'inline constexpr Row kRows[kRowCount] = {']
    for k, victim, line, group, follow, lock in rows:
        L.append(f'    {{"{k}", {victim}, {line}, {first}, {len(group)}, {len(flows[k]["events"])}, {follow}, {("kTalk", "kRide")[lock]}}},')
        entries += [(i, ev) for i, ev, _ in group]
        first += len(group)
    L += ['};', '', 'inline constexpr Entry kEntries[kEntryCount] = {']
    for i in range(0, len(entries), 10):
        L.append('    ' + ' '.join(f'{{{a}, {b}}},' for a, b in entries[i:i + 10]))
    for what, ids in (('// Message files people speak from: Fnv32 of the name after "EventFlowMsg/". Sorted.\ninline constexpr uint32_t kFiles[kFileCount]', file_ids),
                      ('// What others say in them: Fnv32 of "file:label". Sorted.\ninline constexpr uint32_t kOthers[kOtherCount]', other_ids)):
        L += ['};', '', what + ' = {']
        L += ['    ' + ' '.join(f'{v}u,' for v in ids[i:i + 10]) for i in range(0, len(ids), 10)]
    L += ['};', '', '}  // namespace WiiXLaunch::BotW::Rando::TalkTable', '']
    open(dst, 'w', newline='\n').write('\n'.join(L))
    print(f'{len(flows)} flows, {len(talks)} conversations -> {len(rows)} rows, {len(entries)} entries; '
          f'{len(dropped)} also start by themselves, {len(lost)} without a free event; {len(files)} message files, {len(others)} lines in them by others')
    if '-v' in sys.argv:
        print('start by themselves:', dropped)
        print('no free event:', lost)
        most = sorted(rows, key=lambda r: -len(r[3]))[:3]
        print('largest:', [(r[0], len(r[3])) for r in most], 'per flow at most', max(sum(1 for r in rows if r[0] == k) for k in {r[0] for r in rows}))


if __name__ == '__main__':
    main()
