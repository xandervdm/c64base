// Reading, changing, saving and packing tables; every way a table can be kept (all in memory,
// or changes only) on every kind of drive. The files are checked byte by byte.
#include "dbftest.h"
#include "makedbf.h"
#include "verify.h"
Table t;
static char work[2600];
static char o[60];

static byte drive;            // 0 plain files, 1 the same with P, 2 Commodore disk
static unsigned buf_size;
static void start(unsigned n) {
    t.close();
    fd_reset();
    fd_can_p = drive == 1;
    fd_cbm = drive == 2;
    std_table("A.DBF", n);
    want_std(n);
    EQ(t.open("A.DBF"), OK);
    EQ(t.fast_seek(), drive == 1);
    EQ(t.attach_work_buffer(work, buf_size), OK);
}
static void change(unsigned r) {
    EQ(t.read_record(r), OK);
    EQ(t.set_field_text(1, "CHANGED"), OK);
    EQ(t.write_record(), OK);
    want[r] |= CHANGED;
}
static void gone(unsigned r) {
    EQ(t.read_record(r), OK);
    t.set_deleted(true);
    EQ(t.write_record(), OK);
    want[r] |= GONE;
}
static void add(void) {
    t.new_record();
    EQ(t.current_record(), NEW_RECORD);
    memcpy(t.rec_buf, std_record(want_n), STD_LEN);
    EQ(t.write_record(), OK);
    EQ(t.current_record(), want_n);
    want[want_n] = want_n;
    want_n++;
}
// All records through the library, forwards, backwards and jumping
static void read_all(void) {
    EQ(t.record_count(), want_n);
    for (unsigned i = 0; i < want_n; i++) {
        check_info = i;
        EQ(t.read_record(i), OK);
        CHECK(!memcmp(t.rec_buf, wanted(want[i]), STD_LEN));
    }
    for (unsigned i = want_n; i-- > 0;) {
        EQ(t.read_record(i), OK);
        CHECK(!memcmp(t.rec_buf, wanted(want[i]), STD_LEN));
    }
    unsigned r = 0;
    for (byte k = 0; k < 20 && want_n; k++) {
        r = (r * 7 + 13) % want_n;
        EQ(t.read_record(r), OK);
        CHECK(!memcmp(t.rec_buf, wanted(want[r]), STD_LEN));
    }
    EQ(t.read_record(want_n), ERR_RANGE);
    check_info = 0;
}
static void saved(void) {
    EQ(verify("A.DBF"), 0);
    CHECK(!t.modified());
    CHECK(!fd_link_broken);
    CHECK(!exists("DBFSAVE.TMP"));
    read_all();
}

static void editing(unsigned n) {
    SECTION("read"); start(n); read_all(); CHECK(!t.modified());
    EQ(t.save(), OK); saved();                              // nothing to do
    SECTION("change, delete, add; read before and after saving");
    if (n) { change(0); change(n - 1); change(n / 2); gone(n / 3); }
    add(); add();
    CHECK(t.modified()); read_all();
    EQ(t.save(), OK);
    EQ(t.saved_in_place(), drive == 2);
    saved();
    SECTION("again, on the same table");
    change(want_n - 1); change(0); EQ(t.save(), OK); saved();
    add(); EQ(t.save(), OK); saved();
    SECTION("change the same record twice");
    change(0); EQ(t.read_record(0), OK); t.set_deleted(true); EQ(t.write_record(), OK); want[0] |= GONE;
    read_all(); EQ(t.save(), OK); saved();
    SECTION("throw changes away");
    EQ(t.read_record(1), OK); t.set_field_text(1, "NONSENSE"); t.invalidate(); read_all(); CHECK(!t.modified());
    SECTION("pack");
    EQ(t.save(0, true), OK);
    unsigned k = 0;
    for (unsigned i = 0; i < want_n; i++) if (!(want[i] & GONE)) want[k++] = want[i];
    want_n = k;
    saved();
    CHECK(!t.saved_in_place());
    SECTION("save to another drive");
    unsigned old_n = want_n, old_0 = want[0];
    if (want_n) change(0);
    add();
    EQ(t.save(9), OK); EQ(t.device(), 9); EQ(verify("A.DBF", 9), 0); read_all();
    // the first drive still has the table as it was
    want_n = old_n; want[0] = old_0;
    EQ(verify("A.DBF", 8), 0);
    SECTION("channels");
    t.close(); EQ(fd_open_channels(), 0); CHECK(fd_max_open <= 3);
    fd_can_p = fd_cbm = false;
}

static void full_buffer(void) {
    SECTION("work buffer full");
    start(60);                                    // 1980 bytes: too big for 700
    CHECK(!t.cached());
    unsigned room = t.changes_left();
    EQ(room, 700 / 35);
    for (unsigned i = 0; i < room; i++) change(i * 2);
    EQ(t.changes_left(), 0);
    change(0);                                    // one that has a place already
    EQ(t.read_record(1), OK); EQ(t.write_record(), ERR_FULL);
    t.new_record(); EQ(t.write_record(), ERR_FULL);
    EQ(t.record_count(), 60); t.invalidate(); read_all();
    EQ(t.attach_work_buffer(work, 700), ERR_RANGE);           // not with unsaved changes
    EQ(t.save(), OK); saved(); EQ(t.changes_left(), room);
}
static void grow_cached(void) {
    SECTION("a table in memory grows until it is full");
    buf_size = 10 * STD_LEN + 5;
    start(6);                                     // room for exactly 4 more
    CHECK(t.cached()); EQ(t.changes_left(), 4);
    add(); add(); add(); add();
    t.new_record(); EQ(t.write_record(), ERR_FULL);
    t.invalidate(); read_all(); EQ(t.save(), OK); saved();
    start(7); CHECK(!t.cached());                 // too little spare: changes only
    buf_size = 20; start(7); EQ(t.changes_left(), 0); read_all();
    EQ(t.read_record(0), OK); EQ(t.write_record(), ERR_FULL);
}
static void odd_files(void) {
    SECTION("files without the end mark, or with something after it");
    for (byte k = 0; k < 2; k++) for (byte extra = 0; extra < 3; extra++) {
        buf_size = k ? 2600 : 300;
        start(20); t.close();
        FakeFile* f = fd_find("A.DBF");
        static char c[1000];
        unsigned n = f->len; memcpy(c, f->data, n);
        if (extra == 0) n--;                       // no 0x1A
        if (extra == 1) { c[n++] = 0x1A; c[n++] = 0; }   // CP/M style padding
        if (extra == 2) c[n - 1] = ' ';            // something else in its place
        fd_put("A.DBF", c, n);
        check_info = k * 10 + extra;
        EQ(t.open("A.DBF"), OK); EQ(t.attach_work_buffer(work, buf_size), OK);
        read_all(); change(3); add();
        EQ(t.save(), OK);
        read_all();
        FakeFile* g = fd_find("A.DBF");
        EQ(*(unsigned*)(g->data + 4), want_n);
        for (unsigned i = 0; i < want_n; i++) CHECK(!memcmp(g->data + 193 + i * STD_LEN, wanted(want[i]), STD_LEN));
    }
}

int main() {
    for (drive = 0; drive < 3; drive++) {
        say("drive "); say_num(drive); say("\n");
        buf_size = 2600; editing(40);
        buf_size = 700;  editing(60);
        buf_size = 2600; editing(1); editing(2);
        buf_size = 700; full_buffer();
        grow_cached();
        odd_files();
    }
    return finish(HANGS);
}
