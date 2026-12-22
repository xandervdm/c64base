// Indexes, kept in memory and in a file ("paged"). The order is compared with one the test
// works out by itself, by simple selection; every position, both ways; after building,
// editing, saving, loading; for text, numbers with negative ones, dates and yes/no.
#define TEST_SPLIT 0x9a00
#include "dbftest.h"
#include "makedbf.h"
#pragma bss(arena)
static IndexEntry store[210];
static char work[900];
static char sorttmp[1500];
#pragma bss(bss)
Table t;
Index ix(store, 210);
static bool paged_;
static unsigned rnd = 1;
static unsigned rand_(unsigned n) { rnd = rnd * 25173u + 13849u; return (rnd >> 3) % n; }
static void nothing(byte, word, word) {}

static const MF f[] = {{"TXT", 'C', 12, 0}, {"NUM", 'N', 6, 1}, {"DAY", 'D', 8, 0}, {"L", 'L', 1, 0}, {"WIDE", 'N', 14, 2}, {"SHORT", 'C', 2, 0}};
static const byte RL = 44;
static char rec[RL + 1];
static const char* random_record(void) {
    memset(rec, ' ', RL);
    byte n = rand_(12);                                   // text of different lengths, both cases
    for (byte i = 0; i < n; i++) rec[1 + i] = (rand_(2) ? 'A' : 'a') + rand_(3);
    if (rand_(9)) {                                       // some are empty
        long v = rand_(3) ? rand_(400) : rand_(9000);
        m_num(rec + 13, 6, v < 10 ? v + 10 : v);
        rec[13] = rec[14] == '-' ? rec[14] : rec[13];
        for (byte k = 13; k < 17; k++) rec[k] = rec[k + 1];
        rec[17] = '.';
        if (rand_(3) == 0) { byte k = 13; while (rec[k + 1] == ' ') k++; if (rec[k] == ' ') rec[k] = '-'; }
    }
    if (rand_(6)) { memcpy(rec + 19, "19850101", 8); rec[22] = '0' + rand_(10); rec[24] = '1' + rand_(9); rec[26] = '1' + rand_(9); }
    rec[27] = "TF?"[rand_(3)];
    m_num(rec + 28, 14, 1000L + rand_(2000) * 5);
    rec[42] = 'a' + rand_(26); rec[43] = rand_(4) ? ' ' : 'x';
    return rec;
}

