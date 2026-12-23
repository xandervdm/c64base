#!/usr/bin/env python3
"""run.py - run the unit tests (or the ones named on the command line).

    python3 tests/run.py [-v] [test_dates ...]

Each tests/unit/test_*.cpp is compiled with Oscar64 and run in its built-in emulator: the
same compiler and the same 6502 code as the real program, but with a drive, a screen and a
keyboard that exist only in memory (tests/unit/fake). The sources are copied to build/test,
and the copies use the fakes: fk_open() instead of krnio_open(), and so on.
"""
import concurrent.futures, glob, os, re, shutil, subprocess, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.chdir(ROOT)
OUT = 'build/test'


# The compiler: $OSCAR64, next to the project, or in the PATH
def find_oscar():
    for p in (os.environ.get('OSCAR64'), '../tools/oscar64/bin/oscar64', shutil.which('oscar64')):
        if p and os.path.exists(p):
            return os.path.abspath(p)
    sys.exit('Oscar64 not found: put it in the PATH or in $OSCAR64')


def prepare():
    """The copies of lib/ and src/ that use the fake hardware (line numbers stay the same)"""
    shutil.rmtree(OUT, ignore_errors=True)
    for f in glob.glob('lib/*/*') + glob.glob('src/*'):
        if not f.endswith(('.h', '.cpp')):
            continue
        s = open(f, encoding='utf-8').read()
        s = s.replace('<c64/kernalio.h>', '<fake/fakeio.h>')
        s = s.replace('krnio_', 'fk_').replace('krnioerr', 'fkerr')
        if f.startswith('src/'):
            s = s.replace('<soft80/soft80.h>', '<fake/soft80.h>')
        if f == 'src/app.h':
            # one piece of memory, laid out by tests/unit/apptest.h, instead of overlays
            s = re.sub(r'^#pragma (region|overlay|heapsize|stacksize|compile)\b.*', '', s, flags=re.M)
            s = re.sub(r'^#define (SEARCH|STRUCT|FORM)_BUFFERS .*', r'#define \1_BUFFERS 0xf600', s, flags=re.M)
            s = re.sub(r'^#define OVL_END .*', '#define OVL_END 0xfe00', s, flags=re.M)
            # (test_overlay loads one into memory that is free, test_corners has a short result list)
            s = re.sub(r'^#define OVL_START .*', '#define OVL_START TEST_OVL_START', s, flags=re.M)
            s = s.replace('MAX_RESULTS = 1024', 'MAX_RESULTS = TEST_MAX_RESULTS')
        if f == 'src/main.cpp':
            # the tests have their own main(), and overlays are just there
            s = re.sub(r'^#pragma compile\b.*', '', s, flags=re.M)
            s = s.replace('static byte ovl_device;', 'byte ovl_device = 8;')
            s = s.replace('static const char build_stamp[]', 'const char build_stamp[]')
            # and run the main loop until the keys they typed are used up
            s = s.replace('int main() {', 'int app_main() {')
            a = '    for (;;) {\n        byte k = C::poll_key();\n        if (k == KEY_NONE) {\n'
            assert a in s, 'the main loop has changed: adapt tests/run.py'
            s = s.replace(a, '    return 0;}int app_loop() {for (;;) {\n        byte k = C::main_key();\n'
                             '        if (k == KEY_NONE) { static bool again; again = !again; if (!again) return 0;\n')
            # (random keys must not leave the program)
            s = s.replace('static void quit() {', 'static void quit() { if (fs_main_hook) return;')
            # (Find is there without its overlay, see add_missing())
            a = 'else if (use_overlay(OVL_FILE)) find_in_file();'
            assert a in s
            s = s.replace(a, 'else find_in_file();')
            s = s.replace('\nstatic void refresh() {', '\nvoid refresh() {')
            s = s.replace('\nbool use_overlay(byte id) {', '\nbool real_use_overlay(byte id) {')
        to = os.path.join(OUT, f)
        os.makedirs(os.path.dirname(to), exist_ok=True)
        open(to, 'w', encoding='utf-8').write(s)


    # the reader of .FMT forms alone, for the test of the form designer (CBFILE is too big)
    s = open(OUT + '/src/ovl_file.cpp', encoding='utf-8').read()
    s = s[s.index('// ---- Custom forms: reading'):s.index('// ---- File picker')]
    open(OUT + '/src/loadform.inc', 'w', encoding='utf-8').write('static const byte LFN_FILE = 6;\n' + s)
    # the start screen and the settings, without the font and the stamp of the overlay
    s = open(OUT + '/src/ovl_font.cpp', encoding='utf-8').read()
    s = re.sub(r'^#pragma (code|data).*|^__export.*|^#include <soft80.*', '', s, flags=re.M)
    s = re.sub(r'\bline\b', 'cfg_line', s).replace('void start_screen()', 'void real_start_screen()')
    open(OUT + '/src/startup.inc', 'w', encoding='utf-8').write(s)
    # two overlays without a part that is tested elsewhere, or the tests are too big
    for name, cut in (('ovl_struct', '// ---- The index of a big table'), ('ovl_search', '#undef FIND_NAME')):
        s = open(f'{OUT}/src/{name}.cpp', encoding='utf-8').read()
        open(f'{OUT}/src/{name}_ui.cpp', 'w', encoding='utf-8').write(s[:s.index(cut)])
    # the tests go next to them: #pragma compile only finds files in the same folder
    for f in glob.glob('tests/unit/*.*'):
        shutil.copy(f, OUT + '/src')
    for f in glob.glob(OUT + '/src/test_*.cpp'):
        add_missing(f)
    # the real line editor, for the fake screen
    s = open('lib/soft80/soft80.cpp', encoding='utf-8').read()
    # and all of it, for test_soft80
    real = s.replace('#include "soft80.h"', '#include "soft80real.h"')
    open(OUT + '/src/soft80real.cpp', 'w', encoding='utf-8').write(real)
    h = open('lib/soft80/soft80.h', encoding='utf-8').read()
    open(OUT + '/src/soft80real.h', 'w', encoding='utf-8').write(h.replace('"soft80.cpp"', '"soft80real.cpp"'))
    shutil.copy('lib/soft80/soft80_font.h', OUT + '/src')
    # the fast routines for the serial bus, which the other tests go without (DBF_PLAIN_READ)
    bus = open(OUT + '/lib/dbf/dbf.cpp', encoding='utf-8').read()
    bus = bus[bus.index('#ifndef DBF_PLAIN_READ'):bus.index('// Ask the drive to go to a place in the file.')]
    open(OUT + '/src/serial.inc', 'w', encoding='utf-8').write(bus)
    m = re.search(r'^byte Console::input\(.*?^}\n', s, re.M | re.S)
    open(OUT + '/input.inc', 'w', encoding='utf-8').write(m[0])


