"""vice.py - run the real program in VICE and type on its keyboard, for tests/e2e/run.py.

VICE's "binary monitor" gives access to the memory of the running C64. Keys go straight into the
KERNAL's keyboard buffer; the screen is read back from the bitmap with the program's own font.
"""
import glob, os, re, shutil, socket, struct, subprocess, tempfile, time

# Keys that aren't characters, as we write them in the tests, and their PETSCII codes
TOKENS = {'RET': 0x0d, 'SRET': 0x8d, 'DOWN': 0x11, 'UP': 0x91, 'LEFT': 0x9d, 'RIGHT': 0x1d, 'HOME': 0x13, 'CLR': 0x93, 'DEL': 0x14,
          'STOP': 0x03, 'F1': 0x85, 'F2': 0x89, 'F3': 0x86, 'F4': 0x8a, 'F5': 0x87, 'F6': 0x8b, 'F7': 0x88, 'F8': 0x8c}


# The path of a program: $X64SC or $C1541, the newest VICE on a Mac, or the PATH
def find(tool):
    env = os.environ.get(tool.upper())
    for p in [env, *sorted(glob.glob('/Applications/vice-*/bin/' + tool), reverse=True), shutil.which(tool)]:
        if p and os.path.exists(p):
            return p


# 'Smith{RET}' -> the bytes the KERNAL has in its keyboard buffer when somebody types that
def petscii(text):
    out = bytearray()
    for t in re.findall(r'\{\w+\}|.', text, re.S):
        if len(t) > 1:
            out.append(TOKENS[t[1:-1]])
        elif 'a' <= t <= 'z':
            out.append(ord(t) - 32)
        elif 'A' <= t <= 'Z':
            out.append(ord(t) + 0x80)
        else:
            out.append(ord(t))
    return bytes(out)


# Each character's 8 dot rows -> the character. With that a bitmap can be read like text.
def read_font():
    s = open('lib/soft80/soft80_font.h').read()
    f = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]{2}', s[s.index('soft80_font['):])]
    glyphs = {}
    for c in [*range(32, 127), *range(127, 256), *range(1, 32)]:
        g = tuple((f[r * 128 + (c & 127)] >> (0 if c & 128 else 4)) & 15 for r in range(8))
        glyphs.setdefault(g, chr(c) if c < 127 else bytes([c]).decode('cp437'))
    return glyphs


# One running VICE. Its monitor talks over a network socket: we send a command with a number, and the
# answer has the same number. The C64 stands still while it answers, until go().
class Vice:
    def __init__(self, args):
        # let the system find a free port, so several tests can run at the same time
        with socket.socket() as s:
            s.bind(('127.0.0.1', 0))
            self.port = s.getsockname()[1]
        self.dir = tempfile.mkdtemp()
        cfg = os.path.join(self.dir, 'vicerc')            # not the user's own settings
        v = re.search(r'\d+\.\d+(\.\d+)?', subprocess.run([find('x64sc'), '-version'], capture_output=True, text=True).stdout)
        with open(cfg, 'w') as f:
            f.write('[Version]\nConfigVersion=%s\n\n[C64SC]\nSaveResourcesOnExit=0\nConfirmOnExit=0\n' % (v[0] if v else '3.10'))
        self.p = subprocess.Popen([find('x64sc'), '-config', cfg, '-sounddev', 'dummy', '-warp', '-autostartprgmode', '1',
                                   '-binarymonitor', '-binarymonitoraddress', 'ip4://127.0.0.1:%d' % self.port, *args],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL)
        self.glyphs = read_font()
        self.req = 0
        for _ in range(100):
            try:
                self.s = socket.create_connection(('127.0.0.1', self.port), 1)
                break
            except OSError:
                if self.p.poll() is not None:
                    raise RuntimeError('VICE stopped')
                time.sleep(0.1)
        else:
            raise RuntimeError('no connection with VICE')
        self.s.settimeout(20)
        # the names of the memory banks: 'ram' is what lies under the ROMs and the I/O chips
        b = self.cmd(0x82)
        n, at = struct.unpack('<H', b[:2])[0], 2
        self.banks = {}
        for _ in range(n):
            size, bank, ln = b[at], struct.unpack('<H', b[at + 1:at + 3])[0], b[at + 3]
            self.banks[b[at + 4:at + 4 + ln].decode()] = bank
            at += size + 1
        self.go()

    # Exactly n bytes from VICE
    def recv(self, n):
        d = b''
        while len(d) < n:
            x = self.s.recv(n - len(d))
            if not x:
                raise RuntimeError('VICE has gone')
            d += x
        return d

    # Send command c and wait for its answer; other messages that come in between are skipped
    def cmd(self, c, body=b''):
        self.req += 1
        self.s.sendall(struct.pack('<BBIIB', 2, 2, len(body), self.req, c) + body)
        while True:
            _, _, n, _, err, req = struct.unpack('<BBIBBI', self.recv(12))
            data = self.recv(n)
            if req == self.req:
                if err:
                    raise RuntimeError('VICE monitor error %d' % err)
                return data

    # Let the C64 run on
    def go(self):
        self.cmd(0xaa)

    # Read and write the C64's memory
    def peek(self, at, n=1, bank='cpu'):
        d = self.cmd(1, struct.pack('<BHHBH', 0, at, at + n - 1, 0, self.banks[bank]))[2:]
        self.go()
        return d

    def poke(self, at, data):
        self.cmd(2, struct.pack('<BHHBH', 0, at, at + len(data) - 1, 0, self.banks['cpu']) + data)
        self.go()

    # Look again and again until what() is true. False if that takes more than 'limit' seconds.
    def wait(self, what, limit=90):
        t = time.time()
        while time.time() - t < limit:
            if what():
                return True
            time.sleep(0.03)
        return False

    def type(self, text, limit=120):
        """Type, and wait until the program asks for the next key"""
        keys = petscii(text) + b'\x01'                   # 01: the program ignores it, but reads it
        for i in range(0, len(keys), 8):
            part = keys[i:i + 8]
            self.poke(0x277, part)
            self.poke(0xC6, bytes([len(part)]))
            if not self.wait(lambda: self.peek(0xC6)[0] == 0, limit):
                raise RuntimeError('the program does not read the keyboard after %r\n%s' % (text, self.text()))

    # The 25 lines on the 80 column screen, read back from the bitmap
    def screen(self):
        # (two characters to a cell of 8 bytes: see lib/soft80/soft80.cpp)
        d = self.peek(0xE000, 8000, 'ram')
        rows = []
        for r in range(25):
            s = ''
            for c in range(80):
                cell = d[r * 320 + (c >> 1) * 8:][:8]
                s += self.glyphs.get(tuple((b & 15) if c & 1 else b >> 4 for b in cell), '\ufffd')
            rows.append(s)
        return rows

    def text(self):
        return '\n'.join('|' + r + '|' for r in self.screen())

    def message(self):
        return self.screen()[23].strip()

    def close(self):
        """Stop VICE; it writes the disk images now"""
        try:
            self.cmd(0xbb)
        except (RuntimeError, OSError):
            pass
        try:
            self.p.wait(10)
        except subprocess.TimeoutExpired:
            self.p.kill()
        shutil.rmtree(self.dir, ignore_errors=True)