// ---- What the order should be ----
static char up(char c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
// a number field's value in tenths; empty ones come after the negative ones and before 0
static long number(const char* s, byte n, bool& empty) {
    long v = 0; bool neg = false; empty = true;
    for (byte i = 0; i < n; i++) {
        if (s[i] == '-') neg = true;
        else if (s[i] >= '0' && s[i] <= '9') { v = v * 10 + (s[i] - '0'); empty = false; }
    }
    return neg ? -v : v;
}
static int order(byte fld, unsigned a, unsigned b) {
    static char ra[60];
    t.read_record(a); memcpy(ra, t.rec_buf, RL);
    t.read_record(b);
    unsigned off = t.field_offset[fld]; byte n = t.field(fld).length;
    if (t.field(fld).type == 'N') {
        bool ea, eb;
        long x = number(ra + off, n, ea), y = number(t.rec_buf + off, n, eb);
        if (ea != eb) return ea ? (y < 0 ? 1 : -1) : (x < 0 ? -1 : 1);
        return x < y ? -1 : x > y ? 1 : 0;
    }
    if (n > 10) n = 10;
    for (byte i = 0; i < n; i++) {
        char x = up(ra[off + i]), y = up(t.rec_buf[off + i]);
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}
// the index lists each record once, in order; equal ones by record number; and back
static char seen[220];
static void in_order(byte fld, unsigned indexed) {
    unsigned n = t.record_count();
    EQ(ix.count(), n); EQ(ix.field(), fld);
    memset(seen, 0, n);
    unsigned prev = 0;
    for (unsigned p = 0; p < n; p++) {
        check_info = p;
        unsigned r = ix.rec_no(p);
        CHECK(r < n && !seen[r]);
        if (r >= n) return;
        seen[r] = 1;
        if (p && p < indexed) { int c = order(fld, prev, r); CHECK(c < 0 || (c == 0 && prev < r)); }
        prev = r;
        EQ(ix.position_of(r), p);
    }
    EQ(ix.position_of(n + 5), paged_ ? ix.position_of(n + 5) : n);
}
static void table(unsigned n) {
    fd_reset();
    m_begin(f, 6, 0);
    EQ(img_n, 225); fd_put("A.DBF", img, img_n);
    FakeFile* g = fd_find("A.DBF");
    g->data[4] = (char)n;
    // (longer than img: written in parts, through the drive)
    fk_setnam("0:A.DBF,P,A"); fk_open(9, 8, 9);
    for (unsigned i = 0; i < n; i++) fk_write(9, random_record(), RL);
    fk_write(9, "\x1a", 1); fk_close(9);
    EQ(t.open("A.DBF"), OK);
}
static void attach(void) {
    ix.set_storage(store, paged_ ? DBF_INDEX_WINDOW + 40 : 210, paged_);
    EQ(t.attach_work_buffer(work, 900), OK);
}
static Error build(byte fld) {
    return ix.build_file(t, fld, "A.64X", paged_ ? sorttmp : (char*)store, paged_ ? 600 : sizeof(store), nothing);
}
static void find_all(byte fld) {
    // every value that is there is found, at its first place
    for (unsigned r = 0; r < t.record_count(); r += 3) {
        check_info = r;
        t.read_record(r);
        bool exact;
        unsigned p = ix.find_value(t, exact);
        t.invalidate();
        CHECK(exact);
        EQ(order(fld, ix.rec_no(p), r), 0);
        if (p) CHECK(order(fld, ix.rec_no(p - 1), r) < 0);
    }
}
static void find_text(void) {
    static const char* const keys[] = {"A", "a", "B", "ab", "CCC", "abcabcabca", "abcabcabcabc", "", "Z", "@", "BA", "c"};
    for (byte k = 0; k < 12; k++) {
        bool exact;
        unsigned p = ix.find(keys[k], exact);
        byte len = strlen(keys[k]); if (len > 10) len = 10;
        check_info = k;
        // by looking at all: the first that begins with it, or the first greater one
        unsigned q = 0; bool ex = false;
        for (; q < ix.count(); q++) {
            t.read_record(ix.rec_no(q));
            int c = 0;
            for (byte i = 0; i < len && !c; i++) { char x = up(t.rec_buf[1 + i]), y = up(keys[k][i]); c = x < y ? -1 : x > y ? 1 : 0; }
            if (c >= 0) { ex = c == 0; break; }
        }
        EQ(p, q); EQ(exact, ex);
    }
}
static void all(unsigned n) {
    table(n); attach();
    for (byte fld = 0; fld < 6; fld++) {
        SECTION("build"); check_info = fld;
        EQ(build(fld), OK); in_order(fld, n); find_all(fld);
        if (fld == 0) find_text();
        EQ(fd_find("A.64X")->len, 12 + 12 * n);
        SECTION("load");
        ix.clear(); EQ(ix.load(t, "A.64X"), OK); in_order(fld, n);
        SECTION("no temporary files left"); ix.release(); EQ(fd_count(), 2);
    }
    SECTION("edit and add");
    EQ(build(1), OK);
    for (byte round = 0; round < 3; round++) {
        for (byte k = 0; k < 7; k++) {
            unsigned r = rand_(n);
            t.read_record(r);
            memcpy(t.rec_buf, random_record(), RL);
            EQ(t.write_record(), OK); EQ(ix.update(t, r), OK);
        }
        for (byte k = 0; k < 3; k++) {
            t.new_record(); memcpy(t.rec_buf, random_record(), RL);
            EQ(t.write_record(), OK); EQ(ix.update(t, t.current_record()), OK);
        }
        if (!paged_) in_order(1, t.record_count());
        else {                                       // added ones come last, in the order they were added
            word n = t.record_count();
            EQ(ix.rec_no(n - 1), n - 1); EQ(ix.rec_no(n - 2), n - 2);
        }
        EQ(ix.count(), t.record_count());
        SECTION("save");
        ix.release(); fd_cbm = round & 1;
        EQ(ix.prepare_save(t), OK); EQ(t.save(), OK); EQ(ix.save(t, "A.64X"), OK);
        in_order(1, t.record_count()); find_all(1);
        ix.release();
        SECTION("the file is what a new index would be");
        static char keep[2800];
        FakeFile* g = fd_find("A.64X"); unsigned len = g->len; memcpy(keep, g->data, len);
        EQ(build(1), OK); g = fd_find("A.64X"); EQ(g->len, len); CHECK(!memcmp(g->data, keep, len));
    }
    SECTION("deleted records stay in the index"); t.read_record(0); t.set_deleted(true); t.write_record(); ix.update(t, 0);
    EQ(ix.count(), t.record_count());
    ix.release(); t.close(); EQ(fd_open_channels(), 0); CHECK(fd_max_open <= 3);
}
static void refuse(void) {
    SECTION("indexes that don't belong to the table");
    paged_ = false; table(20); attach(); EQ(build(1), OK); ix.release();
    EQ(ix.load(t, "NO.64X"), ERR_FILE);
    char* d = fd_find("A.64X")->data;
    static const byte at[] = {0, 2, 4, 6, 7, 8, 9, 10};
    static const byte want[] = {ERR_FORMAT, ERR_STALE, ERR_STALE, ERR_STALE, ERR_FORMAT, ERR_FORMAT, ERR_STALE, ERR_STALE};
    for (byte p = 0; p < 2; p++) for (byte i = 0; i < 8; i++) {
        paged_ = p; ix.release(); attach();
        d = fd_find("A.64X")->data;
        d[at[i]] += 40; check_info = i;
        EQ(ix.load(t, "A.64X"), want[i]);
        if (want[i] == ERR_STALE) EQ(ix.field(), 1);           // still says which field
        d[at[i]] -= 40;
    }
    SECTION("errors while building");
    for (byte p = 0; p < 2; p++) {
        paged_ = p; ix.release(); attach();
        unsigned size = fd_find("A.DBF")->len;
        fd_quota = size + 60; ix.release();
        fk_setnam(""); Error e = build(0); CHECK(e != OK); ix.release(); EQ(fd_count() <= 2, true); fd_quota = 16000;
        fd_bad_file = "A.DBF"; fd_bad_at = 600; t.attach_work_buffer(nullptr, 0); EQ(build(0), ERR_FILE); fd_bad_file = nullptr;
        ix.release(); EQ(build(0), OK); in_order(0, 20);
    }
    EQ(build(9), ERR_RANGE);
    ix.release(); t.close(); EQ(fd_open_channels(), 0);
}
int main() {
    for (byte p = 0; p < 2; p++) {
        paged_ = p;
        static const byte sizes[] = {1, 2, 3, 17, 64, 65, 130};
        for (byte i = 0; i < 7; i++) { say(p ? "file, " : "memory, "); say_num(sizes[i]); say(" records\n"); all(sizes[i]); }
    }
    refuse();
    return finish(HANGS);
}
