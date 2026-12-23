"""Match functions (and the data they point at) between two builds of the same
game's main NSO, with no symbols on either side.

Usage:
  python -I funcmatch.py <ref.nso> <other.nso> <nvn_ref.txt> <nvn_other.txt> <out.json>

nvn_*.txt: output of nvn_procs_dataflow.py for each build (name -> GOT slot).

Evidence, strongest first. Every pair records which kind produced it.
  anchor  : the function references the same set of NAMED things - imported
            symbols, NVN procs, C strings, float/double literals - and that set
            is unique to it in both builds.
  vtable  : the same slot of a matched vtable (vtables are matched when they
            share >= 2 already-matched entries at the same index, unanimously).
  callee  : two matched functions call the same number of internal functions;
            the i-th callee on one side pairs with the i-th on the other. A pair
            must be voted for by >= 2 caller pairs or by 1 with no conflicts,
            and never contradicted.
  gap     : functions between two matched neighbours, when both gaps hold the
            same count (functions of one translation unit stay in order).
Every candidate is size-checked; any pair that would map two functions to one
is dropped, on both sides.

Function bounds come from the MOD0 eh_frame_hdr table (checked against the
zeldaret/botw csv: 113490/113491 starts identical on 1.5.0).
"""
import json
import struct
import sys
from collections import defaultdict

sys.path.insert(0, __import__('os').path.dirname(__file__))
from import_check import load_image  # noqa: E402
from ehframe import function_starts  # noqa: E402

R_GLOB_DAT, R_JUMP_SLOT, R_RELATIVE, R_ABS64 = 1025, 1026, 1027, 257


def sx(v, b):
    return v - (1 << b) if v & (1 << (b - 1)) else v


