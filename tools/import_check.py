"""Do the providers' exports cover every symbol `main` imports?

Usage: python -I import_check.py <main_uncompressed.nso> <provider.nso>...
Providers may be compressed (LZ4) NSOs. Prints imports nobody exports.
"""
import struct
import sys

sys.path.insert(0, __import__('os').path.dirname(__file__))
from nso_decompress import lz4_block_decompress  # noqa: E402


def load_image(path):
    raw = open(path, 'rb').read()
    flags = struct.unpack_from('<I', raw, 0xC)[0]
    segs = [struct.unpack_from('<III', raw, 0x10 + i * 0x10) for i in range(3)]
    end = segs[2][1] + segs[2][2]
    img = bytearray(end)
    for i, (fo, mo, sz) in enumerate(segs):
        csz = struct.unpack_from('<I', raw, 0x60 + i * 4)[0]
        blob = raw[fo:fo + csz]
        if flags & (1 << i):
            blob = lz4_block_decompress(blob, sz)
        img[mo:mo + sz] = blob[:sz]
    return bytes(img)


def dynsyms(img):
    mod0 = struct.unpack_from('<I', img, 4)[0]
    dyn = mod0 + struct.unpack_from('<i', img, mod0 + 4)[0]
    tags = {}
    i = dyn
    while True:
        tag, val = struct.unpack_from('<qQ', img, i)
        i += 16
        if tag == 0:
            break
        tags[tag] = val
    strtab, symtab = tags[5], tags[6]
    # DT_HASH (4) gives nchain = symbol count; fall back to strtab bound.
    if 4 in tags:
        count = struct.unpack_from('<I', img, tags[4] + 4)[0]
    else:
        count = (strtab - symtab) // 24
    out = []
    for n in range(count):
        st_name, st_info, _, st_shndx, st_value, _ = struct.unpack_from('<IBBHQQ', img, symtab + n * 24)
        if st_name == 0:
            continue
        end = img.index(b'\0', strtab + st_name)
        name = img[strtab + st_name:end].decode(errors='replace')
        bind = st_info >> 4
        out.append((name, st_shndx, bind))
    return out


if __name__ == '__main__':
    main_img = load_image(sys.argv[1])
    imports = {(n, b) for n, shndx, b in dynsyms(main_img) if shndx == 0}
    exports = set()
    for p in sys.argv[2:]:
        syms = dynsyms(load_image(p))
        e = {n for n, shndx, _ in syms if shndx != 0}
        print(f"{p.split('/')[-1]}: {len(e)} exported symbols")
        exports |= e
    # main's own definitions also satisfy its references
    exports |= {n for n, shndx, _ in dynsyms(main_img) if shndx != 0}

    strong_missing = sorted(n for n, b in imports if n not in exports and b != 2)
    weak_missing = sorted(n for n, b in imports if n not in exports and b == 2)
    print(f"main imports {len(imports)} symbols")
    print(f"missing (strong): {len(strong_missing)}")
    for n in strong_missing[:60]:
        print("   ", n)
    print(f"missing (weak, allowed to stay unresolved): {len(weak_missing)}")
    for n in weak_missing[:20]:
        print("   ", n)
