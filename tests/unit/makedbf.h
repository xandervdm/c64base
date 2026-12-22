// makedbf.h - build table files for the tests, byte by byte and not with the library.
#ifndef MAKEDBF_H
#define MAKEDBF_H
struct MF { const char* name; char type; byte len, dec; };
#pragma bss(arena)
#ifndef IMG_SIZE
#define IMG_SIZE 3000
#endif
static char img[IMG_SIZE];
#pragma bss(bss)
static unsigned img_n;

static void m_put(const void* p, unsigned n) { memcpy(img + img_n, p, n); img_n += n; }
static void m_begin(const MF* f, byte n, unsigned records) {
    static char h[32];
    memset(h, 0, 32);
    unsigned rb = 1;
    for (byte i = 0; i < n; i++) rb += f[i].len;
    h[0] = 3; h[1] = 126; h[2] = 12; h[3] = 22;
    h[4] = (char)records; h[5] = (char)(records >> 8);
    h[8] = 33 + 32 * n; h[9] = (33 + 32 * n) >> 8;
    h[10] = (char)rb; h[11] = (char)(rb >> 8);
    img_n = 0;
    m_put(h, 32);
    for (byte i = 0; i < n; i++) {
        memset(h, 0, 32);
        strcpy(h, f[i].name);
        h[11] = f[i].type; h[16] = f[i].len; h[17] = f[i].dec;
        m_put(h, 32);
    }
    m_put("\r", 1);
}
static void m_text(const char* s) { m_put(s, strlen(s)); }
static void m_end(const char* name) { m_put("\x1a", 1); fd_put(name, img, img_n); }

// The standard test table: ID N 5 (0, 1, 2 ...), NAME C 10 ("REC00000"), VAL N 8,2 (id * 3.5
// alternately negative), DAY D, OK L. 33 bytes per record.
static const MF std_f[] = {{"ID", 'N', 5, 0}, {"NAME", 'C', 10, 0}, {"VAL", 'N', 8, 2}, {"DAY", 'D', 8, 0}, {"OK", 'L', 1, 0}};
static const byte STD_LEN = 33;
static char std_rec[40];
static void m_num(char* d, byte w, long v) {         // right aligned
    bool neg = v < 0;
    if (neg) v = -v;
    memset(d, ' ', w);
    do { d[--w] = '0' + (byte)(v % 10); v /= 10; } while (v);
    if (neg) d[--w] = '-';
}
static const char* std_record(unsigned i) {
    char* r = std_rec;
    memset(r, ' ', STD_LEN);
    r[STD_LEN] = 0;
    m_num(r + 1, 5, i);
    memcpy(r + 6, "REC", 3);
    m_num(r + 9, 5, i);
    for (byte k = 9; k < 14; k++) if (r[k] == ' ') r[k] = '0';
    long c = (long)i * 350;                          // cents, at least 3 digits
    m_num(r + 17, 7, c < 100 ? c + 1000 : c);
    if (c < 100) r[20] = '0';
    // "  12345" -> "  123.45"
    r[16] = ' ';
    memcpy(r + 16, r + 17, 5);
    r[21] = '.';
    if (i & 1) { byte k = 16; while (r[k + 1] == ' ') k++; r[k] = '-'; }
    memcpy(r + 24, "20", 2);
    r[26] = '0' + i % 3; r[27] = '0' + i % 10; r[28] = '0'; r[29] = '1' + i % 9;
    r[30] = '1'; r[31] = '0' + i % 10;
    r[32] = i % 5 ? (i & 1 ? 'T' : 'F') : '?';
    return r;
}
static void std_table(const char* name, unsigned n) {
    m_begin(std_f, 5, n);
    for (unsigned i = 0; i < n; i++) m_put(std_record(i), STD_LEN);
    m_end(name);
}
#endif
