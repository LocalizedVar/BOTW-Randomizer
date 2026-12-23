"""Translate struct FIELD offsets between builds, by voting over matched functions.

Usage: python -I fieldmap.py <ref.nso> <other.nso> <nvn_ref> <nvn_other> <match.json> <hex off>...

For every matched function pair whose instruction shapes are similar, the two
sequences are aligned (difflib on mnemonic + operand kinds, immediates
removed). Wherever an aligned load/store/add in the reference build uses the
queried immediate offset, the other build's immediate at that position is a
vote. Output: votes per candidate offset, with example functions.

This is evidence, not proof: different structs share offsets. A strong
majority plus a hand check of one or two example functions settles it.
"""
import difflib
import json
import re
import sys
from collections import Counter, defaultdict

sys.path.insert(0, __import__('os').path.dirname(__file__))
from funcmatch import Build  # noqa: E402
import capstone  # noqa: E402

md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)
MEM = re.compile(r'\[(x\d+|sp), #(0x[0-9a-f]+|\d+)\]')
ADDI = re.compile(r'^(x\d+), (x\d+), #(0x[0-9a-f]+|\d+)$')


def decode(bld, s, limit=4000):
    ins = list(md.disasm(bld.img[s:s + min(bld.size[s], limit)], s))
    shapes, imms = [], []
    for x in ins:
        imm = None
        m = MEM.search(x.op_str)
        if m and m.group(1) != 'sp' and x.mnemonic.startswith(('ldr', 'str', 'ldp', 'stp', 'ldur', 'stur')):
            imm = int(m.group(2), 0)
        elif x.mnemonic == 'add':
            m = ADDI.match(x.op_str)
            if m and m.group(2) != 'sp':
                imm = int(m.group(3), 0)
        shapes.append(x.mnemonic + ' ' + re.sub(r'#-?(0x[0-9a-f]+|\d+)', '#', re.sub(r'\b[wx]\d+\b', 'r', x.op_str)))
        imms.append(imm)
    return shapes, imms


def main():
    ra, rb, na, nb, mj = sys.argv[1:6]
    want = [int(x, 16) for x in sys.argv[6:]]
    A, B = Build(ra, na), Build(rb, nb)
    F = {int(a, 16): int(b, 16) for a, (b, _) in json.load(open(mj))['functions'].items()}
    votes = {w: Counter() for w in want}
    examples = {w: defaultdict(list) for w in want}
    wanted = set(want)
    for a, b in F.items():
        if A.size[a] > 4000 or B.size[b] > 4000:
            continue
        sa, ia = decode(A, a)
        if not (wanted & {i for i in ia if i is not None}):
            continue
        sb, ib = decode(B, b)
        sm = difflib.SequenceMatcher(None, sa, sb, autojunk=False)
        if sm.ratio() < 0.6:
            continue
        for tag, i1, i2, j1, j2 in sm.get_opcodes():
            if tag != 'equal':
                continue
            for k in range(i2 - i1):
                va, vb = ia[i1 + k], ib[j1 + k]
                if va in wanted and vb is not None:
                    votes[va][vb] += 1
                    if len(examples[va][vb]) < 3:
                        examples[va][vb].append(f'{a:#x}->{b:#x}')
    for w in want:
        total = sum(votes[w].values())
        print(f'{w:#x}: {total} aligned uses')
        for vb, n in votes[w].most_common(5):
            print(f'    -> {vb:#x}  {n:5} ({n / total:.0%})  e.g. {", ".join(examples[w][vb])}')


if __name__ == '__main__':
    main()
