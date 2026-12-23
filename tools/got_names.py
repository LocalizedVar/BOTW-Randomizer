"""Name the dynamic relocation at each main-module offset, and find the same
symbol's slot in another build.

Usage: python -I got_names.py <ref.nso> <other.nso> <offsets.txt>
offsets.txt: lines of "<label> <hex offset>". Offsets that are not the target
of a named relocation in <ref> are reported as such (they need real matching).
"""
import struct
import sys

sys.path.insert(0, __import__('os').path.dirname(__file__))
from import_check import load_image  # noqa: E402


def relocs(img):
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

    by_off, by_name = {}, {}
    for base_tag, size_tag in ((7, 8), (23, 2)):
        if base_tag not in tags:
            continue
        for r in range(tags[size_tag] // 24):
            off, info, add = struct.unpack_from('<QQq', img, tags[base_tag] + r * 24)
            sym, typ = info >> 32, info & 0xFFFFFFFF
            if sym == 0:
                continue
            n = name(sym)
            by_off[off] = (n, typ, add)
            by_name.setdefault((n, typ, add), []).append(off)
    return by_off, by_name


ref_off, _ = relocs(load_image(sys.argv[1]))
_, oth_name = relocs(load_image(sys.argv[2]))
TYPES = {1025: 'GLOB_DAT', 1026: 'JUMP_SLOT', 257: 'ABS64'}
for line in open(sys.argv[3]):
    parts = line.split()
    if len(parts) != 2:
        continue
    label, off = parts[0], int(parts[1], 16)
    if off < 0x10000:
        print(f"{label:40} {off:#09x}  (struct field offset, not an address)")
        continue
    r = ref_off.get(off)
    if not r:
        print(f"{label:40} {off:#09x}  NOT a named relocation -> needs matching")
        continue
    n, typ, add = r
    tgt = oth_name.get(r, [])
    res = ', '.join(f"{t:#09x}" for t in tgt) if tgt else 'MISSING in other build'
    print(f"{label:40} {off:#09x}  {TYPES.get(typ, typ)} {n}{'+'+hex(add) if add else ''} -> {res}")
