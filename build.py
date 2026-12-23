"""Builds the mod: build/exefs/subsdk9 and build/exefs/main.npdm.

  python -I build.py [-DNAME=VALUE ...]

Needs devkitA64 (only its compiler, linker and headers) in C:/devkitPro or $DEVKITPRO.
"""
import hashlib
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, 'build_tools'))
import npdm  # noqa: E402
import nso  # noqa: E402

GCC = os.path.join(os.environ.get('DEVKITPRO_WIN', 'C:/devkitPro'), 'devkitA64', 'bin', 'aarch64-none-elf-g++')
MACHINE = ['-march=armv8-a+crc', '-mtune=cortex-a57', '-fPIC', '-mtp=tpidrro_el0']
CODE = ['-std=gnu++20', '-O2', '-g0', '-fvisibility=hidden', '-fvisibility-inlines-hidden', '-ffunction-sections', '-fdata-sections',
        '-fno-exceptions', '-fno-rtti', '-fno-threadsafe-statics', '-fno-asynchronous-unwind-tables', '-fno-unwind-tables',
        '-fno-math-errno', '-fno-strict-aliasing', '-fno-tree-loop-distribute-patterns', '-Wall', '-Wextra', '-Wno-unused-parameter',
        '-DSWITCH_BUILD=1']
LINK = ['-shared', '-nostdlib', '-Wl,-Bsymbolic,-z,now,-z,text,-z,norelro,-z,max-page-size=4096,--gc-sections,--hash-style=both,'
        '-init=ModuleStart,--no-dynamic-linker,--no-warn-rwx-segments', '-T', os.path.join(HERE, 'build_tools', 'module.ld'),
        '-Wl,--version-script=' + os.path.join(HERE, 'build_tools', 'exports.txt')]


def main():
    out = os.path.join(HERE, 'build')
    os.makedirs(os.path.join(out, 'obj'), exist_ok=True)
    os.makedirs(os.path.join(out, 'exefs'), exist_ok=True)
    src = os.path.join(HERE, 'src')
    files = [os.path.join(d, f) for d, _, names in os.walk(src) for f in sorted(names) if f.endswith(('.cpp', '.s'))]
    defines = [a for a in sys.argv[1:] if a.startswith('-D')]
    # Tells one build from the next (welcome.hpp); the same sources always give the same.
    sources = hashlib.sha256()
    for d, _, names in sorted(os.walk(src)):
        for f in sorted(names):
            sources.update(f.encode() + open(os.path.join(d, f), 'rb').read())
    defines.append(f'-DBUILD_ID=0x{sources.hexdigest()[:8]}u')

    def compile_one(path):
        obj = os.path.join(out, 'obj', os.path.relpath(path, src).replace(os.sep, '_') + '.o')
        flags = [] if path.endswith('.s') else CODE + defines
        r = subprocess.run([GCC, *MACHINE, *flags, '-I', src, '-c', path, '-o', obj], capture_output=True, text=True)
        return r.returncode, r.stderr, obj

    with ThreadPoolExecutor(os.cpu_count()) as ex:
        done = list(ex.map(compile_one, files))
    for rc, text, _ in done:
        if text:
            print(text)
    if any(rc for rc, _, _ in done):
        return 1
    elf = os.path.join(out, 'randomizer.elf')
    r = subprocess.run([GCC, *LINK, *[o for _, _, o in done], '-lgcc', '-Wl,-Map=' + os.path.join(out, 'randomizer.map'), '-o', elf],
                       capture_output=True, text=True)
    if r.stderr:
        print(r.stderr)
    if r.returncode:
        return 1
    module = nso.make(open(elf, 'rb').read())
    open(os.path.join(out, 'exefs', 'subsdk9'), 'wb').write(module)
    open(os.path.join(out, 'exefs', 'main.npdm'), 'wb').write(npdm.make())
    print(f'subsdk9: {len(module)} bytes')
    return 0


if __name__ == '__main__':
    sys.exit(main())
