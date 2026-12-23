// fakedrive.cpp - two disk drives in memory (numbers 8 and 9), for the unit tests.
//
// They understand what the program uses: files for reading, writing and appending, the
// status and command channel (S, R, P), and with fd_cbm the block commands U1, U2 and B-P
// on a made-up disk: file number i is on track i + 1, its blocks are the sectors 0, 1, 2 ...
// Each block is made from the file when it is read and put back when it is written, so
// the tests can look at the files afterwards.
//
// Faults on demand: full, write protected, unreadable from some place on, or switched off
// after any number of operations.

// WHY A MADE-UP DRIVE. A test on a real or emulated drive takes seconds, and can't switch the drive
// off in the middle of the 37th operation. This one does that thousands of times a minute. The
// price: it is only as right as we know drives to be, so tests/e2e checks with the real thing.
#include "fakeio.h"
#include <string.h>
#include <stdlib.h>

// The status after the last access of each file, like krnio_pstatus in Oscar64's library
fkerr fk_pstatus[16];

// What the tests can set and look at; see fakeio.h
bool fd_can_p, fd_cbm, fd_protected, fd_dead, fd_bad_quiet, fd_link_broken;
unsigned fd_quota, fd_bad_at;
long fd_ops, fd_die_at;
const char* fd_bad_file;
char fd_max_open;

// The files. Their contents lie one after another in 'arena', and 'used' is where the last one
// ends.
static const char MAXF = 16;
static FakeFile files[MAXF];

#ifndef FD_ARENA
#define FD_ARENA 16000
#endif
#pragma section(arena, 0, , , bss)
#pragma bss(arena)
static char arena[FD_ARENA];
#pragma bss(bss)
static unsigned used;

// What the drive and the KERNAL know about an open file
struct Chan {
    bool open;
    char dev, sa;
    FakeFile* f;             // null: command channel or block buffer
    bool writing;
    unsigned pos;
    bool ended;              // gave its last byte, or an error: the drive has closed it
};
// How often the program asked for more after the end, and how many files may be open
unsigned fd_hangs;
char fd_channels = 15;
bool fd_printer;
char fd_paper[FD_PAPER];
unsigned fd_paper_n;
char fd_more_files;
static Chan chans[16];
// nam: the name set last; in_ch: the file being read; io_status: how the last byte went;
// bp: place in the block buffer
static const char* nam;
static char in_ch;
static fkerr io_status;
static char status[2][40];       // per drive
static char stat_pos[2];
static char block[256];          // the block buffer ("#")
static unsigned bp;

// The message that reading the command channel will give
static void set_status(char dev, const char* s) {
    strcpy(status[dev - 8], s);
    stat_pos[dev - 8] = 0;
}

// Count an operation; false if the drive is off
static bool alive(void) {
    if (fd_ops == fd_die_at) fd_dead = true;
    fd_ops++;
    return !fd_dead;
}

// Two empty drives that work
void fd_reset(void) {
    for (char i = 0; i < MAXF; i++) files[i].name[0] = 0;
    for (char i = 0; i < 16; i++) { chans[i].open = false; fk_pstatus[i] = KRNIO_OK; }
    used = 0;
    fd_can_p = fd_cbm = fd_protected = fd_dead = fd_bad_quiet = fd_link_broken = false;
    fd_quota = FD_ARENA;
    fd_ops = 0;
    fd_die_at = -1;
    fd_bad_file = nullptr;
    fd_max_open = 0;
    fd_printer = false;
    fd_paper_n = 0;
    fd_more_files = 0;
    set_status(8, "00, OK,00,00");
    set_status(9, "00, OK,00,00");
    io_status = KRNIO_OK;
}

// Switched off and on again: what was on the disks is still there, everything else is forgotten
void fd_power_cycle(void) {
    for (char i = 0; i < 16; i++) { chans[i].open = false; fk_pstatus[i] = KRNIO_OK; }
    fd_dead = fd_protected = fd_bad_quiet = false;
    fd_die_at = -1;
    fd_quota = FD_ARENA;
    fd_bad_file = nullptr;
    set_status(8, "00, OK,00,00");
    set_status(9, "00, OK,00,00");
}

FakeFile* fd_find(const char* name, char dev) {
    for (char i = 0; i < MAXF; i++)
        if (files[i].name[0] && files[i].dev == dev && !strcmp(files[i].name, name)) return files + i;
    return nullptr;
}

