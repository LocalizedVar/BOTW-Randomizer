"""Read-only BFEVFL (event flow, version 3, little endian) reader.

  flows = read_bfevfl(bytes) -> list of Flowchart dicts:
     {'name', 'actors': [{'name','sub','arg','actions':[..],'queries':[..],'params'}],
      'events': [{'idx','name','type', ...}], 'entry_points': {name: {'event': idx, 'subflows': [...]}}}

Pointers in the file are offsets from the start of the file (unrelocated).
Written from the evfl format description (leoetlino's evfl). The reader
checks every magic and fails loudly instead of guessing.
"""
import struct

EV_TYPES = {0: 'action', 1: 'switch', 2: 'fork', 3: 'join', 4: 'subflow'}


class R:
    def __init__(self, d):
        self.d = d

    def u8(self, o): return self.d[o]
    def u16(self, o): return struct.unpack_from('<H', self.d, o)[0]
    def u32(self, o): return struct.unpack_from('<I', self.d, o)[0]
    def s32(self, o): return struct.unpack_from('<i', self.d, o)[0]
    def f32(self, o): return struct.unpack_from('<f', self.d, o)[0]
    def u64(self, o): return struct.unpack_from('<Q', self.d, o)[0]

    def string(self, ptr):
        if not ptr:
            return None
        n = self.u16(ptr)
        return self.d[ptr + 2:ptr + 2 + n].decode('utf-8', 'replace')

    def sptr(self, o):
        return self.string(self.u64(o))

    def dic(self, ptr):
        if not ptr:
            return []
        assert self.d[ptr:ptr + 4] == b'DIC ', hex(ptr)
        n = self.u32(ptr + 4)
        # entry 0 is the root; real entries are 1..n
        return [self.sptr(ptr + 8 + 0x10 * i + 8) for i in range(1, n + 1)]

    def container(self, ptr):
        if not ptr:
            return None
        t, n = self.u8(ptr), self.u16(ptr + 2)
        if t == 1:  # container: dict of keys + item pointers
            keys = self.dic(self.u64(ptr + 8))
            return {k: self.container(self.u64(ptr + 0x10 + 8 * i)) for i, k in enumerate(keys)}
        v = ptr + 0x10
        if t == 0: return ('arg', self.sptr(v))
        if t == 2: return self.s32(v)
        if t == 3: return bool(self.u32(v))
        if t == 4: return self.f32(v)
        if t == 5: return self.sptr(v)
        if t == 6: return ('wstring', self.u64(v))
        if t == 7: return [self.s32(v + 4 * i) for i in range(n)]
        if t == 8: return [bool(self.u32(v + 4 * i)) for i in range(n)]
        if t == 9: return [self.f32(v + 4 * i) for i in range(n)]
        if t == 10: return [self.sptr(v + 8 * i) for i in range(n)]
        if t == 12: return ('actor', self.sptr(v), self.sptr(v + 8))
        return ('type%d' % t, n)


