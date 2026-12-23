"""Makes an NSO (a Switch program module) from a linked ELF. Format: switchbrew.org, "NSO"."""
import hashlib
import struct

PAGE = 0x1000


def segments(elf):
    assert elf[:4] == b'\x7fELF', 'not an ELF file'
    phoff, = struct.unpack_from('<Q', elf, 0x20)
    size, count = struct.unpack_from('<HH', elf, 0x36)
    out = []
    for i in range(count):
        kind, _, off, vaddr, _, filesz, memsz, _ = struct.unpack_from('<IIQQQQQQ', elf, phoff + i * size)
        if kind == 1:
            out.append((vaddr, elf[off:off + filesz], memsz))
    return out


def sections(elf):
    shoff, = struct.unpack_from('<Q', elf, 0x28)
    size, count, names = struct.unpack_from('<HHH', elf, 0x3A)
    rows = [struct.unpack_from('<IIQQQQIIQQ', elf, shoff + i * size) for i in range(count)]
    base = rows[names][4]
    return {elf[base + r[0]:elf.index(b'\0', base + r[0])].decode(): (r[3], r[5]) for r in rows}


def make(elf):
    seg = segments(elf)
    assert len(seg) == 3, f'{len(seg)} segments, 3 expected'
    for (a, _, n), (b, _, _) in zip(seg, seg[1:]):
        assert a % PAGE == b % PAGE == 0 and a + n <= b, 'segments overlap or are not on pages'
    sec, constants = sections(elf), seg[1][0]
    where = lambda name: (sec[name][0] - constants, sec[name][1])
    data = [bytes(s[1]) for s in seg]
    head = bytearray(0x100)
    struct.pack_into('<4sIII', head, 0, b'NSO0', 0, 0, 0b111000)      # bits 3 to 5: check the hashes
    pos = 0x101
    extra = (0x100, 1, seg[2][2] - len(data[2]))                      # name offset, name size, zeroed memory
    for i in range(3):
        struct.pack_into('<IIII', head, 0x10 + i * 0x10, pos, seg[i][0], len(data[i]), extra[i])
        struct.pack_into('<I', head, 0x60 + i * 4, len(data[i]))
        head[0xA0 + i * 0x20:0xC0 + i * 0x20] = hashlib.sha256(data[i]).digest()
        pos += len(data[i])
    head[0x40:0x54] = hashlib.sha1(b''.join(data)).digest()           # the module's build id
    struct.pack_into('<IIII', head, 0x90, *where('.dynstr'), *where('.dynsym'))
    return bytes(head) + b'\0' + b''.join(data)
