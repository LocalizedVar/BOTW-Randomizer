"""Find an NVN driver function inside an ExeFS module (sdk) by its proc name,
via the driver's own {name, function} tables, and disassemble its start.

Usage: python -I nvn_driver_proc.py <module> <nvnProcName> [count]
"""
import struct, sys
sys.path.insert(0, __import__('os').path.dirname(__file__))
from import_check import load_image
import capstone

path, want = sys.argv[1], sys.argv[2].encode()
count = int(sys.argv[3]) if len(sys.argv) > 3 else 80
img = load_image(path)
mod0 = struct.unpack_from('<I', img, 4)[0]
dyn = mod0 + struct.unpack_from('<i', img, mod0 + 4)[0]
tags, i = {}, dyn
while True:
    t, v = struct.unpack_from('<qQ', img, i); i += 16
    if t == 0: break
    tags.setdefault(t, v)
ptr = {}
for bt, st in ((7, 8),):
    if bt in tags:
        for r in range(tags[st] // 24):
            off, info, add = struct.unpack_from('<QQq', img, tags[bt] + r * 24)
            if info & 0xFFFFFFFF == 1027: ptr[off] = add
if 36 in tags:
    base = 0
    for k in range(tags[35] // 8):
        e = struct.unpack_from('<Q', img, tags[36] + k * 8)[0]
        if e & 1 == 0:
            ptr[e] = struct.unpack_from('<Q', img, e)[0]; base = e + 8
        else:
            for bit in range(1, 64):
                if e >> bit & 1:
                    a = base + (bit - 1) * 8; ptr[a] = struct.unpack_from('<Q', img, a)[0]
            base += 63 * 8
s = img.find(b'\0' + want + b'\0') + 1
assert s > 0, 'name not found'
slots = [a for a, t in ptr.items() if t == s]
print(f'string @{s:#x}; referenced by {len(slots)} pointer slot(s)')
md = capstone.Cs(capstone.CS_ARCH_ARM64, capstone.CS_MODE_ARM)
seen = set()
for a in slots:
    fn = ptr.get(a + 8)
    if fn is None or fn in seen: continue
    seen.add(fn)
    print(f'  table entry @{a:#x} -> function {fn:#x}')
    for ins in list(md.disasm(img[fn:fn + count * 4], fn))[:count]:
        print(f'     {ins.address:#08x} {ins.mnemonic:7} {ins.op_str}')