// Delete a file, and close the gap it leaves in the arena
static void drop(FakeFile* f) {
    char* end = f->data + f->len;
    memmove(f->data, end, arena + used - end);
    for (char i = 0; i < MAXF; i++)
        if (files[i].name[0] && files[i].data > f->data) files[i].data -= f->len;
    used -= f->len;
    f->name[0] = 0;
}

// A new, empty file, at the end of the arena
static FakeFile* make(const char* name, char dev, char type) {
    for (char i = 0; i < MAXF; i++)
        if (!files[i].name[0]) {
            FakeFile* f = files + i;
            strcpy(f->name, name);
            f->dev = dev;
            f->type = type;
            f->open_w = false;
            f->data = arena + used;
            f->len = 0;
            return f;
        }
    return nullptr;
}

// Make f the last file in the arena, so that it can grow
static void to_end(FakeFile* f) {
    char* t = f->data;
    unsigned n = f->len;
    if (t + n == arena + used) return;
    // rotate [t, end) left by n, a byte at a time: files are small
    unsigned rest = arena + used - (t + n);
    for (unsigned k = 0; k < n; k++) {
        char c = t[0];
        memmove(t, t + 1, n + rest - 1);
        t[n + rest - 1] = c;
    }
    for (char i = 0; i < MAXF; i++)
        if (files[i].name[0] && files[i].data > t) files[i].data -= n;
    f->data = t + rest;
}

// Add n bytes to the last file. False if the disk is full.
static bool grow(FakeFile* f, const char* d, unsigned n) {
    if (used + n > fd_quota || used + n > FD_ARENA) return false;
    memcpy(f->data + f->len, d, n);
    f->len += n;
    used += n;
    return true;
}

// For the tests: put a file on drive 8
FakeFile* fd_put(const char* name, const char* data, unsigned len, char type) {
    FakeFile* f = fd_find(name);
    if (f) drop(f);
    f = make(name, 8, type);
    if (!f || !grow(f, data, len)) return nullptr;
    return f;
}

char fd_count(void) {
    char n = 0;
    for (char i = 0; i < MAXF; i++) if (files[i].name[0]) n++;
    return n;
}

char fd_open_channels(void) {
    char n = 0;
    for (char i = 0; i < 16; i++) if (chans[i].open) n++;
    return n;
}

// ---- Blocks (fd_cbm) -----------------------------------------------------------

// Our made-up disk has file i on track i + 1. The real order doesn't matter to the library: it
// follows the links, wherever they lead.
static FakeFile* track_file(char t) {
    return t >= 1 && t <= MAXF && files[t - 1].name[0] ? files + t - 1 : nullptr;
}

static char dir_blocks[MAXF];     // the block counts in the directory

// Make block t/s from the files: the directory on track 18, or 254 bytes of a file behind a link
static bool load_block(char t, char s) {
    memset(block, 0, 256);
    if (t == 18 && s == 0) { block[0] = 18; block[1] = 1; block[2] = 'A'; return true; }
    if (t == 18 && (s == 1 || s == 2)) {
        block[0] = s == 1 ? 18 : 0;
        block[1] = s == 1 ? 2 : 255;
        for (char e = 0; e < 8; e++) {
            char i = (s - 1) * 8 + e;
            if (!files[i].name[0]) continue;
            char* b = block + e * 32;
            b[2] = (files[i].type == 'S' ? 1 : 2) | (files[i].open_w ? 0 : 0x80);
            b[3] = i + 1;
            b[4] = 0;
            memset(b + 5, 0xA0, 16);
            memcpy(b + 5, files[i].name, strlen(files[i].name));
            b[30] = dir_blocks[i];
        }
        return true;
    }
    FakeFile* f = track_file(t);
    if (!f || (unsigned)s * 254 >= f->len) return false;
    unsigned off = (unsigned)s * 254, n = f->len - off;
    if (n > 254) { block[0] = t; block[1] = s + 1; n = 254; }
    else { block[0] = 0; block[1] = (char)(n + 1); }
    memcpy(block + 2, f->data + off, n);
    return true;
}

// The other way round. A link must never be changed: on a real disk that would cut a file in two.
static bool store_block(char t, char s) {
    if (t == 18) {
        if (s < 1 || s > 2) return false;
        for (char e = 0; e < 8; e++) dir_blocks[(s - 1) * 8 + e] = block[e * 32 + 30];
        return true;
    }
    FakeFile* f = track_file(t);
    if (!f || (unsigned)s * 254 >= f->len) return false;
    unsigned off = (unsigned)s * 254, n = f->len - off;
    char l0 = 0, l1 = (char)(n + 1);
    if (n > 254) { l0 = t; l1 = s + 1; n = 254; }
    if (block[0] != l0 || block[1] != l1) fd_link_broken = true;
    memcpy(f->data + off, block + 2, n);
    return true;
}

