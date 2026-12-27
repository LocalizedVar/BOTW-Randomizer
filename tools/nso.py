"""What the tools read out of a decompressed or LZ4 NSO: its memory image, and the dynamic section behind MOD0."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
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


def dynamic(img):
    """tag -> value: 5 strings, 6 symbols, 7/8 RELA and its size, 23/2 the PLT's, 36/35 RELR and its size, 4 the hash table"""
    mod0 = struct.unpack_from('<I', img, 4)[0]
    i = mod0 + struct.unpack_from('<i', img, mod0 + 4)[0]
    tags = {}
    while True:
        tag, value = struct.unpack_from('<qQ', img, i)
        i += 16
        if tag == 0:
            return tags
        tags.setdefault(tag, value)


def symbol_name(img, tags, index):
    at = tags[5] + struct.unpack_from('<I', img, tags[6] + index * 24)[0]
    return img[at:img.index(b'\0', at)].decode()


def relocations(img, tags, tables=((7, 8), (23, 2))):
    """(place, symbol's index, type, addend) of every RELA entry"""
    for table, size in tables:
        if table in tags:
            for r in range(tags[size] // 24):
                off, info, add = struct.unpack_from('<QQq', img, tags[table] + r * 24)
                yield off, info >> 32, info & 0xFFFFFFFF, add


def packed_pointers(img, tags):
    """place -> pointer. RELR: newer toolchains (1.9.0) pack most relative relocations there. What is added is already at the place."""
    out, base = {}, 0
    for k in range(tags[35] // 8 if 36 in tags else 0):
        e = struct.unpack_from('<Q', img, tags[36] + k * 8)[0]
        if e & 1 == 0:
            out[e] = struct.unpack_from('<Q', img, e)[0]
            base = e + 8
            continue
        for bit in range(1, 64):
            if e >> bit & 1:
                a = base + (bit - 1) * 8
                out[a] = struct.unpack_from('<Q', img, a)[0]
        base += 63 * 8
    return out
