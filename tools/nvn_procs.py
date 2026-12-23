"""Map each "nvnXxx" proc name to the GOT slot of the global the game stores
its function pointer in, by following the game's own loader code:

    adrp/add  x1, "nvnXxx"            ; name string in .rodata
    ...       blr getProcAddress
    adrp/ldr  xN, [GOT slot]          ; &pfnc_nvnXxx, via the GOT
    str       x0, [xN]

Usage: python -I nvn_procs.py <nso> [names...]
Prints name -> slot for every string referenced this way (or only the names
given). "direct" means the global is addressed without a GOT (adrp/str).
"""
import struct
import sys
import re

sys.path.insert(0, __import__('os').path.dirname(__file__))
from import_check import load_image  # noqa: E402

path = sys.argv[1]
want = set(sys.argv[2:])
raw = open(path, 'rb').read()
img = load_image(path)
text_size = struct.unpack_from('<I', raw, 0x18)[0]
ro_off, ro_size = struct.unpack_from('<I', raw, 0x24)[0], struct.unpack_from('<I', raw, 0x28)[0]

strings = {}
for m in re.finditer(rb'(?<=\0)(nvn[A-Z][A-Za-z0-9_]+)\0', img[ro_off:ro_off + ro_size]):
    strings[ro_off + m.start(1)] = m.group(1).decode()

W = struct.unpack_from(f'<{text_size // 4}I', img, 0)


def sx(v, b):
    return v - (1 << b) if v & (1 << (b - 1)) else v


def adrp(w, at):
    if (w & 0x9F000000) != 0x90000000:
        return None
    imm = sx((((w >> 5) & 0x7FFFF) << 2) | ((w >> 29) & 3), 21)
    return w & 31, (at & ~0xFFF) + (imm << 12)


result = {}
n = len(W)
for i in range(n):
    a = adrp(W[i], i * 4)
    if not a:
        continue
    reg, page = a
    if page < ro_off or page >= ro_off + ro_size:
        continue
    # add xd, xreg, #lo12 within the next few instructions
    for j in range(i + 1, min(i + 6, n)):
        w = W[j]
        if (w & 0xFFC00000) == 0x91000000 and ((w >> 5) & 31) == reg:
            addr = page + ((w >> 10) & 0xFFF)
            name = strings.get(addr)
            if name and name not in result and (not want or name in want):
                # the store of the returned pointer: first GOT load + str x0
                slot = None
                for k in range(j + 1, min(j + 24, n)):
                    b = adrp(W[k], k * 4)
                    if not b:
                        continue
                    r2, p2 = b
                    for m2 in range(k + 1, min(k + 4, n)):
                        w2 = W[m2]
                        if (w2 & 0xFFC00000) == 0xF9400000 and ((w2 >> 5) & 31) == r2:
                            slot = ('got', p2 + ((w2 >> 10) & 0xFFF) * 8)
                            break
                        if (w2 & 0xFFC00000) == 0xF9000000 and ((w2 >> 5) & 31) == r2 and (w2 & 31) == 0:
                            slot = ('direct', p2 + ((w2 >> 10) & 0xFFF) * 8)
                            break
                    if slot:
                        break
                result[name] = (i * 4, slot)
            break

print(f"{len(strings)} nvn* name strings, {len(result)} referenced from code")
for name in sorted(result, key=lambda k: (result[k][1] or ('', 0))[1]):
    at, slot = result[name]
    s = f"{slot[0]} {slot[1]:#09x}" if slot else "no store found"
    print(f"  {name:44} ref@{at:#09x}  {s}")