// ---- Commands ----------------------------------------------------------------------

// Does the name fit "DBFIX*"?
static bool match(const char* pat, const char* name) {
    while (*pat && *pat != '*') { if (*pat != *name) return false; pat++; name++; }
    return *pat == '*' || !*name;
}

static char cmd[64];
static char nums[4];

// The numbers in "U1:4 0 18 1" and "B-P:4 20", into nums[]
// (Written this way because a function that returned them one by one, reading on through
// a pointer, made this version of Oscar64 stop with an assertion.)
__noinline static void numbers(void) {
    char k = 0;
    for (char i = 0; i < 4; i++) nums[i] = 0;
    for (char i = 4; cmd[i]; i++) {
        char c = cmd[i];
        if (c == ' ') k++;
        else if (k < 4) nums[k] = nums[k] * 10 + (c - '0');
    }
}

// "P": go to a place in an open file, as an SD2IEC can
__noinline static void cmd_position(char dev) {
    for (char i = 0; i < 16; i++)
        if (fd_can_p && chans[i].open && chans[i].dev == dev && chans[i].sa == cmd[1] && chans[i].f) {
            chans[i].pos = *(unsigned*)(cmd + 2);
            chans[i].ended = false;
            set_status(dev, "00, OK,00,00");
            return;
        }
    set_status(dev, "30,SYNTAX ERROR,00,00");
}

// U1 read a block, U2 write it, B-P go to a place in the buffer
__noinline static void cmd_block(char dev) {
    if (!fd_cbm) { set_status(dev, "31,SYNTAX ERROR,00,00"); return; }
    if (cmd[0] == 'U') for (char i = 63; i > 3; i--) cmd[i] = cmd[i - 1];    // as long as "B-P:"
    numbers();
    if (cmd[0] == 'B') { bp = nums[1]; set_status(dev, "00, OK,00,00"); return; }
    char t = nums[2], s = nums[3];
    if (cmd[1] == '2' && fd_protected) { set_status(dev, "26,WRITE PROTECT ON,18,00"); return; }
    bool ok;
    if (cmd[1] == '1') { ok = load_block(t, s); bp = 0; }
    else ok = store_block(t, s);
    set_status(dev, ok ? "00, OK,00,00" : "66,ILLEGAL TRACK OR SECTOR,00,00");
}

// Is the file open?
static bool is_busy(FakeFile* f) {
    for (char k = 0; k < 16; k++) if (chans[k].open && chans[k].f == f) return true;
    return false;
}

// S: delete files
__noinline static void cmd_scratch(char dev) {
    if (fd_protected) { set_status(dev, "26,WRITE PROTECT ON,18,00"); return; }
    for (char i = 0; i < MAXF; i++) {
        if (!files[i].name[0] || files[i].dev != dev || !match(cmd + 3, files[i].name)) continue;
        // a drive won't delete a file that is open
        if (is_busy(files + i)) { set_status(dev, "60,WRITE FILE OPEN,00,00"); return; }
        drop(files + i);
    }
    set_status(dev, "01, FILES SCRATCHED,01,00");
}

// R0:NEW=OLD
__noinline static void cmd_rename(char dev) {
    char* eq = strchr(cmd, '=');
    *eq = 0;
    FakeFile* f = fd_find(eq + 1, dev);
    if (fd_protected) set_status(dev, "26,WRITE PROTECT ON,18,00");
    else if (!f) set_status(dev, "62, FILE NOT FOUND,00,00");
    else if (fd_find(cmd + 3, dev)) set_status(dev, "63,FILE EXISTS,00,00");
    else { strcpy(f->name, cmd + 3); set_status(dev, "00, OK,00,00"); }
}

// What was written to the command channel
__noinline static void command(char dev, const char* c, int n) {
    if (n > 58) { set_status(dev, "32,SYNTAX ERROR,00,00"); return; }
    memcpy(cmd, c, n);
    cmd[n] = 0;
    char k = cmd[0];
    if (k == 'P') cmd_position(dev);
    else if (k == 'U' || k == 'B') cmd_block(dev);
    else if (k == 'S') cmd_scratch(dev);
    else if (k == 'R') cmd_rename(dev);
    else set_status(dev, "31,SYNTAX ERROR,00,00");
}

