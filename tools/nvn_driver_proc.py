"""Find an NVN driver function inside an ExeFS module (sdk) by its proc name,
via the driver's own {name, function} tables, and disassemble its start.

Usage: python -I nvn_driver_proc.py <module> <nvnProcName> [count]
"""
import struct, sys
sys.path.insert(0, __import__('os').path.dirname(__file__))
from nso import dynamic, load_image, packed_pointers, relocations
import capstone

path, want = sys.argv[1], sys.argv[2].encode()
count = int(sys.argv[3]) if len(sys.argv) > 3 else 80
img = load_image(path)
tags = dynamic(img)
ptr = {off: add for off, _, typ, add in relocations(img, tags, ((7, 8),)) if typ == 1027}
ptr.update(packed_pointers(img, tags))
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
