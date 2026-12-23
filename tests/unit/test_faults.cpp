// Whatever goes wrong while a table is written, the user's data must survive: the drive is
// switched off after each single operation, the disk fills up at each possible size, or a
// part of the file can't be read. Afterwards the disk is examined.
#include "dbftest.h"
#include "makedbf.h"
#include "verify.h"
static void silent(word, word) {}
Table t;
static char work[1200];
static byte drive;                // 0 plain files, 2 Commodore disk
static unsigned buf_size;

// What to do to the table
enum { J_SAVE, J_APPEND, J_PACK, J_OTHER, J_STRUCT, J_COUNT };
static byte job;
static const char* const job_name[] = {"save", "save with new records", "pack", "save to drive 9", "change structure"};

static const unsigned N = 16;
static unsigned before[N + 4], after[N + 4];
static unsigned before_n, after_n;
static FieldDesc nf[5];
static byte from[5];
static char newrec[60];

static void setup(void) {
    fd_reset();
    fd_cbm = drive == 2;
    std_table("A.DBF", N);
    t.open("A.DBF");
    t.attach_work_buffer(work, buf_size);
    before_n = after_n = N;
    for (unsigned i = 0; i < N; i++) before[i] = after[i] = i;
    if (job == J_STRUCT) {
        for (byte i = 0; i < 5; i++) { nf[i] = t.field(i); from[i] = i; }
        nf[1].length = 14;
        return;
    }
    for (unsigned i = 2; i < N; i += 7) {
        t.read_record(i); t.set_field_text(1, "CHANGED"); t.write_record();
        after[i] |= CHANGED;
    }
    if (job == J_APPEND || job == J_OTHER) for (byte k = 0; k < 3; k++) {
        t.new_record(); memcpy(t.rec_buf, std_record(after_n), STD_LEN); t.write_record();
        after[after_n] = after_n; after_n++;
    }
    if (job == J_PACK) {
        t.read_record(5); t.set_deleted(true); t.write_record();
        after_n--;
        for (unsigned i = 5; i < after_n; i++) after[i] = i + 1 | (after[i + 1] & CHANGED);
    }
}
static Error run(void) {
    word lost;
    if (job == J_STRUCT) return t.restructure(nf, from, 5, newrec, &lost, silent);
    return t.save(job == J_OTHER ? 9 : 0, job == J_PACK);
}
static bool is(const unsigned* w, unsigned n, const char* name, char dev = 8) {
    want_n = n;
    memcpy(want, w, n * 2);
    return verify(name, dev) == 0;
}
// The new structure: all there?
static bool is_wide(const char* name) {
    FakeFile* f = fd_find(name);
    bool there = f != nullptr;
    if (!there || f->open_w) return false;
    if (f->len != 193 + N * (STD_LEN + 4) + 1) return false;
    const char* d = f->data + 193;
    for (unsigned i = 0; i < N; i++) {
        const char* r = std_record(i);
        if (memcmp(d, r, 16) || memcmp(d + 16, "    ", 4) || memcmp(d + 20, r + 16, STD_LEN - 16)) return false;
        d += STD_LEN + 4;
    }
    return true;
}
// In place the file is changed bit by bit: every byte must be the old or the new one, and the
// header must fit
static bool in_between(void) {
    FakeFile* f = fd_find("A.DBF");
    bool there = f != nullptr;
    if (!there || f->open_w) return false;
    const char* d = f->data;
    unsigned n = *(const unsigned*)(d + 4);
    if (n != before_n && n != after_n) return false;
    if (f->len < 193 + n * STD_LEN) return false;
    static char a[40];
    for (unsigned i = 0; i < n; i++) {
        memcpy(a, wanted(after[i]), STD_LEN);
        const char* b = wanted(i < before_n ? before[i] : after[i]);
        const char* r = d + 193 + i * STD_LEN;
        for (byte k = 0; k < STD_LEN; k++) if (r[k] != a[k] && r[k] != b[k]) return false;
    }
    return true;
}
// Is all the user's data on the disk, one way or the other?
static bool safe(bool done_ok) {
    if (job == J_STRUCT) {
        if (done_ok) return is_wide("A.DBF");
        return is(before, before_n, "A.DBF") || is_wide("A.DBF") || (!exists("A.DBF") && is_wide("DBFSAVE.TMP"));
    }
    if (job == J_OTHER) {
        if (!is(before, before_n, "A.DBF", 8)) return false;
        return !done_ok || is(after, after_n, "A.DBF", 9);
    }
    if (done_ok) return is(after, after_n, "A.DBF");
    if (drive == 2 && job != J_PACK) return in_between();
    return is(before, before_n, "A.DBF") || is(after, after_n, "A.DBF") ||
           (!exists("A.DBF") && is(after, after_n, "DBFSAVE.TMP"));
}