#ifndef FD_DIR
#define FD_DIR 700
#endif
// The directory, which a drive sends as if it were a BASIC program (sa 98 reads it)
static char dir_text[FD_DIR];
static unsigned dir_len;
static void d_ch(char c) { dir_text[dir_len++] = c; }
static void d_str(const char* s) { while (*s) d_ch(*s++); }
static void d_line(unsigned blocks) { d_ch(1); d_ch(1); d_ch((char)blocks); d_ch((char)(blocks >> 8)); }
__noinline static void directory(char dev) {
    dir_len = 0;
    d_ch(1); d_ch(4);
    d_line(0); d_ch(18); d_str("\"TEST DISK       \" 01 2A"); d_ch(0);
    for (char i = 0; i < MAXF; i++) {
        if (!files[i].name[0] || files[i].dev != dev) continue;
        d_line(files[i].len / 254 + 1);
        d_str("   \""); d_str(files[i].name); d_ch('"');
        for (char k = strlen(files[i].name); k < 16; k++) d_ch(' ');
        d_ch(files[i].open_w ? '*' : ' ');
        d_str(files[i].type == 'S' ? "SEQ" : "PRG"); d_ch(0);
    }
    for (char i = 0; i < fd_more_files; i++) {          // (only listed: more than we have room for)
        d_line(1); d_str("\"FILE"); d_ch('0' + i / 10); d_ch('0' + i % 10); d_str(".DBF\" PRG"); d_ch(0);
    }
    d_line(123); d_str("BLOCKS FREE."); d_ch(0);
    d_ch(0); d_ch(0);
}

// ---- The library's functions ----------------------------------------------------------

void fk_setnam(const char* name) { nam = name; }

// Like the KERNAL's OPEN: it says yes even when the drive has an error to report, and only the
// drive's status tells the truth. Programs that forget to ask are found out here.
bool fk_open(char fnum, char device, char channel) {
    fk_pstatus[fnum] = KRNIO_OK;
    Chan& c = chans[fnum];
    if (c.open) return false;                        // 2 FILE OPEN
    c.ended = false;
    if (device == 4 && fd_printer) { c.open = true; c.dev = 4; c.sa = channel; c.f = nullptr; io_status = KRNIO_OK; return true; }
    if ((device != 8 && device != 9) || !alive()) {
        io_status = KRNIO_NODEVICE;
        fk_pstatus[fnum] = KRNIO_NODEVICE;
        // the KERNAL opens the file all the same if there is no name to send
        if (nam[0]) return false;
        c.open = true; c.dev = 8; c.sa = channel; c.f = nullptr;
        return true;
    }
    io_status = KRNIO_OK;
    // a drive has one file per secondary address
    for (char i = 0; i < 16; i++)
        if (chans[i].open && chans[i].dev == device && chans[i].sa == channel && channel != 15) {
            set_status(device, "70,NO CHANNEL,00,00");
            c.open = true; c.dev = device; c.sa = 99; c.f = nullptr;
            return true;
        }
    c.open = true;
    c.dev = device;
    c.sa = channel;
    c.f = nullptr;
    c.pos = 0;
    c.writing = false;
    char n = 0;
    for (char i = 0; i < 16; i++) if (chans[i].open && chans[i].sa != 15) n++;
    if (channel == 15) return true;
    if (n > fd_channels) {
        set_status(device, "70,NO CHANNEL,00,00");
        c.sa = 99;
        return true;
    }
    if (n > fd_max_open) fd_max_open = n;
    if (nam[0] == '$') { directory(device); c.sa = 98; set_status(device, "00, OK,00,00"); return true; }
    if (nam[0] == '#') { set_status(device, "00, OK,00,00"); return true; }

    // [0:]name[,type[,mode]]
    static char nm[32];
    strcpy(nm, nam[0] == '0' && nam[1] == ':' ? nam + 2 : nam);
    char type = 'P', mode = 'R';
    char* k = strchr(nm, ',');
    if (k) {
        *k++ = 0;
        type = *k;
        k = strchr(k, ',');
        if (k) mode = k[1];
    }
    FakeFile* f = fd_find(nm, device);
    if (mode == 'W') {
        if (fd_protected) { set_status(device, "26,WRITE PROTECT ON,18,00"); return true; }
        if (f) { set_status(device, "63,FILE EXISTS,00,00"); return true; }
        if (used >= fd_quota) { set_status(device, "72,DISK FULL,00,00"); return true; }
        f = make(nm, device, type);
        if (!f) { set_status(device, "72,DISK FULL,00,00"); return true; }
        f->open_w = true;
        c.writing = true;
    } else {
        if (!f) { set_status(device, "62, FILE NOT FOUND,00,00"); return true; }
        if (f->open_w) { set_status(device, "60,WRITE FILE OPEN,00,00"); return true; }
        if (mode == 'A') {
            if (fd_protected) { set_status(device, "26,WRITE PROTECT ON,18,00"); return true; }
            to_end(f);
            c.writing = true;
        }
    }
    c.f = f;
    set_status(device, "00, OK,00,00");
    return true;
}

