"""disk.py - read what is on a .d64/.d81 image or in a folder, and .DBF/.64X files, with plain
Python: independent of the program's own code."""
import os, struct, subprocess


class Image:
    """Files by name (lower case) from a disk image"""
    def __init__(self, path):
        self.d = open(path, 'rb').read()
        self.big = len(self.d) >= 819200

    def block(self, t, s):
        if self.big:
            o = (t - 1) * 40 + s
        else:
            # a 1541 has more sectors on the outer, longer tracks
            spt = lambda t: 21 if t < 18 else 19 if t < 25 else 18 if t < 31 else 17
            o = sum(spt(i) for i in range(1, t)) + s
        return self.d[o * 256:o * 256 + 256]

    # Goes through the directory, 8 entries of 32 bytes in each block
    def files(self):
        out, seen = {}, set()
        t, s = (40, 3) if self.big else (18, 1)
        while t:
            assert (t, s) not in seen, 'the directory goes in circles'
            seen.add((t, s))
            b = self.block(t, s)
            for e in range(0, 256, 32):
                kind = b[e + 2]
                if kind:
                    name = b[e + 5:e + 21].rstrip(b'\xa0').decode('latin1').lower()
                    assert kind & 0x80, 'not closed: ' + name
                    out[name] = self.chain(b[e + 3], b[e + 4])
            t, s = b[0], b[1]
        return out

    # Follow a file's blocks: the first two bytes lead to the next one
    def chain(self, t, s):
        x, n = b'', 0
        while t:
            b = self.block(t, s)
            x += b[2:] if b[0] else b[2:b[1] + 1]
            t, s = b[0], b[1]
            n += 1
            assert n < 4000, 'a file goes in circles'
        return x


# The same for a folder on the PC
class Folder:
    def __init__(self, path):
        self.path = path

    def files(self):
        return {f.lower().removesuffix(',s').removesuffix(',p'): open(os.path.join(self.path, f), 'rb').read() for f in os.listdir(self.path)}


class Table:
    """A .DBF file. Everything about its form is checked while reading it."""
    def __init__(self, d):
        assert d[0] in (3, 0x83), 'version byte %02x' % d[0]
        self.date = tuple(d[1:4])
        self.n, head, size = struct.unpack('<IHH', d[4:12])
        self.fields, at = [], 32
        while d[at] != 13:
            self.fields.append((d[at:at + 11].split(b'\0')[0].decode(), chr(d[at + 11]), d[at + 16], d[at + 17]))
            at += 32
        assert head in (at + 1, at + 2), 'header length'
        assert size == 1 + sum(f[2] for f in self.fields), 'record length'
        assert len(d) in (head + self.n * size, head + self.n * size + 1), 'the file has %d bytes, should be %d' % (len(d), head + self.n * size + 1)
        if len(d) > head + self.n * size:
            assert d[-1] == 26, 'end of file mark'
        self.raw = [d[head + i * size:head + (i + 1) * size] for i in range(self.n)]
        self.rows, self.deleted = [], []
        for r in self.raw:
            assert r[:1] in b' *', 'garbage in a record: %r' % r
            row, at = [], 1
            for f in self.fields:
                row.append(r[at:at + f[2]].decode('cp437').strip())
                at += f[2]
            self.rows.append(row)
            self.deleted.append(r[:1] == b'*')


# A .DBF from Python lists, to test with
def make_table(fields, rows, date=(90, 1, 2)):
    size = 1 + sum(f[2] for f in fields)
    d = struct.pack('<B3BIHH20x', 3, *date, len(rows), 33 + 32 * len(fields), size)
    for name, kind, length, dec in fields:
        d += struct.pack('<11sc4xBB14x', name.encode(), kind.encode(), length, dec)
    d += b'\r'
    for row in rows:
        d += b' ' + b''.join((v.rjust(f[2]) if f[1] == 'N' else v.ljust(f[2])).encode('cp437') for v, f in zip(row, fields))
    return d + b'\x1a'


# Run VICE's c1541, which makes disk images and copies files onto them
def c1541(tool, image, *args):
    r = subprocess.run([tool, *(['-attach', image] if os.path.exists(image) else []), *args], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('c1541: ' + r.stdout + r.stderr)
    return r.stdout
