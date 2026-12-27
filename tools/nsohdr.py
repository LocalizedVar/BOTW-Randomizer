"""Prints the header of an .nso (main, subsdk9): where its three parts are, its id and its tables.

Usage: python -I nsohdr.py <file.nso>
"""
import struct, sys
b = open(sys.argv[1], 'rb').read(0x100)
magic, ver, _, flags = struct.unpack_from('<4sIII', b, 0)
print('magic', magic, 'version', ver, 'flags', hex(flags))
for i, n in enumerate(['text', 'ro', 'data']):
    fo, mo, sz, extra = struct.unpack_from('<IIII', b, 0x10 + i * 0x10)
    csz = struct.unpack_from('<I', b, 0x60 + i * 4)[0]
    print(f'{n:5} fileoff={fo:#x} memoff={mo:#x} size={sz:#x} compsize={csz:#x} extra={extra:#x}')
print('moduleId', b[0x40:0x60].hex())
print('reserved 0x6c..0x88', b[0x6c:0x88].hex())
print('api/dynstr/dynsym', [hex(x) for x in struct.unpack_from('<6I', b, 0x88)])
