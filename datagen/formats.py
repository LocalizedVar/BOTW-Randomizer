"""Minimal readers for the Nintendo formats BotW's RomFS uses. No dependencies.

  yaz0_decompress(bytes)  -> bytes          (.s* files: .smubin, .sbeventpack, ...)
  Sarc(bytes)             -> {name: bytes}  (.pack, .sbactorpack after Yaz0)
  byml_load(bytes)        -> python objects (.mubin, .byml; v2/v3/v4, LE or BE)
  msbt(bytes)             -> {label: text}

Written against the documented formats (ZeldaMods wiki / oead semantics).
Reading only.
"""
import os
import re
import struct


def dlc_romfs(romfs):
    """The DLC's dump next to the base game's, as Eden writes them: .../<title id>/romfs."""
    path = re.sub(r'01007EF00011E000(?=[/\\\\])', '01007EF00011F001', os.path.abspath(romfs), flags=re.I)
    assert os.path.exists(os.path.join(path, 'Pack', 'AocMainField.pack')), 'no DLC dump at ' + path
    return path


# --- Yaz0 --------------------------------------------------------------------

def yaz0_decompress(data):
    if data[:4] != b'Yaz0':
        return data
    size = struct.unpack_from('>I', data, 4)[0]
    out = bytearray(size)
    src, dst = 16, 0
    n = len(data)
    while dst < size and src < n:
        code = data[src]; src += 1
        for bit in range(8):
            if dst >= size:
                break
            if code & (0x80 >> bit):
                out[dst] = data[src]; dst += 1; src += 1
            else:
                b1, b2 = data[src], data[src + 1]; src += 2
                dist = ((b1 & 0xF) << 8 | b2) + 1
                cnt = b1 >> 4
                if cnt == 0:
                    cnt = data[src] + 0x12; src += 1
                else:
                    cnt += 2
                s = dst - dist
                if dist >= cnt:                       # no overlap: slice copy
                    out[dst:dst + cnt] = out[s:s + cnt]
                else:
                    for k in range(cnt):
                        out[dst + k] = out[s + k]
                dst += cnt
    return bytes(out)


# --- SARC --------------------------------------------------------------------

class Sarc(dict):
    def __init__(self, data):
        super().__init__()
        data = yaz0_decompress(data)
        assert data[:4] == b'SARC', data[:4]
        bom = struct.unpack_from('>H', data, 6)[0]
        e = '>' if bom == 0xFEFF else '<'
        data_off = struct.unpack_from(e + 'I', data, 0x0C)[0]
        sfat = struct.unpack_from(e + 'H', data, 4)[0]
        assert data[sfat:sfat + 4] == b'SFAT'
        count = struct.unpack_from(e + 'H', data, sfat + 6)[0]
        nodes = sfat + 0x0C
        sfnt = nodes + count * 0x10
        assert data[sfnt:sfnt + 4] == b'SFNT'
        names = sfnt + 8
        for i in range(count):
            _h, attr, s, t = struct.unpack_from(e + 'IIII', data, nodes + i * 0x10)
            if attr & 0x01000000:
                o = names + (attr & 0xFFFF) * 4
                name = data[o:data.index(b'\0', o)].decode('utf-8')
            else:
                name = f'_hash_{_h:08x}'
            self[name] = data[data_off + s:data_off + t]


# --- BYML --------------------------------------------------------------------