static void plug(void) {
    SECTION("switched off");
    setup();
    long first = fd_ops;
    EQ(run(), OK);
    long ops = fd_ops - first;
    t.close();
    CHECK(safe(true));
    CHECK(ops > 10);
    for (long k = 0; k <= ops; k++) {
        setup();
        check_info = k;
        fd_die_at = fd_ops + k;
        bool ok = run() == OK;
        t.close();
        fd_power_cycle();
        CHECK(safe(ok));
        CHECK(!fd_link_broken);
        // and it can be used again
        if (exists("A.DBF")) {
            EQ(t.open("A.DBF"), OK);
            EQ(t.read_record(t.record_count() - 1), OK);
            t.close();
        }
        EQ(fd_open_channels(), 0);
    }
    say("  "); say(job_name[job]); say(": off at "); say_num(ops + 1); say(" places\n");
}
static void full(void) {
    SECTION("disk full");
    setup();
    unsigned size = 193 + N * STD_LEN + 1;
    for (unsigned q = size; q < size * 2 + 200; q += 5) {
        setup();
        check_info = q;
        fd_quota = q;
        Error e = run();
        bool ok = e == OK;
        CHECK(safe(ok));
        if (!ok) {
            CHECK(t.last_status()[0] == '7' && t.last_status()[1] == '2');
            // the changes must still be there, and saving works once there is room
            CHECK(t.is_open());
            if (t.is_open()) {
                CHECK(!exists("DBFSAVE.TMP"));
                CHECK(job == J_STRUCT || t.modified());
                fd_quota = 16000;
                if (job != J_STRUCT) { EQ(run(), OK); CHECK(safe(true)); }
            }
        }
        t.close();
        EQ(fd_open_channels(), 0);
    }
}
static void protect(void) {
    SECTION("write protected");
    setup();
    fd_protected = true;
    CHECK(run() != OK || job == J_OTHER);
    CHECK(is(before, before_n, "A.DBF"));
    CHECK(t.is_open()); 
    fd_protected = false;
    EQ(run(), OK);
    CHECK(safe(true));
    t.close(); EQ(fd_open_channels(), 0);
}
static void unreadable(void) {
    SECTION("part of the file can't be read");
    unsigned size = 193 + N * STD_LEN + 1;
    for (byte q = 0; q < 2; q++) for (unsigned at = 1; at < size; at += 6) {
        setup();
        check_info = at;
        fd_bad_file = "A.DBF";
        fd_bad_at = at;
        fd_bad_quiet = q;
        bool ok = run() == OK;
        fd_bad_file = nullptr;
        CHECK(safe(ok));
        CHECK(exists("A.DBF"));
        t.close();
        EQ(fd_open_channels(), 0);
    }
}

int main() {
    for (drive = 0; drive < 3; drive += 2) for (byte b = 0; b < 2; b++) {
        buf_size = b ? 1200 : 420;                    // all in memory, or changes only
        say(drive ? "Commodore disk, " : "plain files, "); say(b ? "table in memory\n" : "changes in memory\n");
        for (job = 0; job < J_COUNT; job++) {
            section_name = job_name[job];
            plug(); full(); protect(); unreadable();
        }
    }
    return finish(HANGS);
}
