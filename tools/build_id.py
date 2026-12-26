"""Which version of the game a dumped `main` is, and the line for it in src/game/versions.cpp.

Usage: python -I build_id.py <main> [<main> ...]
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from import_check import load_image  # noqa: E402

VERSIONS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'game', 'versions.cpp')


def known():
    """build id -> (name, where it is, ported)"""
    out = {}
    for name, at, ident, rest in re.findall(r'\{"([\d.]+)", (0x[0-9a-f]+), \{([^}]*)\}, (.*?)\},', open(VERSIONS, encoding='utf-8').read()):
        out[bytes(int(b, 16) for b in ident.split(','))] = name, int(at, 16), 'nullptr' not in rest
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
        print(f'{path}\n  {"version " + name + (", ported" if ported else ", not ported yet") if name else "not in versions.cpp"}'
              f'{f"  WRONG PLACE THERE: {listed:#x}" if wrong else ""}')
        print(f'  {{"{name or "?"}", {at:#x}, {{{", ".join(f"0x{b:02X}" for b in ident)}}}, nullptr, nullptr}},')
    return bad


if __name__ == '__main__':
    sys.exit(main())
