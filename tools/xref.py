"""Interactive-style lookups over the 1.5.0 / 1.9.0 mains, with names.

Usage: python -I xref.py <1.5.0.nso> <1.9.0.nso> <match.json> <functions.csv> <cache dir> <cmd>...
Commands (b = 5 or 9, the build):
  str:b:REGEX        strings matching REGEX, and the functions referencing them
  name:REGEX         decomp names (1.5.0) with their 1.9.0 match
  callers:b:ADDR     functions that call / point at ADDR
  dis:b:ADDR[:N]     annotated disassembly of the function containing ADDR
  data:b:ADDR:N      N qwords at ADDR, relocations resolved and named
  imp:b:REGEX        imports matching REGEX and the functions using them
"""
import csv, json, os, pickle, re, struct, sys
from collections import defaultdict
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from funcmatch import Build, sx  # noqa: E402
import capstone  # noqa: E402


class B:
    pass


def load(path, cache, tag):
    p = os.path.join(cache, tag + '.pkl')
    if os.path.exists(p):
        return pickle.load(open(p, 'rb'))
    nv = os.path.join(cache, 'empty.txt'); open(nv, 'w').close()
    f = Build(path, nv)
    b = B()
    for k in ('img', 'text_size', 'ro_off', 'ro_size', 'data_off', 'data_size', 'end',
              'sym_at', 'ptr_at', 'starts', 'size', 'plt'):
        setattr(b, k, getattr(f, k))
    # xrefs: address -> [function start]; adrp + add/ldr/str pairs, bl/b.
    b.calls, b.refs = defaultdict(list), defaultdict(list)
    W = f.W
    si = 0; cur = 0; page = {}
    for i, w in enumerate(W):
        a = i * 4
        while si < len(b.starts) and b.starts[si] <= a:
            cur = b.starts[si]; si += 1; page = {}
        op = w >> 26
        if op in (0x25, 0x05):
            t = a + (sx(w & 0x3FFFFFF, 26) << 2)
            if op == 0x25 or t in b.size:
                b.calls[t].append(cur)
        elif (w & 0x9F000000) == 0x90000000:
            page[w & 31] = (a & ~0xFFF) + (sx((((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3), 21) << 12)
        elif (w & 0x9F000000) == 0x10000000:
            b.refs[a + sx((((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3), 21)].append(cur)
        else:
            rn = (w >> 5) & 31
            if rn in page:
                if (w & 0x7FC00000) == 0x11000000:
                    b.refs[page[rn] + ((w >> 10) & 0xFFF)].append(cur)
                elif (w & 0x3B000000) == 0x39000000:
                    sc = w >> 30
                    if (w >> 26) & 1 and (w >> 23) & 1:
                        sc = 4
                    b.refs[page[rn] + (((w >> 10) & 0xFFF) << sc)].append(cur)
    b.ptrs = defaultdict(list)
    for s, t in b.ptr_at.items():
        b.ptrs[t].append(s)
    pickle.dump(b, open(p, 'wb'))
    return b


def cstr(b, a, n=80):
    if not (b.ro_off <= a < b.end) or a >= len(b.img):
        return None
    e = b.img.find(b'\0', a, a + 300)
    if e <= a:
        return None
    s = b.img[a:e]
    return s.decode()[:n] if all(32 <= c < 127 or c in (10, 9) for c in s) else None


def main():
    ra, rb, mj, cv, cache = sys.argv[1:6]
    os.makedirs(cache, exist_ok=True)
    bs = {'5': load(ra, cache, 'v150'), '9': load(rb, cache, 'v190')}
    m = {int(k, 16): int(v[0], 16) for k, v in json.load(open(mj))['functions'].items()}
    names5 = {int(r['Address'], 16) - 0x7100000000: r['Name'] for r in csv.DictReader(open(cv)) if r['Name']}
    names = {'5': names5, '9': {v: names5[k] for k, v in m.items() if k in names5}}

    def dem(n):
        q = re.match(r'_ZN?K?', n)
        if not q:
            return n
        out, i = [], q.end()
        while i < len(n) and n[i].isdigit():
            k = re.match(r'\d+', n[i:]).group(0); i += len(k)
            out.append(n[i:i + int(k)]); i += int(k)
        return '::'.join(out) or n

    def fn(k, a):
        b = bs[k]
        nm = names[k].get(a)
        s = f'{a:#x}'
        if a in b.plt:
            p = b.plt[a]
            return s + '<plt ' + str(b.sym_at.get(p, p) if isinstance(p, int) else p) + '>'
        return s + (f'<{dem(nm)}>' if nm else '')

    import bisect
    md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)

    def owner(b, a):
        return b.starts[bisect.bisect_right(b.starts, a) - 1]

    def addr(k, a):
        b = bs[k]
        s = cstr(b, a)
        if s is not None and a < b.data_off:
            return f'"{s}"'
        if a in b.sym_at:
            return f'{a:#x} [import {b.sym_at[a]}]'
        if a in b.ptr_at:
            t = b.ptr_at[a]
            c = cstr(b, t) if t >= b.ro_off and t < b.data_off else None
            return f'{a:#x} -> ' + (f'"{c}"' if c else fn(k, t))
        return fn(k, a)

    def dis(k, a, lim):
        b = bs[k]; s = owner(b, a); size = b.size[s]
        print(f'== build {k} {fn(k, s)} size {size}')
        page = {}
        for n, i in enumerate(md.disasm(b.img[s:s + size], s)):
            if n >= lim:
                print('   ...'); break
            note = ''
            w = struct.unpack('<I', i.bytes)[0]
            if i.mnemonic in ('bl', 'b') and i.op_str.startswith('#'):
                t = int(i.op_str[1:], 16)
                if not (s <= t < s + size):
                    note = fn(k, t)
            elif i.mnemonic == 'adrp':
                page[w & 31] = int(i.op_str.split('#')[1], 16)
            elif i.mnemonic == 'adr':
                note = addr(k, int(i.op_str.split('#')[1], 16))
            else:
                rn = (w >> 5) & 31
                if rn in page and (w & 0x7FC00000) == 0x11000000:
                    note = addr(k, page[rn] + ((w >> 10) & 0xFFF))
                elif rn in page and (w & 0x3B000000) == 0x39000000:
                    sc = 4 if (w >> 26) & 1 and (w >> 23) & 1 else w >> 30
                    note = addr(k, page[rn] + (((w >> 10) & 0xFFF) << sc))
            print(f'{i.address:8x}  {i.mnemonic:7} {i.op_str:38} {"; " + note if note else ""}'.rstrip())

    for c in sys.argv[6:]:
        p = c.split(':', 2)
        print('#', c)
        if p[0] == 'str':
            b = bs[p[1]]; rx = re.compile(p[2].encode())
            ro = b.img[b.ro_off:b.ro_off + b.ro_size]
            for q in re.finditer(rb'[\x20-\x7e]{3,}(?=\0)', ro):
                if rx.search(q.group(0)):
                    a = b.ro_off + q.start()
                    # references may point into the run when a non-NUL byte precedes it
                    r = set(b.refs.get(a, []))
                    ds = [s for s in b.ptrs.get(a, [])]
                    for s in ds:
                        r |= set(b.refs.get(s, []))
                    print(f'  {a:#x} "{q.group(0).decode()[:90]}" <- ' + ', '.join(fn(p[1], x) for x in sorted(r))
                          + (f'  ptr@{[hex(x) for x in ds[:4]]}' if ds else ''))
        elif p[0] == 'name':
            rx = re.compile(c.split(':', 1)[1])
            for a, n in sorted(names5.items()):
                if rx.search(n) or rx.search(dem(n)):
                    print(f'  {a:#x} -> {hex(m[a]) if a in m else "-":10} {n[:130]} ({bs["5"].size.get(a)})')
        elif p[0] == 'callers':
            b = bs[p[1]]; a = int(p[2], 16)
            for x in sorted(set(b.calls.get(a, []))):
                print('  call', fn(p[1], x))
            for x in sorted(set(b.refs.get(a, []))):
                print('  ref ', fn(p[1], x))
            for s in b.ptrs.get(a, []):
                print(f'  ptr @ {s:#x}', [fn(p[1], x) for x in sorted(set(b.refs.get(s, [])))][:8])
        elif p[0] == 'dis':
            q = p[2].split(':')
            dis(p[1], int(q[0], 16), int(q[1]) if len(q) > 1 else 400)
        elif p[0] == 'data':
            b = bs[p[1]]; a, n = p[2].split(':'); a = int(a, 16)
            for j in range(int(n)):
                o = a + 8 * j
                v = struct.unpack_from('<Q', b.img, o)[0] if o + 8 <= len(b.img) else 0
                print(f'  {o:#x} +{8*j:#x}: {v:#x}  {addr(p[1], o) if (o in b.ptr_at or o in b.sym_at) else ""}')
        elif p[0] == 'imp':
            b = bs[p[1]]; rx = re.compile(p[2])
            for s, n in sorted(b.sym_at.items(), key=lambda x: x[1]):
                if rx.search(n):
                    st = [a for a, sl in b.plt.items() if sl == s or sl == n]
                    r = set()
                    for t in st:
                        r |= set(b.calls.get(t, []))
                    print(f'  slot {s:#x} plt {[hex(x) for x in st]} {n} <- ' + ', '.join(fn(p[1], x) for x in sorted(r)[:12]))


main()
