"""Find identity-slice offsets (into .rodata) usable on every given build.

Usage: python -I pick_identity.py <nso>...
A usable 4 KiB window: inside every build's read-only segment, touched by no
dynamic relocation (so runtime bytes == file bytes), mostly printable text
(stable, no code-derived pointers), and different across builds.
"""
import struct
import sys
import zlib

sys.path.insert(0, __import__('os').path.dirname(__file__))
from import_check import load_image  # noqa: E402

LEN = 0x1000


def info(path):
    raw = open(path, 'rb').read()
    img = load_image(path)
    ro_off = struct.unpack_from('<I', raw, 0x24)[0]
    ro_size = struct.unpack_from('<I', raw, 0x28)[0]
    mod0 = struct.unpack_from('<I', img, 4)[0]
    dyn = mod0 + struct.unpack_from('<i', img, mod0 + 4)[0]
    tags, i = {}, dyn
    while True:
        t, v = struct.unpack_from('<qQ', img, i); i += 16
        if t == 0:
            break
        tags.setdefault(t, v)
    targets = set()
    for base_tag, size_tag in ((7, 8), (23, 2)):        # DT_RELA/RELASZ, JMPREL/PLTRELSZ
        if base_tag in tags:
            for r in range(tags[size_tag] // 24):
                off = struct.unpack_from('<Q', img, tags[base_tag] + r * 24)[0]
                if ro_off <= off < ro_off + ro_size:
                    targets.add((off - ro_off) // LEN)
    return img, ro_off, ro_size, targets


builds = [(p, *info(p)) for p in sys.argv[1:]]
limit = min(b[3] for b in builds) - LEN
for p, img, ro, size, tg in builds:
    print(f"{p.split('/')[-2] if '/' in p else p}: ro {ro:#x} size {size:#x}, "
          f"{len(tg)} relocated 4K windows")

good = []
for off in range(0x10000, limit, LEN):
    w = off // LEN
    if any(w in b[4] for b in builds):
        continue
    blobs = [b[1][b[2] + off: b[2] + off + LEN] for b in builds]
    printable = min(sum(32 <= c < 127 or c in (0, 9, 10) for c in bl) / LEN for bl in blobs)
    crcs = [zlib.crc32(bl) & 0xFFFFFFFF for bl in blobs]
    if printable > 0.80 and len(set(crcs)) == len(crcs):
        good.append((off, printable, crcs, [bl.replace(b'\0', b' ')[:48] for bl in blobs]))
print(f"\n{len(good)} usable windows below {limit:#x}; a few spread across the range:")
for g in good[::max(1, len(good) // 8)][:10]:
    off, pr, crcs, prev = g
    print(f"  {off:#08x} printable {pr:.3f} crcs {[hex(c) for c in crcs]}")
    for pv in prev:
        print("       ", pv)