def read_flowchart(r, fc):
    assert r.d[fc:fc + 4] == b'EVFL', hex(fc)
    n_act, n_ev, n_ep = r.u16(fc + 0x10), r.u16(fc + 0x16), r.u16(fc + 0x18)
    name = r.sptr(fc + 0x20)
    actors_p, events_p, epdict_p, eps_p = r.u64(fc + 0x28), r.u64(fc + 0x30), r.u64(fc + 0x38), r.u64(fc + 0x40)
    actors = []
    for i in range(n_act):
        a = actors_p + 0x38 * i
        na, nq = r.u16(a + 0x30), r.u16(a + 0x32)
        acts_p, qs_p = r.u64(a + 0x18), r.u64(a + 0x20)
        actors.append({
            'name': r.sptr(a), 'sub': r.sptr(a + 8), 'arg': r.sptr(a + 0x10),
            'actions': [r.sptr(acts_p + 8 * k) for k in range(na)],
            'queries': [r.sptr(qs_p + 8 * k) for k in range(nq)],
            'params': r.container(r.u64(a + 0x28)),
        })
    events = []
    for i in range(n_ev):
        e = events_p + 0x28 * i
        t = EV_TYPES.get(r.u8(e + 8), r.u8(e + 8))
        ev = {'idx': i, 'name': r.sptr(e), 'type': t}
        if t == 'action':
            ai, ac = r.u16(e + 0xC), r.u16(e + 0xE)
            ev.update(next=r.u16(e + 0xA), actor=actors[ai]['name'], actor_sub=actors[ai]['sub'],
                      action=actors[ai]['actions'][ac], params=r.container(r.u64(e + 0x10)))
        elif t == 'switch':
            ai, qi, nc = r.u16(e + 0xC), r.u16(e + 0xE), r.u16(e + 0xA)
            cases_p = r.u64(e + 0x18)
            ev.update(actor=actors[ai]['name'], actor_sub=actors[ai]['sub'], query=actors[ai]['queries'][qi],
                      params=r.container(r.u64(e + 0x10)),
                      cases={r.u32(cases_p + 8 * k): r.u16(cases_p + 8 * k + 4) for k in range(nc)})
        elif t == 'fork':
            nf, fp = r.u16(e + 0xA), r.u64(e + 0x10)
            ev.update(join=r.u16(e + 0xC), forks=[r.u16(fp + 2 * k) for k in range(nf)])
        elif t == 'join':
            ev.update(next=r.u16(e + 0xA))
        elif t == 'subflow':
            ev.update(next=r.u16(e + 0xA), params=r.container(r.u64(e + 0x10)),
                      flowchart=r.sptr(e + 0x18), entry=r.sptr(e + 0x20))
        events.append(ev)
    ep_names = r.dic(epdict_p)
    eps = {}
    for i, n in enumerate(ep_names):
        p = eps_p + 0x20 * i
        eps[n] = {'event': r.u16(p + 0x1C)}
    return {'name': name, 'actors': actors, 'events': events, 'entry_points': eps}


def read_bfevfl(data):
    r = R(data)
    assert data[:8] == b'BFEVFL\0\0', data[:8]
    assert data[0x0C:0x0E] == b'\xff\xfe', 'big-endian BFEVFL not supported'
    n_fc = r.u16(0x20)
    fcs = r.u64(0x28)
    return [read_flowchart(r, r.u64(fcs + 8 * i)) for i in range(n_fc)]


NONE_EVENT = 0xFFFF


def walk(fc, start, depth=0, seen=None, out=None, limit=400):
    """Linear-ish printable trace of a flow from an event index."""
    seen = set() if seen is None else seen
    out = [] if out is None else out
    i = start
    while i != NONE_EVENT and i not in seen and len(out) < limit:
        seen.add(i)
        e = fc['events'][i]
        pad = '  ' * depth
        if e['type'] == 'action':
            out.append(f"{pad}[{i}] {e['actor']}{'/' + e['actor_sub'] if e['actor_sub'] else ''}.{e['action']} {e['params'] or ''}")
            i = e['next']
        elif e['type'] == 'switch':
            out.append(f"{pad}[{i}] SWITCH {e['actor']}.{e['query']} {e['params'] or ''}")
            for v, tgt in sorted(e['cases'].items()):
                out.append(f'{pad}  case {v}:')
                walk(fc, tgt, depth + 2, seen, out, limit)
            return out
        elif e['type'] == 'fork':
            out.append(f'{pad}[{i}] FORK')
            for f in e['forks']:
                walk(fc, f, depth + 1, seen, out, limit)
            i = fc['events'][e['join']]['next'] if e['join'] != NONE_EVENT else NONE_EVENT
        elif e['type'] == 'join':
            i = e['next']
        elif e['type'] == 'subflow':
            out.append(f"{pad}[{i}] SUBFLOW {e['flowchart'] or '(self)'}<{e['entry']}> {e['params'] or ''}")
            i = e['next']
    return out
