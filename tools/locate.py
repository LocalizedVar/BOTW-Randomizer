"""Find the other build's copy of one reference-build function, with evidence.

Usage: python -I locate.py <ref.nso> <other.nso> <nvn_ref> <nvn_other> <match.json> <csv> <hex offset>...

For each offset: the nearest matched neighbours on both sides bound a window in
the other build. Every function in that window is scored by
  shape  : difflib ratio of the normalised instruction sequences (mnemonic plus
           operand kinds, immediates dropped except small struct offsets)
  callers: of the reference function's MATCHED callers, how many call this one
  size   : the two sizes
Printed best first. Nothing is decided here; the output is evidence.
"""
import csv
import difflib
import json
import re
import sys
from collections import defaultdict

sys.path.insert(0, __import__('os').path.dirname(__file__))
from funcmatch import Build  # noqa: E402
import capstone  # noqa: E402

md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)


def shape(bld, s):
    out = []
    for ins in md.disasm(bld.img[s:s + bld.size[s]], s):
        ops = re.sub(r'#0x[0-9a-f]{4,}|#-?\d{4,}', '#I', ins.op_str)       # addresses/large imm
        ops = re.sub(r'\b[wx](\d+)\b', 'r', ops)                            # register allocation
        out.append(f'{ins.mnemonic} {ops}')
    return out


def main():
    ra, rb, na, nb, mj, cv = sys.argv[1:7]
    A, B = Build(ra, na), Build(rb, nb)
    F = {int(a, 16): int(b, 16) for a, (b, _) in json.load(open(mj))['functions'].items()}
    R = {b: a for a, b in F.items()}
    names = {int(r['Address'], 16) - 0x7100000000: r['Name'] for r in csv.DictReader(open(cv))}
    callers_a, callers_b = defaultdict(set), defaultdict(set)
    for s in A.starts:
        for c in A.callees[s]:
            callers_a[c].add(s)
    for s in B.starts:
        for c in B.callees[s]:
            callers_b[c].add(s)
    for arg in sys.argv[7:]:
        t = int(arg, 16)
        i = A.index[t]
        lo = next(A.starts[j] for j in range(i - 1, -1, -1) if A.starts[j] in F)
        hi = next(A.starts[j] for j in range(i + 1, len(A.starts)) if A.starts[j] in F)
        blo, bhi = F[lo], F[hi]
        if bhi < blo:
            blo, bhi = bhi, blo
        cand = [s for s in B.starts if blo < s < bhi] if bhi - blo < 0x40000 else []
        mc = {F[c] for c in callers_a[t] if c in F}
        sa = shape(A, t)
        print(f"\n== {t:#x} {names.get(t, '')}  size {A.size[t]}  "
              f"(window {A.index[t]-A.index[lo]} after matched {lo:#x}->{F[lo]:#x}, "
              f"{A.index[hi]-A.index[t]} before {hi:#x}->{F[hi]:#x}; {len(cand)} candidates; "
              f"{len(callers_a[t])} callers, {len(mc)} matched)")
        rows = []
        for s in cand:
            r = difflib.SequenceMatcher(None, sa, shape(B, s), autojunk=False).ratio()
            hit = len(mc & callers_b[s])
            rows.append((hit, r, s))
        if not cand:
            # caller evidence alone, anywhere
            pool = defaultdict(int)
            for c in mc:
                for x in B.callees[c]:
                    pool[x] += 1
            rows = [(n, difflib.SequenceMatcher(None, sa, shape(B, s), autojunk=False).ratio(), s)
                    for s, n in pool.items()]
        for hit, r, s in sorted(rows, reverse=True)[:5]:
            print(f"   {s:#09x} size {B.size[s]:5}  shape {r:.3f}  called by {hit}/{len(mc)} matched callers"
                  f"{'  (already matched to ' + hex(R[s]) + ')' if s in R else ''}")


if __name__ == '__main__':
    main()
