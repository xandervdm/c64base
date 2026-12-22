// verify.h - check a table on the fake drive without using the library: is it a valid file, and
// which records does it have? Records are compared with a list of what they should be.
#ifndef VERIFY_H
#define VERIFY_H

// The expected contents: for each record a number: standard record i has the value i;
// + CHANGED: its NAME is "CHANGED" instead; + GONE: marked as deleted
static const unsigned CHANGED = 0x4000, GONE = 0x8000;
static unsigned want[260];
static unsigned want_n;

static const char* wanted(unsigned w) {
    std_record(w & 0x3FFF);
    if (w & CHANGED) memcpy(std_rec + 6, "CHANGED   ", 10);
    if (w & GONE) std_rec[0] = '*';
    return std_rec;
}

// 0 = as wanted, else what is wrong (1 no file, 2 header, 3 length, 4 a record, 5 end mark,
// 6 never closed). 'bad_rec' is the first wrong record.
static unsigned bad_rec;
static byte verify(const char* name, char dev = 8) {
    FakeFile* f = fd_find(name, dev);
    if (!f) return 1;
    if (f->open_w) return 6;
    const char* d = f->data;
    unsigned n = *(const unsigned*)(d + 4);
    if (d[0] != 3 || d[6] || d[7] || *(const unsigned*)(d + 8) != 193 || *(const unsigned*)(d + 10) != STD_LEN) return 2;
    if (n != want_n) { bad_rec = n; return 2; }
    if (f->len != 193 + n * STD_LEN + 1) return 3;
    for (unsigned i = 0; i < n; i++)
        if (memcmp(d + 193 + i * STD_LEN, wanted(want[i]), STD_LEN)) { bad_rec = i; return 4; }
    return d[f->len - 1] == 0x1A ? 0 : 5;
}
// (not "!fd_find(...)": this Oscar64 can compile a test of a pointer against null wrongly)
__noinline static bool exists(const char* name, char dev = 8) {
    FakeFile* f = fd_find(name, dev);
    if (f) return true;
    return false;
}
static void want_std(unsigned n) { want_n = n; for (unsigned i = 0; i < n; i++) want[i] = i; }
#endif