def add_missing(path):
    """The main program calls functions in overlays; add those a test doesn't have"""
    s = open(path, encoding='utf-8').read()
    seen, todo = s, [s]
    while todo:
        for h in re.findall(r'#include "(\w+test\.h)"', todo.pop()):
            todo.append(open('tests/unit/' + h, encoding='utf-8').read())
            seen += todo[-1]
    if 'apptest.h' not in seen:
        return
    if 'ovl_file.cpp' not in seen:
        s += '\n#define FIND_NAME find_in_file\n#include "find.h"\n'
    if 'ovl_search.cpp' not in seen:
        s += '\nvoid find_in_search() {}\n'
    if 'ovl_struct.cpp' not in seen and 'big_index' not in seen:
        s += '\nvoid big_index() {}\n'
    open(path, 'w', encoding='utf-8').write(s)


def options(name):
    """More compiler options, from a line "// run.py: -dX=1" in the test"""
    m = re.search(r'^// run.py: (.*)', open(f'tests/unit/{name}.cpp', encoding='utf-8').read(), re.M)
    o = m[1].split() if m else []
    for d in ('-dTEST_OVL_START=0x6900', '-dTEST_MAX_RESULTS=1024'):
        if not any(x.startswith(d.split('=')[0]) for x in o): o.append(d)
    return o


def run(oscar, n, more=()):
    """Compile and run one test: its name, the result line, seconds, all it printed"""
    t0 = time.time()
    try:
        r = subprocess.run([oscar, '-n', '-O2', '-e', '-tf=prg', '-dDBF_PLAIN_READ', f'-i={OUT}/lib', f'-i={OUT}/src', f'-i={OUT}', '-i=tests/unit',
                            *options(n), *more, f'-o={OUT}/{n}.prg', f'{OUT}/src/{n}.cpp'],
                           capture_output=True, timeout=300, env={**os.environ, 'OSCAR_COV': f'{OUT}/{n}.cov'})      # (see coverage.py)
        text = (r.stdout + r.stderr).decode('latin1')
    except subprocess.TimeoutExpired as e:
        text = (e.stdout or b'').decode('latin1') + '\nit took too long: an endless loop?'
    return n, re.search(r'RESULT (\d+) checks, (\d+) failed', text), time.time() - t0, text


def main():
    args = [a for a in sys.argv[1:] if a != '-v']
    verbose = '-v' in sys.argv
    names = args or sorted(os.path.basename(f)[:-4] for f in glob.glob('tests/unit/test_*.cpp'))
    oscar = find_oscar()
    prepare()
    bad, total = [], 0
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
        for n, m, seconds, text in ex.map(lambda n: run(oscar, n), names):
            ok = bool(m) and m[2] == '0'
            total += int(m[1]) if m else 0
            print('%-4s %-16s %7s checks %6.1f s' % ('ok' if ok else 'FAIL', n, m[1] if m else '-', seconds), flush=True)
            if not ok:
                bad.append(n)
            if not ok or verbose:
                show = [l for l in text.split('\n') if not re.search(r'info \d+|warning 2\d\d\d|^Starting|^Running', l)]
                print('\n'.join('     ' + l for l in show[-60:]))
    print('%d unit checks, %s' % (total, 'all passed' if not bad else 'FAILED: ' + ', '.join(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
