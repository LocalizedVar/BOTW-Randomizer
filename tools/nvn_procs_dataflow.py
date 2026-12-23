"""Second, independent derivation of nvnXxx -> GOT slot (checks nvn_procs.py).

Linear walk of .text tracking constant registers (adrp / add / ldr from a
constant address). At each `blr`, the name is whatever x1 holds then; the slot
is the address held by the base register of the first `str x0, [xN]` before
x0 is overwritten. Positional pairing is not used.

Usage: python -I nvn_procs_dataflow.py <nso>   -> prints "name slot" lines
"""
import re, struct, sys
sys.path.insert(0, __import__('os').path.dirname(__file__))
from import_check import load_image

path = sys.argv[1]
raw = open(path, 'rb').read(); img = load_image(path)
text_size = struct.unpack_from('<I', raw, 0x18)[0]
ro_off, ro_size = struct.unpack_from('<II', raw, 0x24)
names = {ro_off + m.start(1): m.group(1).decode()
         for m in re.finditer(rb'(?<=\0)(nvn[A-Z][A-Za-z0-9_]+)\0', img[ro_off:ro_off + ro_size])}
W = struct.unpack_from(f'<{text_size // 4}I', img, 0)
def sx(v, b): return v - (1 << b) if v & (1 << (b - 1)) else v
reg = {}            # register -> ('addr', value) or ('slotptr', got_addr)
pending = None      # name whose result is in x0
out = {}
for i, w in enumerate(W):
    at = i * 4
    rd, rn = w & 31, (w >> 5) & 31
    if (w & 0x9F000000) == 0x90000000:                      # adrp
        reg[rd] = ('addr', (at & ~0xFFF) + (sx((((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3), 21) << 12))
        if rd == 0: pending = None
    elif (w & 0xFFC00000) == 0x91000000:                    # add imm (64-bit, no shift)
        v = reg.get(rn)
        reg[rd] = ('addr', v[1] + ((w >> 10) & 0xFFF)) if v and v[0] == 'addr' else None
        if rd == 0: pending = None
    elif (w & 0xFFC00000) == 0xF9400000:                    # ldr x, [xn, #imm]
        v = reg.get(rn)
        reg[rd] = ('slotptr', v[1] + ((w >> 10) & 0xFFF) * 8) if v and v[0] == 'addr' else None
        if rd == 0: pending = None
    elif (w & 0xFFC00000) == 0xF9000000 and rd == 0:        # str x0, [xn, #0]
        v = reg.get(rn)
        if pending and v and v[0] == 'slotptr' and ((w >> 10) & 0xFFF) == 0:
            out.setdefault(pending, set()).add(v[1])
        # a store does not clobber x0
    elif (w & 0xFFFFFC1F) == 0xD63F0000:                    # blr xn
        v = reg.get(1)
        pending = names.get(v[1]) if v and v[0] == 'addr' else None
        for r in range(0, 19): reg.pop(r, None)             # caller-saved clobbered
    elif (w & 0xFC000000) in (0x94000000, 0x14000000) or (w & 0xFFFFFC1F) in (0xD61F0000, 0xD65F0000):
        reg.clear(); pending = None                         # bl / b / br / ret
    else:
        # anything else writing rd (most data-processing ops encode rd in bits 0-4)
        if rd == 0 and (w & 0x1F000000) != 0x14000000 and not (w & 0x3B000000) == 0x39000000:
            pending = None
        reg.pop(rd, None)
for n in sorted(out):
    print(n, ' '.join(f"{s:#x}" for s in sorted(out[n])))
