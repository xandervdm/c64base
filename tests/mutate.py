#!/usr/bin/env python3
"""mutate.py - test the tests: break the program on purpose, and see if they notice.

    python3 tests/mutate.py [number] [seed]

Makes a copy of the project, changes one small thing at a time (< becomes <=, == becomes !=, 1
becomes 2, ...) and runs the unit tests that belong to that file. A change that no test
notices is listed: it is harmless, or something is missing in the tests. Takes about a quarter
of a minute for each change.
"""
import concurrent.futures, os, random, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# Which tests belong to which file (all of them each time would take hours)
TESTS = {
    'lib/dbf/dbf.cpp': 'test_dates test_fields test_merge test_index test_bigindex test_struct test_table test_faults test_corners test_odd test_plain',
    'lib/soft80/soft80.cpp': 'test_soft80 test_edit',
    'src/main.cpp': 'test_edit test_rare test_overlay test_bigapp test_randomkeys test_search test_cmd test_designer test_pack test_menu',
    'src/ovl_cmd.cpp': 'test_expr test_cmd test_change test_listfile test_longlist test_printer test_prompt',
    'src/ovl_search.cpp': 'test_search test_searchorder test_searchend test_export',
    'src/ovl_struct.cpp': 'test_structure test_bigapp',
    'src/ovl_form.cpp': 'test_designer test_randomform',
    'src/ovl_file.cpp': 'test_open test_picker test_save test_pack test_menu test_formread test_bigfile test_growing test_missing test_picklist',
    'src/ovl_font.cpp': 'test_start',
}
# The kinds of mistakes: what is replaced by what
SWAPS = [(' < ', ' <= '), (' > ', ' >= '), (' <= ', ' < '), (' >= ', ' > '), (' == ', ' != '), (' != ', ' == '), (' && ', ' || '),
         (' || ', ' && '), (' + 1', ''), (' - 1', ''), (' + ', ' - '), ('true', 'false'), ('false', 'true'), ('++', '--'), (' = 0;', ' = 1;')]


# Every place in the sources where one of them can be made; not in comments and texts
def places():
    for f in TESTS:
        lines = open(os.path.join(ROOT, f), encoding='utf-8').read().split('\n')
        for i, l in enumerate(lines):
            code = re.sub(r'//.*', '', l)
            code = re.sub(r'"(\\.|[^"\\])*"', lambda m: '~' * len(m[0]), code)
            if code.startswith('#') or not code.strip():
                continue
            for a, b in SWAPS:
                for m in re.finditer(re.escape(a), code):
                    yield f, i, m.start(), a, b


# Make one mistake in a copy, and run the tests until one notices
def attempt(p):
    f, i, at, a, b = p
    with tempfile.TemporaryDirectory() as d:
        for x in ('lib', 'src', 'tests'):
            shutil.copytree(os.path.join(ROOT, x), os.path.join(d, x))
        path = os.path.join(d, f)
        lines = open(path, encoding='utf-8').read().split('\n')
        old = lines[i]
        lines[i] = old[:at] + b + old[at + len(a):]
        open(path, 'w', encoding='utf-8').write('\n'.join(lines))
        for t in TESTS[f].split():
            r = subprocess.run([sys.executable, os.path.join(d, 'tests/run.py'), t], capture_output=True, text=True)
            if r.returncode:
                return p, t, 'does not compile' if ': error 3007' not in r.stdout and 'RESULT' not in r.stdout and 'too long' not in r.stdout else ''
    return p, None, old.strip() + '   ->   ' + lines[i].strip()


def main():
    n = int(sys.argv[1]) if len(sys.argv) > 1 else 20
    random.seed(int(sys.argv[2]) if len(sys.argv) > 2 else None)
    todo = random.sample(sorted(places()), n)
    noticed = 0
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
        for p, test, text in ex.map(attempt, todo):
            if test:
                noticed += 1
                print('noticed     %s:%d by %s %s' % (p[0], p[1] + 1, test, text), flush=True)
            else:
                print('NOT NOTICED %s:%d  %s' % (p[0], p[1] + 1, text), flush=True)
    print('%d of %d changes noticed' % (noticed, n))


if __name__ == '__main__':
    main()
