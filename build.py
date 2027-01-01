"""Builds the mod: build/exefs/subsdk9.

  python -I build.py [wiiu] [-DNAME=VALUE ...]

wiiu: build/wiiu/cemu/Randomizer instead, a graphic pack for Cemu.

Needs devkitA64 (only its compiler, linker and headers) in C:/devkitPro or $DEVKITPRO_WIN, and BOTW-ModdingSDK:
next to this repository or one folder further up, or where $BOTW_MODDING_SDK says.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PLACES = [os.path.join(HERE, *up, 'BOTW-ModdingSDK') for up in (['..'], ['..', '..'])]
SDK = os.path.abspath(os.environ.get('BOTW_MODDING_SDK') or next((p for p in PLACES if os.path.isdir(p)), PLACES[0]))


def need_sdk():
    if not os.path.isdir(SDK):
        sys.exit(f'BOTW-ModdingSDK is missing: {SDK}')


def main():
    need_sdk()
    sys.path.insert(0, os.path.join(SDK, 'build_tools'))
    import sdk
    src = os.path.join(HERE, 'src')
    defines = [a for a in sys.argv[1:] if a.startswith('-D')]
    if any(a.startswith('-DSELF_TEST') for a in defines):
        defines.append('-DMOD_DEV=1')                      # the SDK's part of it: buttons pressed by a script
    out = os.path.join(HERE, 'build')
    if 'wiiu' in sys.argv:
        return 0 if sdk.build(os.path.join(out, 'wiiu'), 'Randomizer', [src], [src], defines, target='wiiu') else 1
    return 0 if sdk.build(out, 'Randomizer', [src], [src], defines, versions=sdk.VERSIONS) else 1


if __name__ == '__main__':
    sys.exit(main())
