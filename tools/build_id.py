"""Which version of the game a dumped `main` is, and the line for it in the SDK's targets/switch/game/version.hpp.

Usage: python -I build_id.py <main> [<main> ...]
"""
import os
import re
import sys

sys.path[:0] = [os.path.dirname(os.path.abspath(__file__)), os.path.dirname(os.path.dirname(os.path.abspath(__file__)))]
from build import SDK  # noqa: E402
from import_check import load_image  # noqa: E402

VERSIONS = os.path.join(SDK, 'targets', 'switch', 'game', 'version.hpp')


def known():
    """build id -> (name, where it is, ported)"""
    out = {}
    for name, at, ident, rest in re.findall(r'\{"([\d.]+)", (0x[0-9a-f]+), \{([^}]*)\}, (\w+)\},', open(VERSIONS, encoding='utf-8').read()):
        out[bytes(int(b, 16) for b in ident.split(','))] = name, int(at, 16), rest != 'kNoColumn'
    return out


def main():
    versions, bad = known(), 0
    for path in sys.argv[1:]:
        raw = open(path, 'rb').read()
        if raw[:4] != b'NSO0':
            sys.exit(f'{path}: not an NSO')
        ident, image = raw[0x40:0x50], load_image(path)
        if image.count(ident) != 1:
            sys.exit(f'{path}: its build id is there {image.count(ident)} times')
        at = image.find(ident)
        name, listed, ported = versions.get(ident, (None, 0, False))
        wrong = name and listed != at
        bad += bool(wrong)
        print(f'{path}\n  {"version " + name + (", ported" if ported else ", not ported yet") if name else "not in version.hpp"}'
              f'{f"  WRONG PLACE THERE: {listed:#x}" if wrong else ""}')
        print(f'  {{"{name or "?"}", {at:#x}, {{{", ".join(f"0x{b:02X}" for b in ident)}}}, kNoColumn}},')
    return bad


if __name__ == '__main__':
    sys.exit(main())