class Build:
    def __init__(self, path, nvn_path):
        raw = open(path, 'rb').read()
        self.img = img = load_image(path)
        self.text_size = struct.unpack_from('<I', raw, 0x18)[0]
        self.ro_off, self.ro_size = struct.unpack_from('<II', raw, 0x24)
        self.data_off, self.data_size = struct.unpack_from('<II', raw, 0x34)
        self.bss_size = struct.unpack_from('<I', raw, 0x3C)[0]
        self.end = self.data_off + self.data_size + self.bss_size
        self._relocs()
        self.nvn = {}
        for line in open(nvn_path):
            p = line.split()
            if len(p) == 2:
                self.nvn[int(p[1], 16)] = p[0]
        starts = sorted(s for s in function_starts(img) if s < self.text_size)
        self.starts = starts
        self.index = {s: i for i, s in enumerate(starts)}
        self.size = {s: (starts[i + 1] if i + 1 < len(starts) else self.text_size) - s
                     for i, s in enumerate(starts)}
        self._plt()
        self._scan()

    def _relocs(self):
        img = self.img
        mod0 = struct.unpack_from('<I', img, 4)[0]
        dyn = mod0 + struct.unpack_from('<i', img, mod0 + 4)[0]
        tags, i = {}, dyn
        while True:
            t, v = struct.unpack_from('<qQ', img, i); i += 16
            if t == 0:
                break
            tags.setdefault(t, v)
        strtab, symtab = tags[5], tags[6]

        def name(idx):
            o = struct.unpack_from('<I', img, symtab + idx * 24)[0]
            return img[strtab + o:img.index(b'\0', strtab + o)].decode()
        self.sym_at = {}      # slot -> imported symbol name
        self.ptr_at = {}      # slot -> module-internal pointer target
        for base_tag, size_tag in ((7, 8), (23, 2)):
            if base_tag not in tags:
                continue
            for r in range(tags[size_tag] // 24):
                off, info, add = struct.unpack_from('<QQq', img, tags[base_tag] + r * 24)
                sym, typ = info >> 32, info & 0xFFFFFFFF
                if typ == R_RELATIVE:
                    self.ptr_at[off] = add
                elif sym and typ in (R_GLOB_DAT, R_JUMP_SLOT, R_ABS64):
                    self.sym_at[off] = name(sym)
        # DT_RELR (36/35): packed relative relocations, used by newer toolchains
        # (1.9.0 keeps only ~1.2k RELA entries and packs the rest here). The
        # addend is implicit: the 8 bytes already at the location.
        if 36 in tags:
            base = 0
            for k in range(tags[35] // 8):
                e = struct.unpack_from('<Q', img, tags[36] + k * 8)[0]
                if e & 1 == 0:
                    self.ptr_at[e] = struct.unpack_from('<Q', img, e)[0]
                    base = e + 8
                else:
                    for bit in range(1, 64):
                        if e >> bit & 1:
                            a = base + (bit - 1) * 8
                            self.ptr_at[a] = struct.unpack_from('<Q', img, a)[0]
                    base += 63 * 8

    def _plt(self):
        # adrp x16 / ldr x17,[x16,#o] / add x16,x16,#o / br x17
        W = struct.unpack_from(f'<{self.text_size // 4}I', self.img, 0)
        self.W = W
        self.plt = {}
        for i in range(len(W) - 3):
            a, l, ad, br = W[i:i + 4]
            if (a & 0x9F00001F) == 0x90000010 and (l & 0xFFC003FF) == 0xF9400211 \
                    and br == 0xD61F0220:
                page = ((i * 4) & ~0xFFF) + (sx((((a >> 5) & 0x7FFFF) << 2) | ((a >> 29) & 3), 21) << 12)
                slot = page + ((l >> 10) & 0xFFF) * 8
                if slot in self.sym_at:
                    self.plt[i * 4] = self.sym_at[slot]

    def cstr(self, addr):
        if not (self.ro_off <= addr < self.ro_off + self.ro_size):
            return None
        e = self.img.find(b'\0', addr, addr + 256)
        if e - addr < 3:
            return None
        s = self.img[addr:e]
        if all(32 <= c < 127 for c in s):
            return s.decode()
        return None

    def _scan(self):
        """Per function: ordered tokens, internal callees, internal pointers."""
        W, img = self.W, self.img
        self.tokens, self.callees, self.ptrs = {}, {}, {}
        for fi, s in enumerate(self.starts):
            e = s + self.size[s]
            reg = {}
            toks, cal, ptr = [], [], []
            for at in range(s, e, 4):
                w = W[at // 4]
                op = w & 0xFC000000
                if op == 0x94000000 or op == 0x14000000:          # bl / b
                    t = at + sx(w & 0x3FFFFFF, 26) * 4
                    if op == 0x14000000 and s <= t < e:
                        continue                                   # local branch
                    if t in self.plt:
                        toks.append('imp:' + self.plt[t])
                    elif t in self.index:
                        cal.append(t)
                    if op == 0x94000000:
                        for r in range(19):
                            reg.pop(r, None)
                    continue
                rd, rn = w & 31, (w >> 5) & 31
                if (w & 0x9F000000) == 0x90000000:                # adrp
                    reg[rd] = (at & ~0xFFF) + (sx((((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3), 21) << 12)
                    continue
                if (w & 0xFFC00000) == 0x91000000 and rn in reg:  # add x, #imm
                    a = reg.pop(rn) + ((w >> 10) & 0xFFF)
                    if rd != rn:
                        reg[rn] = a - ((w >> 10) & 0xFFF)
                    st = self.cstr(a)
                    if st is not None:
                        toks.append('str:' + st)
                    elif a < self.text_size and a in self.index:
                        cal.append(a)                              # function address taken
                    elif a >= self.data_off:
                        ptr.append(('d', a))
                    continue
                scale = None
                if (w & 0xFFC00000) == 0xF9400000: scale = 8       # ldr x
                elif (w & 0xFFC00000) == 0xBD400000: scale = 4     # ldr s
                elif (w & 0xFFC00000) == 0xFD400000: scale = 8     # ldr d
                elif (w & 0xFFC00000) == 0xB9400000: scale = 4     # ldr w
                if scale and rn in reg:
                    a = reg[rn] + ((w >> 10) & 0xFFF) * scale
                    if (w & 0xFFC00000) == 0xF9400000:
                        if a in self.sym_at:
                            toks.append('imp:' + self.sym_at[a])
                        elif a in self.nvn:
                            toks.append('nvn:' + self.nvn[a])
                        elif a in self.ptr_at:
                            tgt = self.ptr_at[a]
                            if tgt in self.index:
                                cal.append(tgt)
                            else:
                                ptr.append(('g', a))               # GOT slot of internal data
                        elif self.ro_off <= a < self.ro_off + self.ro_size:
                            toks.append('q:%x' % struct.unpack_from('<Q', img, a)[0])
                    elif (w & 0xFFC00000) in (0xBD400000, 0xFD400000):
                        if self.ro_off <= a < self.ro_off + self.ro_size:
                            v = struct.unpack_from('<I' if scale == 4 else '<Q', img, a)[0]
                            toks.append(('f:%x' if scale == 4 else 'd:%x') % v)
                    if rd == rn:
                        reg.pop(rn, None)
                    continue
                # anything else: forget rd (approximate, conservative)
                if rd in reg and (w & 0x1F000000) != 0x14000000:
                    reg.pop(rd, None)
            self.tokens[s] = toks
            self.callees[s] = cal
            self.ptrs[s] = ptr

    def vtables(self):
        """Runs of >= 3 consecutive RELATIVE pointers into function starts."""
        slots = sorted(a for a, t in self.ptr_at.items() if t in self.index)
        runs, cur = [], []
        for a in slots:
            if cur and a == cur[-1] + 8:
                cur.append(a)
            else:
                if len(cur) >= 3:
                    runs.append(cur)
                cur = [a]
        if len(cur) >= 3:
            runs.append(cur)
        return [[self.ptr_at[a] for a in r] for r in runs], [r[0] for r in runs]


def size_ok(a, b):
    lo, hi = sorted((a, b))
    return hi <= max(lo * 2.0, lo + 64)


class Matcher:
    def __init__(self, A, B):
        self.A, self.B = A, B
        self.f = {}      # A start -> B start
        self.r = {}      # B start -> A start
        self.why = {}
        self.bad_a, self.bad_b = set(), set()

    def add(self, a, b, why):
        if a in self.bad_a or b in self.bad_b:
            return False
        if self.f.get(a) == b:
            return False
        if a in self.f or b in self.r:
            # conflict: distrust both sides entirely
            for x in (a, self.r.get(b)):
                if x is not None and x in self.f:
                    del self.r[self.f.pop(x)]
                    self.why.pop(x, None)
            self.bad_a.add(a); self.bad_b.add(b)
            return False
        if not size_ok(self.A.size[a], self.B.size[b]):
            return False
        self.f[a], self.r[b], self.why[a] = b, a, why
        return True

    def anchors(self):
        def sig(bld):
            buckets = defaultdict(list)
            for s, t in bld.tokens.items():
                named = [x for x in t if not x.startswith('q:')]
                if not named:
                    continue
                key = tuple(sorted(set(t)))
                if len(key) >= 2 or (key and key[0].startswith('str:')):
                    buckets[key].append(s)
            return buckets
        ba, bb = sig(self.A), sig(self.B)
        n = 0
        for k, la in ba.items():
            lb = bb.get(k)
            if lb and len(la) == 1 and len(lb) == 1:
                n += self.add(la[0], lb[0], 'anchor')
        return n

    def callees(self):
        votes = defaultdict(lambda: defaultdict(int))
        for a, b in list(self.f.items()):
            ca, cb = self.A.callees[a], self.B.callees[b]
            if len(ca) == len(cb) and ca:
                for x, y in zip(ca, cb):
                    votes[x][y] += 1
        n = 0
        for x, ys in votes.items():
            if len(ys) != 1:
                continue
            (y, c), = ys.items()
            if x in self.f:
                continue
            n += self.add(x, y, 'callee')
        return n

    def vtables(self):
        va, sa = self.A.vtables()
        vb, sb = self.B.vtables()
        # index B vtables by entry
        where = defaultdict(list)
        for j, t in enumerate(vb):
            for k, fn in enumerate(t):
                where[fn].append((j, k))
        n = 0
        self.vt = {}
        for i, t in enumerate(va):
            cand = defaultdict(int)
            for k, fn in enumerate(t):
                if fn in self.f:
                    for j, kb in where.get(self.f[fn], ()):
                        if kb == k:
                            cand[j] += 1
            good = [j for j, c in cand.items() if c >= 2 and len(vb[j]) == len(t)]
            if len(good) != 1:
                continue
            j = good[0]
            # unanimous: no matched entry disagrees
            if any(fn in self.f and self.f[fn] != vb[j][k] for k, fn in enumerate(t)):
                continue
            self.vt[sa[i]] = sb[j]
            for k, fn in enumerate(t):
                if fn not in self.f:
                    n += self.add(fn, vb[j][k], 'vtable')
        return n

    def gaps(self):
        n = 0
        pairs = sorted(self.f.items())
        for (a0, b0), (a1, b1) in zip(pairs, pairs[1:]):
            ia0, ia1 = self.A.index[a0], self.A.index[a1]
            ib0, ib1 = self.B.index[b0], self.B.index[b1]
            if ia1 - ia0 == ib1 - ib0 and 1 < ia1 - ia0 <= 64 and ib1 > ib0:
                for d in range(1, ia1 - ia0):
                    x, y = self.A.starts[ia0 + d], self.B.starts[ib0 + d]
                    if x not in self.f and y not in self.r:
                        n += self.add(x, y, 'gap')
        return n

    def data(self):
        """Pair internal pointers/GOT slots used at the same position by matched functions."""
        votes = defaultdict(lambda: defaultdict(int))
        for a, b in self.f.items():
            pa, pb = self.A.ptrs[a], self.B.ptrs[b]
            if len(pa) == len(pb):
                for x, y in zip(pa, pb):
                    if x[0] == y[0]:
                        votes[x][y] += 1
        out = {}
        for x, ys in votes.items():
            best = max(ys.values())
            total = sum(ys.values())
            y = max(ys, key=ys.get)
            out[x] = (y, best, total)
        return out


def main():
    ref, oth, nvn_a, nvn_b, out = sys.argv[1:6]
    A, B = Build(ref, nvn_a), Build(oth, nvn_b)
    print(f"functions: ref {len(A.starts)}, other {len(B.starts)}")
    M = Matcher(A, B)
    print('anchor', M.anchors(), 'total', len(M.f))
    for it in range(12):
        n = M.vtables() + M.callees() + M.gaps()
        print(f'round {it}: +{n}, total {len(M.f)}')
        if n == 0:
            break
    d = M.data()
    json.dump({
        'functions': {f'{a:#x}': [f'{b:#x}', M.why[a]] for a, b in sorted(M.f.items())},
        'vtables': {f'{a:#x}': f'{b:#x}' for a, b in sorted(M.vt.items())},
        'data': {f'{k[0]}:{k[1]:#x}': [f'{v[0][1]:#x}', v[1], v[2]] for k, v in sorted(d.items())},
    }, open(out, 'w'), indent=0)
    print('written', out)


if __name__ == '__main__':
    main()
