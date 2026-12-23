#!/usr/bin/env python3
"""coverage.py - which lines of the program do the unit tests run?

    OSCAR64=.../patched/oscar64 python3 tests/coverage.py [-l] [-1] [test ...]

Needs an Oscar64 built with tests/oscar64-coverage.patch: its emulator then writes down, for each
piece of code, the source line it was made from and whether it was executed. -l lists the lines
that no test runs; -1 measures once instead of three times (quicker, less exact). A line without code of its own (a comment, a declaration, or something the
optimiser has merged into its neighbours) isn't counted.

"// no unit test: reason" at the end of a line, or above a block between "// no unit test
{: reason" and "// }", leaves lines out: only for what can't run in an emulator without a drive.
"""
import concurrent.futures, difflib, glob, os, re, subprocess, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run as unit

FILES = sorted(f for f in glob.glob('lib/*/*.cpp') + glob.glob('lib/dbf/*.h') + glob.glob('src/*.cpp') + ['src/find.h', 'lib/soft80/soft80.h', 'src/app.h'])
# copies that aren't line for line like the original
MADE_FROM = {'loadform.inc': 'src/ovl_file.cpp', 'startup.inc': 'src/ovl_font.cpp', 'ovl_struct_ui.cpp': 'src/ovl_struct.cpp',
             'ovl_search_ui.cpp': 'src/ovl_search.cpp', 'input.inc': 'lib/soft80/soft80.cpp', 'soft80real.cpp': 'lib/soft80/soft80.cpp',
             'soft80real.h': 'lib/soft80/soft80.h', 'serial.inc': 'lib/dbf/dbf.cpp'}


def lines(path):
    s = open(path, encoding='utf-8').read()
    return s.replace('krnio_', 'fk_').replace('krnioerr', 'fkerr').split('\n')


def line_map(copy, original):
    """line in the copy -> line in the original"""
    a, b = lines(copy), lines(original)
    return {i + k + 1: j + k + 1 for i, j, n in difflib.SequenceMatcher(None, a, b, False).get_matching_blocks() for k in range(n)}


def functions(path):
    """First and last line of each function: from a line with "{" at its end to a "}" of its own"""
    start = 0
    for i, l in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
        if re.match(r'[A-Za-z_].*\)( const)?\s*\{', l): start = i
        if start and (l == '}' or (i == start and l.endswith('}'))):
            yield start, i
            start = 0


def follow(path, ran):
    """The optimiser moves and merges code, and then a line seems not to have run although the
    ones around it did. In a block, one line after the other is executed: so if a line's neighbour
    (indented the same) has run, and nothing between them can jump, it has run too."""
    src = [''] + open(path, encoding='utf-8').read().split('\n')
    jump = re.compile(r'\b(return|break|continue|goto)\b')
    depth = lambda i: len(src[i]) - len(src[i].lstrip())
    def neighbour(i, step):
        k = i + step
        while 0 < k < len(src):
            t = src[k].strip()
            if t and not t.startswith('//'):
                if depth(k) < depth(i) or re.match(r'(case|default)\b|\w+:$', t): return None
                if step < 0 and jump.search(t): return None
                if k in ran and (depth(k) == depth(i) or (step > 0 and ran[k])) and not t.startswith('else'): return k
            k += step
    again = True
    while again:
        again = False
        for i in [i for i, h in ran.items() if not h]:
            if re.match(r'\s*(case|default|else)', src[i]): continue
            if ran.get(neighbour(i, 1)) or ran.get(neighbour(i, -1)):
                ran[i] = again = True


def left_out(path):
    """Lines marked with "no unit test\""""
    out, block = set(), False
    for i, l in enumerate(open(path, encoding='utf-8').read().split('\n'), 1):
        if '// no unit test {' in l: block = True
        if block or '// no unit test' in l: out.add(i)
        if block and re.match(r'\s*// }', l): block = False
    return out