void fk_close(char fnum) {
    Chan& c = chans[fnum];
    if (!c.open) return;
    if (alive() && c.f && c.writing) c.f->open_w = false;
    c.open = false;
    if (in_ch == fnum) in_ch = 0;
}

fkerr fk_status(void) { return io_status; }

bool fk_chkin(char fnum) {
    if (!chans[fnum].open || !alive()) { io_status = KRNIO_NODEVICE; return false; }
    if (chans[fnum].ended) fd_hangs++;
    in_ch = fnum;
    io_status = KRNIO_OK;
    return true;
}

void fk_clrchn(void) { in_ch = 0; }

// One byte of whatever is open: status, directory, block buffer or file
static char read_byte(void) {
    Chan& c = chans[in_ch];
    if (fd_dead || !in_ch) { io_status = KRNIO_NODEVICE; return 13; }
    char d = c.dev - 8;
    if (c.sa == 15) {
        char ch = status[d][stat_pos[d]];
        if (!ch) {                                   // read to the end: cleared
            set_status(c.dev, "00, OK,00,00");
            io_status = KRNIO_EOF;
            return 13;
        }
        stat_pos[d]++;
        io_status = KRNIO_OK;
        return ch;
    }
    if (c.sa == 98) {
        char ch = c.pos < dir_len ? dir_text[c.pos++] : 0;
        *(char*)0x90 = c.pos >= dir_len ? 0x40 : 0;          // (read directly by the picker)
        io_status = c.pos >= dir_len ? KRNIO_EOF : KRNIO_OK;
        return ch;
    }
    if (!c.f) {
        if (c.sa != 4) { io_status = KRNIO_TIMEOUT; *(char*)0x90 = 0x80; return 13; }     // nothing open there
        char ch = block[bp & 255];
        bp++;
        io_status = bp >= 256 ? KRNIO_EOF : KRNIO_OK;
        return ch;
    }
    unsigned len = c.f->len;
    if (fd_bad_file && !strcmp(c.f->name, fd_bad_file) && c.pos >= fd_bad_at) {
        if (!fd_bad_quiet) set_status(c.dev, "23,READ ERROR,09,08");
        io_status = fd_bad_quiet ? KRNIO_EOF : KRNIO_TIMEOUT;
        return 13;
    }
    if (c.pos >= len) { io_status = KRNIO_TIMEOUT; return 13; }
    char ch = c.f->data[c.pos++];
    io_status = c.pos == len ? KRNIO_EOF : KRNIO_OK;
    return ch;
}

char fk_chrin(void) {
    char ch = read_byte();
    if (in_ch && chans[in_ch].f && io_status) chans[in_ch].ended = true;
    return ch;
}

// (as in Oscar64's library)
int fk_read(char fnum, char* data, int n) {
    if (fk_pstatus[fnum] == KRNIO_EOF) return 0;
    if (!fk_chkin(fnum)) return -1;
    int i = 0;
    while (i < n) {
        char ch = fk_chrin();
        fk_pstatus[fnum] = io_status;
        if (io_status && io_status != KRNIO_EOF) break;
        data[i++] = ch;
        if (io_status) break;
    }
    fk_clrchn();
    return i;
}

int fk_write(char fnum, const char* data, int n) {
    Chan& c = chans[fnum];
    if (!c.open) return -1;
    if (!alive()) { fk_pstatus[fnum] = io_status = KRNIO_NODEVICE; return -1; }
    io_status = KRNIO_OK;
    if (c.dev == 4) {
        for (int i = 0; i < n && fd_paper_n < sizeof(fd_paper) - 1; i++) fd_paper[fd_paper_n++] = data[i];
        fd_paper[fd_paper_n] = 0;
        return n;
    }
    if (c.sa == 15) { command(c.dev, data, n); return n; }
    if (!c.f) {
        if (c.sa != 4) { io_status = KRNIO_TIMEOUT; return 0; }
        for (int i = 0; i < n; i++) block[(bp++) & 255] = data[i];
        return n;
    }
    if (!c.writing) { io_status = KRNIO_TIMEOUT; return 0; }
    if (!grow(c.f, data, n)) set_status(c.dev, "72,DISK FULL,00,00");
    return n;
}
