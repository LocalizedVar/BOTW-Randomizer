"""Builds and runs the randomizer's PC tests with MSVC.

  python -I run.py [romfs dir] [folder for menu images] [--keep]

Without a romfs the menu is tested with its built-in font only. With an image
folder the menu pages are rendered there as .ppm files. datagen/shuffle.py is
checked against the C++ shuffle when the chest list is present. --keep: leaves the
folder with the test programs (and the game's texts) there, to look into a failure.
"""
import glob
import os
import shutil
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
INC = os.path.join(ROOT, 'src')
sys.path.insert(0, ROOT)
from build import SDK, need_sdk  # noqa: E402
TESTS = ('data_test', 'menu_test', 'spoiler_test', 'enemy_test', 'debug_test', 'loose_test', 'entrance_test',
         'hint_test', 'stats_test', 'tracker_test', 'shop_test', 'message_test', 'route_test', 'old_runs_test')
OLD_RUNS = 'e92c1f15'         # what old_runs_test.cpp printed with the headers of 1.1.0


def messages(romfs, to):
    """The game's texts in three languages, one .msbt file each, for message_test."""
    sys.path.insert(0, os.path.join(ROOT, 'datagen'))
    from formats import Sarc, yaz0_decompress
    for lang in ('USen', 'EUde', 'JPja'):
        pack = os.path.join(romfs, 'Pack', f'Bootup_{lang}.pack')
        if not os.path.exists(pack):
            continue
        for name, data in Sarc(open(pack, 'rb').read()).items():
            if 'Message' in name and data[:4] == b'Yaz0':
                for inner, msbt in Sarc(yaz0_decompress(data)).items():
                    path = os.path.join(to, lang, inner)
                    os.makedirs(os.path.dirname(path), exist_ok=True)
                    with open(path, 'wb') as f:
                        f.write(msbt)
    return to


def main():
    need_sdk()
    keep = '--keep' in sys.argv
    if keep:
        sys.argv.remove('--keep')
    tmp = tempfile.mkdtemp(prefix='rando_test_')
    try:
        return run_all(tmp)
    finally:
        if keep:
            print('kept:', tmp)
        else:
            shutil.rmtree(tmp, ignore_errors=True)


def run_all(tmp):
    vc = sorted(glob.glob(r'C:\Program Files*\Microsoft Visual Studio\*\*\VC\Auxiliary\Build\vcvars64.bat'))
    if not vc:
        sys.exit('no Visual C++ found')
    pack = os.path.join(sys.argv[1], 'Pack', 'Bootup_USen.pack') if len(sys.argv) > 1 else '-'
    font = os.path.join(sys.argv[1], 'Font', 'Font_US.sbfarc') if len(sys.argv) > 1 else '-'
    first = len(sys.argv) > 1 and open(os.path.join(sys.argv[1], 'System', 'Version.txt')).read().strip() == '1.0.0'
    out = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else None
    if out:
        os.makedirs(out, exist_ok=True)

    def build(name):
        bat = os.path.join(tmp, name + '.bat')
        with open(bat, 'w') as f:
            f.write(f'@call "{vc[-1]}" >nul 2>nul\n@cl /nologo /std:c++20 /EHsc /O2 /W3 /wd4244 /wd4305 /wd4838 /wd4267 '
                    f'/F8000000 /I "{INC}" /I "{SDK}\\src" /I "{SDK}\\targets\\switch" '
                    f'"{os.path.join(HERE, name)}.cpp" /Fe:"{tmp}\\{name}.exe" /Fo:"{tmp}\\{name}.obj"\n')
        r = subprocess.run(['cmd', '/c', bat], capture_output=True, text=True, cwd=tmp)
        return r.returncode, r.stdout

    def run(args, cwd=None):
        start = time.time()
        r = subprocess.run(args, capture_output=True, text=True, cwd=cwd or tmp)
        name = ' '.join(os.path.basename(a) for a in args if a not in (sys.executable, '-I'))
        return r.returncode, r.stdout + r.stderr, f'{time.time() - start:5.1f} s  {name[:90]}'

    bad, times, begun = 0, [], time.time()
    with ThreadPoolExecutor(14) as ex:
        for rc, text in ex.map(build, TESTS):
            if rc:
                sys.exit(text)
            if 'warning' in text:
                print(text)
        times.append(f'{time.time() - begun:5.1f} s  compiling')
        old = ex.submit(run, [f'{tmp}\\old_runs_test.exe'])
        jobs = [ex.submit(run, [f'{tmp}\\shop_test.exe']),
                ex.submit(run, [f'{tmp}\\route_test.exe']),
                ex.submit(run, [f'{tmp}\\entrance_test.exe']),
                ex.submit(run, [f'{tmp}\\enemy_test.exe']),
                ex.submit(run, [f'{tmp}\\stats_test.exe']),
                ex.submit(run, [f'{tmp}\\loose_test.exe']),
                ex.submit(run, [f'{tmp}\\tracker_test.exe', font, sys.argv[1] if len(sys.argv) > 1 else '-'] + (['render'] if out else []), out),
                ex.submit(run, [f'{tmp}\\spoiler_test.exe', pack]),
                ex.submit(run, [f'{tmp}\\hint_test.exe', font, pack] + (['render'] if out else []), out),
                ex.submit(run, [f'{tmp}\\menu_test.exe', font] + (['render'] if out else []), out),
                ex.submit(run, [f'{tmp}\\debug_test.exe', font, pack] + (['render'] if out else []), out)]
        if len(sys.argv) < 2:
            jobs.append(ex.submit(run, [f'{tmp}\\message_test.exe']))
        jobs += [ex.submit(run, [f'{tmp}\\data_test.exe', str(p), '4']) for p in range(4)]
        jobs += [ex.submit(run, [f'{tmp}\\debug_test.exe', font, pack, m]) for m in ('G-7', 'Dungeon012', 'RemainsWater')]
        jobs += [ex.submit(run, [f'{tmp}\\debug_test.exe', font, pack, 'fuzz', str(s)]) for s in (7, 8, 9, 10)]
        chests = os.path.join(ROOT, 'datagen', 'out', 'chests_190.json')
        if os.path.exists(chests):
            jobs.append(ex.submit(run, [sys.executable, '-I', os.path.join(ROOT, 'datagen', 'shuffle.py'), chests,
                                        '--check', f'{tmp}\\data_test.exe']))
            if len(sys.argv) > 1 and not first:        # places are worked out with the names of the DLC's shrines
                jobs.append(ex.submit(run, [sys.executable, '-I', os.path.join(ROOT, 'datagen', 'shuffle.py'), chests,
                                            '--check-log', f'{tmp}\\spoiler_test.exe', sys.argv[1]]))
        if len(sys.argv) > 1:
            jobs.append(ex.submit(run, [sys.executable, '-I', os.path.join(ROOT, 'datagen', 'check_events.py'), sys.argv[1]]))
            jobs.append(ex.submit(lambda: run([f'{tmp}\\message_test.exe', messages(sys.argv[1], os.path.join(tmp, 'messages'))])))
        same = old.result()[1].strip() == OLD_RUNS
        print('old_runs_test: ' + ('ok' if same else f'FAILED, {old.result()[1].strip()} and not {OLD_RUNS}: older runs would change'))
        bad += not same
        for j in jobs:
            rc, text, took = j.result()
            times.append(took)
            print(text.rstrip())
            bad += rc != 0
    print('\n'.join(times))
    print('ALL OK' if not bad else f'{bad} TEST(S) FAILED')
    return bad


if __name__ == '__main__':
    sys.exit(main())
