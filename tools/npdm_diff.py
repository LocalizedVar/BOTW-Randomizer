"""Compare two main.npdm files: META header, services (ACI0 SAC) and kernel caps.

Usage: python -I npdm_diff.py <a.npdm> <b.npdm>
"""
import struct
import sys


def parse(path):
    d = open(path, 'rb').read()
    assert d[:4] == b'META', path
    out = {
        'flags': d[0xC],
        'main_thread_priority': d[0xE],
        'default_cpu': d[0xF],
        'system_resource_size': hex(struct.unpack_from('<I', d, 0x14)[0]),
        'version': hex(struct.unpack_from('<I', d, 0x18)[0]),
        'main_thread_stack_size': hex(struct.unpack_from('<I', d, 0x1C)[0]),
        'name': d[0x20:0x30].split(b'\0')[0].decode(errors='replace'),
    }
    aci_off, aci_size = struct.unpack_from('<II', d, 0x70)
    aci = d[aci_off:aci_off + aci_size]
    assert aci[:4] == b'ACI0'
    out['program_id'] = hex(struct.unpack_from('<Q', aci, 0x10)[0])
    fac_off, fac_sz, sac_off, sac_sz, kac_off, kac_sz = struct.unpack_from('<IIIIII', aci, 0x20)
    services, p = [], aci[sac_off:sac_off + sac_sz]
    i = 0
    while i < len(p):
        ctrl = p[i]; n = (ctrl & 7) + 1
        services.append(('S:' if ctrl & 0x80 else '') + p[i + 1:i + 1 + n].decode())
        i += 1 + n
    out['services'] = services
    caps = struct.unpack_from(f'<{kac_sz // 4}I', aci, kac_off)
    svcs, other = set(), []
    for c in caps:
        if c == 0xFFFFFFFF:
            continue
        low = (~c & (c + 1))            # lowest clear bit marks the type
        if low == 1 << 4:               # EnableSystemCalls
            idx = (c >> 29) & 7
            mask = (c >> 5) & 0xFFFFFF
            for b in range(24):
                if mask & (1 << b):
                    svcs.add(idx * 24 + b)
        else:
            other.append(f"{c:#010x}")
    out['svcs'] = svcs
    out['other_caps'] = other
    return out


a, b = parse(sys.argv[1]), parse(sys.argv[2])
for k in ('name', 'program_id', 'flags', 'main_thread_priority', 'default_cpu',
          'system_resource_size', 'version', 'main_thread_stack_size'):
    mark = '' if a[k] == b[k] else '   <-- differs'
    print(f"{k:24} {str(a[k]):22} {str(b[k]):22}{mark}")
sa, sb = set(a['services']), set(b['services'])
print(f"\nservices: {len(sa)} vs {len(sb)}")
print("  only in A:", sorted(sa - sb))
print("  only in B:", sorted(sb - sa))
print(f"\nsyscalls: {len(a['svcs'])} vs {len(b['svcs'])}")
print("  only in A:", sorted(hex(s) for s in a['svcs'] - b['svcs']))
print("  only in B:", sorted(hex(s) for s in b['svcs'] - a['svcs']))
oa, ob = set(a['other_caps']), set(b['other_caps'])
print(f"\nother kernel caps: {len(oa)} vs {len(ob)}")
print("  only in A:", sorted(oa - ob))
print("  only in B:", sorted(ob - oa))