def byml_load(data):
    data = yaz0_decompress(data)
    if data[:2] == b'YB':
        e = '<'
    elif data[:2] == b'BY':
        e = '>'
    else:
        raise ValueError('not BYML: %r' % data[:4])
    version = struct.unpack_from(e + 'H', data, 2)[0]
    key_off, str_off, root_off = struct.unpack_from(e + 'III', data, 4)

    def u32(o):
        return struct.unpack_from(e + 'I', data, o)[0]

    def hdr(o):                       # (type, count) of a container node
        if e == '<':
            w = u32(o)
            return w & 0xFF, w >> 8
        return data[o], int.from_bytes(data[o + 1:o + 4], 'big')

    def strtab(o):
        if not o:
            return []
        t, cnt = hdr(o)
        assert t == 0xC2, hex(t)
        offs = [u32(o + 4 + 4 * i) for i in range(cnt + 1)]
        return [data[o + a:data.index(b'\0', o + a)].decode('utf-8') for a in offs[:cnt]]

    keys, strs = strtab(key_off), strtab(str_off)

    def value(t, v):
        if t == 0xA0: return strs[v]
        if t in (0xC0, 0xC1): return node(v)
        if t == 0xD0: return bool(v)
        if t == 0xD1: return struct.unpack(e + 'i', struct.pack(e + 'I', v))[0]
        if t == 0xD2: return struct.unpack(e + 'f', struct.pack(e + 'I', v))[0]
        if t == 0xD3: return v
        if t == 0xD4: return struct.unpack_from(e + 'q', data, v)[0]
        if t == 0xD5: return struct.unpack_from(e + 'Q', data, v)[0]
        if t == 0xD6: return struct.unpack_from(e + 'd', data, v)[0]
        if t == 0xFF: return None
        raise ValueError('unknown BYML type %#x' % t)

    def node(o):
        t, cnt = hdr(o)
        if t == 0xC0:                 # array
            types = data[o + 4:o + 4 + cnt]
            vals = o + 4 + ((cnt + 3) & ~3)
            return [value(types[i], u32(vals + 4 * i)) for i in range(cnt)]
        if t == 0xC1:                 # dictionary
            out = {}
            for i in range(cnt):
                p = o + 4 + 8 * i
                if e == '<':
                    w = u32(p); k, vt = w & 0xFFFFFF, w >> 24
                else:
                    k = int.from_bytes(data[p:p + 3], 'big'); vt = data[p + 3]
                out[keys[k]] = value(vt, u32(p + 4))
            return out
        raise ValueError('unexpected BYML node %#x at %#x' % (t, o))

    if not root_off:
        return None
    return node(root_off)


def aamp(d):
    """What is in the objects at the top of a parameter archive (AAMP, version 2): (hash of the object's name, hash of the value's name, its type, where it is)."""
    assert d[:4] == b'AAMP' and struct.unpack_from('<I', d, 4)[0] == 2
    root = 0x30 + struct.unpack_from('<I', d, 0x14)[0]
    first, count = struct.unpack_from('<HH', d, root + 8)      # places are counted in words, from where they stand
    for o in range(root + 4 * first, root + 4 * first + 8 * count, 8):
        name, to, n = struct.unpack_from('<IHH', d, o)
        for p in range(o + 4 * to, o + 4 * to + 8 * n, 8):
            key, packed = struct.unpack_from('<II', d, p)
            yield name, key, packed >> 24, p + 4 * (packed & 0xffffff)


# --- texts, and what the maps' units have ----------------------------------------

def msbt(data):
    """label -> text"""
    e = '>' if data[8:10] == b'\xfe\xff' else '<'
    p, sec = 0x20, {}
    for _ in range(struct.unpack_from(e + 'H', data, 0x0E)[0]):
        tag, size = data[p:p + 4], struct.unpack_from(e + 'I', data, p + 4)[0]
        sec[tag] = data[p + 0x10:p + 0x10 + size]
        p = (p + 0x10 + size + 15) & ~15
    lbl, txt = sec[b'LBL1'], sec[b'TXT2']
    n = struct.unpack_from(e + 'I', txt)[0]
    offs = [struct.unpack_from(e + 'I', txt, 4 + 4 * i)[0] for i in range(n)] + [len(txt)]
    out = {}
    for b in range(struct.unpack_from(e + 'I', lbl)[0]):
        cnt, q = struct.unpack_from(e + 'II', lbl, 4 + 8 * b)
        for _ in range(cnt):
            ln = lbl[q]
            i = struct.unpack_from(e + 'I', lbl, q + 1 + ln)[0]
            out[lbl[q + 1:q + 1 + ln].decode()] = txt[offs[i]:offs[i + 1]].decode('utf-16-be' if e == '>' else 'utf-16-le', 'replace').split('\0')[0]
            q += 5 + ln
    return out


def place_of(unit):
    """x, y, z of a unit of a map: a dict in some files, a list in others"""
    p = unit['Translate']
    return tuple(p[k] for k in 'XYZ') if isinstance(p, dict) else tuple(p)


def is_hot(climate):                         # does wood burn there?
    return climate in ('EldinClimateLv1', 'EldinClimateLv2')