def collect(code, n):
    """Add what test n has run"""
    path, maps = '%s/%s.cov' % (unit.OUT, n), {}
    if not os.path.exists(path): sys.exit('no %s: is this the patched Oscar64?' % path)
    for l in open(path, encoding='latin1'):
        line, hit, name = l.rstrip('\n').split(' ', 2)
        name = os.path.normpath(name)
        if unit.OUT not in name: continue
        name = name.split(unit.OUT + '/', 1)[1]
        line, base, f = int(line), os.path.basename(name), name
        if base in MADE_FROM:
            f = MADE_FROM[base]
            if name not in maps: maps[name] = line_map(unit.OUT + '/' + name, f)
            line = maps[name].get(line)
        if f in code and line: code[f][line] = code[f].get(line, False) or hit != '0'


def main():
    show = '-l' in sys.argv
    names = [a for a in sys.argv[1:] if a not in ('-l', '-1')] or sorted(os.path.basename(f)[:-4] for f in glob.glob('tests/unit/test_*.cpp'))
    oscar = unit.find_oscar()
    code = {f: {} for f in FILES}                 # file -> line -> was it run?
    # Twice, because the compiler collects repeated code in subroutines ("outline"), and then can't
    # say which of the lines it belongs to. Without that some tests don't fit in memory.
    #
    # And a third time without optimising at all, for the few tests that fit then: there every line
    # still has its own code.
    for how in ('normal',) if '-1' in sys.argv else ('normal', 'no outline', 'plain'):
        unit.prepare()
        if how != 'normal':
            for f in glob.glob(unit.OUT + '/**/*.cpp', recursive=True) + glob.glob(unit.OUT + '/src/*.h'):
                s = open(f, encoding='utf-8').read()
                open(f, 'w', encoding='utf-8').write(s.replace('(size, outline)', '(size)') if how != 'plain' else re.sub(r'^#pragma optimize.*', '', s, flags=re.M))
        with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
            for n, m, _, text in ex.map(lambda n: unit.run(oscar, n, ['-g', '-O0'] if how == 'plain' else ['-g']), names):
                if m and m[2] == '0': collect(code, n)
                elif how == 'normal': print(n + ' FAILS: ' + text[-300:])
    # Functions that the real program has, and no test
    r = subprocess.run([oscar, '-n', '-g', '-O2', '-tf=prg', '-i=lib', '-i=src', '-o=%s/whole.prg' % unit.OUT, 'src/main.cpp'], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stdout + r.stderr)
    whole = {}
    for l in open(unit.OUT + '/whole.asm', encoding='latin1'):
        m = re.match(r'^;\s*(\d+), "(.*)"', l)
        if m: whole.setdefault(os.path.relpath(m[2]), set()).add(int(m[1]))
    for f in FILES:
        if f.endswith('.cpp'):
            for a, b in functions(f):
                has = {i for i in whole.get(f, ()) if a <= i <= b}
                if has and not any(a <= i <= b for i in code[f]): code[f].update({i: False for i in has})
    for f in FILES: follow(f, code[f])
    all_run = all_code = 0
    for f in FILES:
        out = left_out(f)
        src = open(f, encoding='utf-8').read().split('\n')
        got = {i: h for i, h in code[f].items() if i not in out and src[i - 1].strip('}; \t')}
        if not got: continue
        ran = sum(got.values())
        all_run += ran; all_code += len(got)
        print('%6.1f%%  %4d of %4d  %s' % (100 * ran / len(got), ran, len(got), f))
        if show:
            for i in sorted(i for i, h in got.items() if not h): print('      %5d  %s' % (i, src[i - 1].strip()[:110]))
    print('%6.1f%%  %4d of %4d  lines with code' % (100 * all_run / max(1, all_code), all_run, all_code))
    return 0 if all_run == all_code else 1


if __name__ == '__main__':
    sys.exit(main())
