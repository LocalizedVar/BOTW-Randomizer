"""Decompress a Switch NSO (LZ4 segments) and write an uncompressed NSO.

Usage: python -I nso_decompress.py <in.nso> <out.nso> [expected_sha256]

Layout written: original header, module name at 0x100, then text, ro, data
back to back; compressed-flag bits cleared and file sizes set to segment sizes.
Tries a few header conventions and keeps the one that hits expected_sha256.
"""
import hashlib
import struct
import sys


def lz4_block_decompress(src: bytes, out_size: int) -> bytes:
    dst = bytearray()
    i = 0
    n = len(src)
    while i < n:
        token = src[i]; i += 1
        lit = token >> 4
        if lit == 15:
            while True:
                b = src[i]; i += 1
                lit += b
                if b != 255:
                    break
        dst += src[i:i + lit]
        i += lit
        if i >= n:
            break
        off = src[i] | (src[i + 1] << 8); i += 2
        ml = token & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1
                ml += b
                if b != 255:
                    break
        ml += 4
        start = len(dst) - off
        if off >= ml:
            dst += dst[start:start + ml]
        else:
            # overlapping copy: repeat the pattern
            pat = dst[start:]
            reps, rem = divmod(ml, off)
            dst += pat * reps + pat[:rem]
    if len(dst) != out_size:
        raise ValueError(f"decompressed {len(dst):#x} bytes, expected {out_size:#x}")
    return bytes(dst)


def main():
    src_path, out_path = sys.argv[1], sys.argv[2]
    expected = sys.argv[3].lower() if len(sys.argv) > 3 else None
    raw = open(src_path, 'rb').read()
    hdr = bytearray(raw[:0x100])
    flags = struct.unpack_from('<I', hdr, 0xC)[0]

    segs = []
    for i in range(3):
        fo, mo, sz = struct.unpack_from('<III', hdr, 0x10 + i * 0x10)
        csz = struct.unpack_from('<I', hdr, 0x60 + i * 4)[0]
        blob = raw[fo:fo + csz]
        if flags & (1 << i):
            blob = lz4_block_decompress(blob, sz)
            print(f"segment {i}: decompressed {csz:#x} -> {sz:#x}")
        if flags & (8 << i):
            want = bytes(hdr[0xA0 + i * 0x20:0xA0 + (i + 1) * 0x20])
            ok = hashlib.sha256(blob).digest() == want
            print(f"segment {i}: embedded sha256 {'OK' if ok else 'MISMATCH'}")
            if not ok:
                sys.exit(1)
        segs.append(blob)

    name_off = struct.unpack_from('<I', hdr, 0x1C)[0]
    name_size = struct.unpack_from('<I', hdr, 0x2C)[0]
    name = raw[name_off:name_off + name_size]

    def build(new_flags):
        h = bytearray(hdr)
        struct.pack_into('<I', h, 0xC, new_flags)
        pos = 0x100 + len(name)
        for i, blob in enumerate(segs):
            struct.pack_into('<I', h, 0x10 + i * 0x10, pos)
            struct.pack_into('<I', h, 0x60 + i * 4, len(blob))
            pos += len(blob)
        return bytes(h) + name + b''.join(segs)

    def build_nx2elf():
        # shuffle2/nx2elf WriteUncompressedNso: the memory image after the
        # header, segment file offset = mem offset + 0x100, no module name.
        h = bytearray(hdr)
        struct.pack_into('<I', h, 0xC, flags & 0xf8)
        mems = [struct.unpack_from('<III', hdr, 0x10 + i * 0x10)[1:] for i in range(3)]
        for i, (mo, sz) in enumerate(mems):
            struct.pack_into('<I', h, 0x10 + i * 0x10, mo + 0x100)
            struct.pack_into('<I', h, 0x60 + i * 4, sz)
        struct.pack_into('<I', h, 0x1C, 0x100)   # segments[text].bss_align
        struct.pack_into('<I', h, 0x2C, 0)       # segments[rodata].bss_align
        image = bytearray(mems[2][0] + mems[2][1])
        for (mo, sz), blob in zip(mems, segs):
            image[mo:mo + sz] = blob
        return bytes(h) + bytes(image)

    candidates = [("nx2elf", None), ("flags&~7", flags & ~7), ("flags=0", 0),
                  ("flags kept", flags)]
    chosen = None
    for label, f in candidates:
        data = build_nx2elf() if label == "nx2elf" else build(f)
        digest = hashlib.sha256(data).hexdigest()
        print(f"{label:11} sha256 {digest}")
        if expected is None or digest == expected:
            chosen = data
            break
    if chosen is None:
        print("no layout matched the expected hash")
        sys.exit(2)
    open(out_path, 'wb').write(chosen)
    print("wrote", out_path, len(chosen), "bytes")


if __name__ == '__main__':
    main()
