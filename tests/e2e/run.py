#!/usr/bin/env python3
"""run.py - test the finished program in VICE: type on its keyboard, look at its screen, and check
the files it wrote with Python.

    python3 tests/e2e/run.py [-v] [name ...]       names: see the functions called test_ below

Needs a fresh build, and VICE (x64sc and c1541 in /Applications/vice-*, the PATH, or $X64SC and
$C1541). It works on copies in a temporary folder and with its own VICE settings.
"""
import os, re, shutil, sys, tempfile, time, traceback
os.chdir(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
sys.path.insert(0, 'tests/e2e')
from vice import Vice, find
from disk import Image, Folder, Table, make_table, c1541

PARTS = ['c64base', 'cbfile', 'cbsearch', 'cbstruct', 'cbcmd', 'cbfont', 'cbform']
FAST = ['+drive8truedrive', '-trapdevice8']
FIELDS = [('NAME', 'C', 12, 0), ('CITY', 'C', 10, 0), ('AMT', 'N', 8, 2), ('DAY', 'D', 8, 0), ('OK', 'L', 1, 0)]
CITIES = ['Auckland', 'Taupo', 'Napier', 'Nelson', 'Timaru']


def people(n):
    return [[('Person %03d' if n < 1000 else 'Pers %05d') % (n - i), CITIES[i % 5], '%.2f' % (i * 1.25 - 5), '19%02d%02d%02d' % (60 + i % 40, 1 + i % 12, 1 + i % 28), 'TF'[i % 2]] for i in range(n)]


class Run:
    """The program with table people.dbf in a drive of some kind"""
    def __init__(self, kind='d64', rows=20, extra={}, spoil=None, leave=None):
        self.dir = tempfile.mkdtemp()
        self.rows = people(rows)
        files = {'people.dbf': make_table(FIELDS, self.rows), 'c64base.cfg': b'8:PEOPLE.DBF\rDMY\r', **extra}
        if kind == 'folder':
            self.at = os.path.join(self.dir, 'drive')
            os.mkdir(self.at)
            for p in PARTS:
                shutil.copy('build/%s.prg' % p, self.at)
            for n, d in files.items():
                open(os.path.join(self.at, n), 'wb').write(d)
            args = ['-drive8type', '0', '-busdevice8', '-devicebackend8', '1', '-trapdevice8', '-fs8', self.at, '-autostart', self.at + '/c64base.prg']
        else:
            image = 'd81' if kind == 'd81' else 'd64'
            self.at = os.path.join(self.dir, 'test.' + image)
            cmd = ['-format', 'test,01', image, self.at]
            for p in PARTS:
                cmd += ['-write', 'build/%s.prg' % p, p]
            for n, d in files.items():
                f = os.path.join(self.dir, n)
                open(f, 'wb').write(d)
                cmd += ['-write', f, n + (',s' if n.endswith(('.cfg', '.fmt')) else '')]
            c1541(find('c1541'), self.at, *cmd)
            if leave is not None:                         # fill the disk, except this many blocks
                free = int(re.search(r'(\d+) blocks free', c1541(find('c1541'), self.at, '-dir'))[1])
                f = os.path.join(self.dir, 'filler')
                open(f, 'wb').write(bytes(254 * (free - leave)))
                c1541(find('c1541'), self.at, '-write', f, 'filler')
            if spoil:
                spoil(self.at)
            args = ['-drive8type', '1581' if image == 'd81' else '1541', *(['-drive8truedrive'] if kind == '1541' else FAST), '-8', self.at, '-autostart', self.at]
        self.v = Vice(args)
        self.type, self.screen, self.message = self.v.type, self.v.screen, self.v.message
        if not self.v.wait(lambda: 'F8' in self.screen()[24], 240):
            raise RuntimeError('the program did not start\n' + self.v.text())
        self.type('')

    def shows(self, text):
        assert self.v.wait(lambda: any(text in r for r in self.screen()), 10), 'not on the screen: %r\n%s' % (text, self.v.text())

    def says(self, text):
        assert self.v.wait(lambda: text in self.message(), 10), 'the message should be %r\n%s' % (text, self.v.text())

    def __enter__(self):
        return self

    def files(self):
        """Stop, and give all the files"""
        self.v.close()
        self.at_end = (Folder if os.path.isdir(self.at) else Image)(self.at).files()
        return self.at_end

    def __exit__(self, *_):
        if self.v.p.poll() is None:
            self.v.close()
        shutil.rmtree(self.dir, ignore_errors=True)


def day_in_the_life(kind):
    """Change, add, delete, save, pack, change the fields: the same on every kind of drive"""
    with Run(kind) as r:
        r.shows('Person 001'); r.shows('Order NAME')
        r.type('{RET}{CLR}Zorro{RET}{CLR}Wellington{SRET}'); r.shows('Zorro')
        r.type('{F2}Aaron{RET}Taupo{RET}12.5{RET}29/02/2000{RET}t{RET}{SRET}')
        r.type('{HOME}'); r.shows('Aaron')
        r.type('{DOWN}{F4}{F6}{RET}'); r.says('Saved, 21 records')
        r.type('{F8}Py'); r.says('Packed and saved, 20 records')
        r.type('{F8}M{DOWN}{RET}{CLR}town{RET}{RET}15{RET}{F6}y'); r.shows('TOWN')
        r.type('{F1}zor{RET}'); r.shows('Wellington')
        f = r.files()
        t = Table(f['people.dbf'])
        assert t.fields == [FIELDS[0], ('TOWN', 'C', 15, 0), *FIELDS[2:]], t.fields
        want = [list(x) for x in r.rows]
        want[19][:2] = ['Zorro', 'Wellington']                 # it was the first in the order of names
        want.append(['Aaron', 'Taupo', '12.50', '20000229', 'T'])
        want.remove(next(x for x in want if x[0] == 'Person 002'))
        assert t.rows == want, t.rows
        assert 'people.64x' in f and not any('tmp' in n for n in f), sorted(f)


def test_d64(): day_in_the_life('d64')
def test_d81(): day_in_the_life('d81')
def test_folder(): day_in_the_life('folder')
def test_1541(): day_in_the_life('1541')


def test_every_part():
    """Every overlay once, on the real screen"""
    with Run() as r:
        r.type('{F3}'); r.shows('Page 1 of')
        r.type('{F3}{F7}'); r.shows('Search')
        r.type('{DOWN}Taupo{SRET}'); r.says('4 ')
        r.type('{F8}X{CLR}taupo{RET}')
        r.type('{STOP}.'); r.type('? 2+3*4{RET}'); r.shows('14')
        r.type('LIST FOR AMT > 15{RET}'); r.shows('Person 003'); r.type('COUNT FOR OK{RET}'); r.shows('10')
        r.type('{STOP}'); r.shows('Order NAME')
        r.type('{F8}F{F6}{STOP}'); r.type('{F8}I{DOWN}{DOWN}{RET}'); r.shows('Order AMT')
        r.type('{F8}Nplants{RET}{RET}kind{RET}{RET}{RET}{RET}{F6}'); r.shows('KIND')
        r.type('{F2}fern{SRET}{F6}{RET}'); r.shows('fern')
        r.type('{F8}O'); r.shows('people'); r.type('{STOP}')
        f = r.files()
        assert Table(f['people.dbf']).rows == r.rows
        want = ['"%s","%s",%s,%s-%s-%s,%s' % (*x[:3], x[3][:4], x[3][4:6], x[3][6:], 'TRUE' if x[4] == 'T' else 'FALSE') for x in r.rows if x[1] == 'Taupo'][::-1]
        assert f['taupo'].decode('utf-8-sig').split('\r\n') == ['NAME,CITY,AMT,DAY,OK', *want, ''], f['taupo']
        assert Table(f['plants.dbf']).rows == [['fern']], Table(f['plants.dbf']).rows
        assert f['people.fmt'].count(b' GET ') == 5
        assert f['c64base.cfg'] == b'8:PLANTS.DBF\rDMY\r', f['c64base.cfg']


def test_remembers():
    """The table and its index field after starting again"""
    with Run('folder') as r:
        r.type('{F8}I{DOWN}{DOWN}{RET}{F8}D')
        r.v.close()
        r.v = Vice(['-drive8type', '0', '-busdevice8', '-devicebackend8', '1', '-trapdevice8', '-fs8', r.at, '-autostart', r.at + '/c64base.prg'])
        assert r.v.wait(lambda: 'F8' in r.v.screen()[24]), r.v.text()
        r.v.type('')
        s = r.v.text()
        assert 'Order AMT' in s and '-5.00' in s, s
        assert r.files()['c64base.cfg'] == b'8:PEOPLE.DBF\rMDY\r'


def test_quit():
    with Run('folder') as r:
        r.type('{RET}{CLR}Changed{SRET}')
        r.v.poke(0x277, b'\x03'); r.v.poke(0xC6, b'\x01')
        assert r.v.wait(lambda: 'Y/N' in r.message()), r.v.text()
        r.v.poke(0x277, b'Y'); r.v.poke(0xC6, b'\x01')
        assert r.v.wait(lambda: b'\x12\x05\x01\x04\x19' in r.v.peek(0x400, 1000, 'ram')), 'no READY.'
        assert Table(r.files()['people.dbf']).rows[19][0] == 'Changed'


def test_large():
    """More records than fit in memory: the index stays on the disk"""
    with Run('d81', 3000) as r:
        r.shows('Order natural'); r.type('{F5}{HOME}'); r.shows('Pers 00001'); r.type('{F1}Pers 00777{RET}'); r.says('Found'); r.shows('Pers 00777')
        r.type('{RET}{CLR}Someone{SRET}{F6}{RET}'); r.type('{F1}someone{RET}'); r.says('Found')
        t = Table(r.files()['people.dbf'])
        want = [list(x) for x in r.rows]
        want[3000 - 777][0] = 'Someone'
        assert t.rows == want


def bad_block(name, n):
    """Make block n of a file unreadable"""
    def spoil(path):
        os.system('%s tools/test/badsector.py %s %s %s %d >/dev/null' % (sys.executable, path, path, name, n))
    return spoil


def bad_sector(kind):
    """A bad sector: saving, packing and changing the fields are refused, the disk stays as it was"""
    with Run(kind, 300, spoil=bad_block('people.dbf', 30)) as r:
        for keys in ('{CLR}{RET}{CLR}Zz{SRET}{F6}{RET}', '{F8}Py', '{F8}Mn{RET}{CLR}who{RET}{RET}{RET}{F6}y{RET}'):
            r.type(keys)
        t = Table(r.files()['people.dbf'])
        assert t.fields == FIELDS and [x[1:] for x in t.rows] == [x[1:] for x in r.rows], 'the table was damaged'


def test_bad_sector(): bad_sector('d64')
def test_bad_sector_1541(): bad_sector('1541')


def test_disk_full():
    with Run('d64', 100, leave=8) as r:
        r.type('{RET}{CLR}Changed{SRET}{F6}{RET}'); r.type('{F8}M{F1}extra{RET}{RET}100{RET}{F6}y{RET}')
        f = r.files()
        t = Table(f['people.dbf'])
        assert t.fields == FIELDS and [x[1:] for x in t.rows] == [x[1:] for x in r.rows], (t.fields, sorted(f))


def main():
    if not find('x64sc') or not find('c1541'):
        print('VICE not found: the tests with the finished program are skipped')
        return 0
    tests = {k[5:]: v for k, v in globals().items() if k.startswith('test_')}
    names = [a for a in sys.argv[1:] if a != '-v'] or list(tests)
    bad = []
    for n in names:
        t0 = time.time()
        try:
            tests[n]()
            print('ok   %-16s %6.1f s' % (n, time.time() - t0), flush=True)
        except Exception as e:
            bad.append(n)
            print('FAIL %-16s %6.1f s\n     %s' % (n, time.time() - t0, str(e).replace('\n', '\n     ')), flush=True)
            if '-v' in sys.argv:
                traceback.print_exc()
    print('%d program tests, %s' % (len(names), 'all passed' if not bad else 'FAILED: ' + ', '.join(bad)))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
