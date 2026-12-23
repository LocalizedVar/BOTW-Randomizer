"""Show the instructions before every call to an imported function.

Usage: python -I callsites.py <nso> <mangled symbol> [context=10]
Finds the symbol's PLT stub, every BL/B to it, and decodes the simple
argument setup (MOVZ/MOVN/ORR-imm/MOV reg) in the preceding instructions.
"""
import struct
import sys

sys.path.insert(0, __import__('os').path.dirname(__file__))
from import_check import load_image  # noqa: E402

img = load_image(sys.argv[1])
target = sys.argv[2]
ctx = int(sys.argv[3]) if len(sys.argv) > 3 else 10

mod0 = struct.unpack_from('<I', img, 4)[0]
dyn = mod0 + struct.unpack_from('<i', img, mod0 + 4)[0]
tags, i = {}, dyn
while True:
    tag, val = struct.unpack_from('<qQ', img, i); i += 16
    if tag == 0:
        break
    tags[tag] = val
strtab, symtab, jmprel, pltrelsz = tags[5], tags[6], tags[23], tags[2]


def name_of(idx):
    o = struct.unpack_from('<I', img, symtab + idx * 24)[0]
    return img[strtab + o:img.index(b'\0', strtab + o)].decode()


got = None
for r in range(pltrelsz // 24):
    off, info, _ = struct.unpack_from('<QQq', img, jmprel + r * 24)
    if name_of(info >> 32) == target:
        got = off
if got is None:
    sys.exit(f"{target} is not a PLT import here")


def sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


text_size = struct.unpack_from('<I', img, 0)[0]  # unused; scan whole image text below
words = struct.unpack_from(f'<{len(img) // 4}I', img)
stub = None
for a in range(0, len(img) - 16, 4):
    w0 = words[a // 4]
    if (w0 & 0x9F00001F) != 0x90000010 or words[a // 4 + 3] != 0xD61F0220:
        continue
    page = (a & ~0xFFF) + (sx((((w0 >> 5) & 0x7FFFF) << 2) | ((w0 >> 29) & 3), 21) << 12)
    if page + ((words[a // 4 + 1] >> 10) & 0xFFF) * 8 == got:
        stub = a
        break
print(f"{target}\n  GOT {got:#x}, PLT stub {stub:#x}")


def decode(w):
    rd = w & 31
    if (w & 0x7F800000) == 0x52800000:      # MOVZ
        sf = 'x' if w >> 31 else 'w'
        return f"mov {sf}{rd}, #{(w >> 5) & 0xFFFF:#x} (lsl {((w >> 21) & 3) * 16})"
    if (w & 0x7F800000) == 0x12800000:      # MOVN
        sf = 'x' if w >> 31 else 'w'
        return f"movn {sf}{rd}, #{(w >> 5) & 0xFFFF:#x}"
    if (w & 0x7FE0FFE0) == 0x2A0003E0:      # MOV (ORR reg, wzr)
        sf = 'x' if w >> 31 else 'w'
        return f"mov {sf}{rd}, {sf}{(w >> 16) & 31}"
    if (w & 0x7F8003E0) == 0x320003E0:      # ORR imm with wzr (bitmask imm)
        return f"orr w{rd}, wzr, <bitmask N={(w >> 22) & 1} immr={(w >> 16) & 63} imms={(w >> 10) & 63}>"
    if (w & 0xFC000000) == 0x94000000:
        return "bl ..."
    return ""


hits = 0
for a in range(0, len(img), 4):
    w = words[a // 4]
    if (w & 0x7C000000) == 0x14000000 and a + sx(w & 0x3FFFFFF, 26) * 4 == stub:
        hits += 1
        kind = 'bl' if w >> 31 else 'b'
        print(f"\n  call site {a:#x} ({kind})")
        for b in range(max(0, a - ctx * 4), a + 4, 4):
            print(f"    {b:#010x}: {words[b // 4]:08x}  {decode(words[b // 4])}")
print(f"\n  {hits} call site(s)")
