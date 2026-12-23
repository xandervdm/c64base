// run.py: -dDBF_CHANGE_BITS=8 -dFD_ARENA=9000
// The library: what happens when a limit is reached, or a file can't be written.
#include "dbftest.h"
#include "makedbf.h"
Table t;
static char work[1500];
static IndexEntry store[DBF_INDEX_WINDOW + 40];
Index ix(store, 0);
static bool nothing(byte, word, word) { return false; }
static bool holds(const char* what) { static char o[20]; t.format_field(1, o); return !strcmp(o, what); }
static void change(word r, const char* name) { EQ(t.read_record(r), OK); EQ(t.set_field_text(1, name), OK); EQ(t.write_record(), OK); }

__noinline static void many_changes(void) {
    SECTION("more changes than the bitmap can note: all of the file is written"); fd_reset(); fd_cbm = true; std_table("A.DBF", 30); t.open("A.DBF"); t.attach_work_buffer(work, 1500); CHECK(t.cached());
    change(7, "SEVEN"); CHECK(!t.change_overflow); EQ(t.save(), OK); CHECK(t.saved_in_place());
    change(3, "THREE"); change(8, "EIGHT"); CHECK(t.change_overflow); CHECK(t.next_change(0xFFFF) == 3); EQ(t.save(), OK); CHECK(!t.saved_in_place()); CHECK(!t.change_overflow);
    t.open("A.DBF"); t.read_record(8); CHECK(holds("EIGHT")); t.read_record(3); CHECK(holds("THREE")); t.read_record(7); CHECK(holds("SEVEN")); EQ(t.record_count(), 30);
    SECTION("the file isn't in the directory"); t.attach_work_buffer(work, 1500); change(1, "ONE"); FakeFile* g = fd_find("A.DBF"); g->name[0] = 'B'; CHECK(t.save() != OK); g->name[0] = 'A'; CHECK(t.modified()); EQ(t.save(), OK); t.open("A.DBF"); t.read_record(1); CHECK(holds("ONE")); EQ(fd_count(), 1);
}
__noinline static void small_index(void) {
    SECTION("an index file for more records than there is room"); fd_reset(); std_table("A.DBF", 30); t.open("A.DBF"); t.attach_work_buffer(work, 1500); ix.set_storage(store, 40); EQ(ix.max_entries(), 40); CHECK(!ix.paged()); EQ(ix.build_file(t, 1, "A.64X"), OK);
    ix.set_storage(store, 20); EQ(ix.load(t, "A.64X"), ERR_FULL); EQ(ix.count(), 0); EQ(ix.build_file(t, 1, "A.64X"), ERR_FULL); ix.set_storage(store, 30); EQ(ix.load(t, "A.64X"), OK); t.new_record(); t.set_field_text(1, "X"); t.write_record(); EQ(ix.update(t, 30), ERR_FULL);
    SECTION("the disk is full: no half index stays behind"); t.open("A.DBF"); t.attach_work_buffer(work, 1500); FakeFile* g = fd_find("A.DBF"); ix.set_storage(store, 40);
    for (word q = g->len + 1; q < g->len + 12 + 360; q += 37) { check_info = q; fd_quota = q; EQ(ix.build_file(t, 1, "A.64X"), ERR_FILE); EQ(ix.count(), 30); CHECK(fd_find("A.64X") == nullptr); }
    fd_quota = 9000; EQ(ix.build_file(t, 1, "A.64X"), OK);
}
__noinline static void big_index(void) {
    SECTION("the same for a big one"); fd_reset(); std_table("A.DBF", 80); t.open("A.DBF"); t.attach_work_buffer(work, 300); CHECK(!t.cached()); FakeFile* g = fd_find("A.DBF"); ix.set_storage(store, DBF_INDEX_WINDOW + 40, true); CHECK(ix.paged());
    static char tmp[1200]; for (word q = g->len + 1; q < g->len + 12 + 960; q += 97) { check_info = q; fd_quota = q; EQ(ix.build_big(t, 1, "A.64X", tmp, 1200, nothing), ERR_FILE); EQ(fd_count(), 1); }
    fd_quota = 9000; EQ(ix.build_big(t, 1, "A.64X", tmp, 1200, nothing), OK); EQ(ix.count(), 80);
    SECTION("the disk gets full while changes are merged into it"); change(5, "ZZZ"); EQ(ix.prepare_save(t), OK); EQ(t.save(), OK); fd_quota = g->len + 12 + 960 + 300; EQ(ix.save(t, "A.64X"), ERR_FILE); EQ(fd_count(), 1); fd_quota = 9000;
    EQ(ix.build_big(t, 1, "A.64X", tmp, 1200, nothing), OK); EQ(ix.rec_no(79), 5);
}
// The drive goes off in the middle of saving. When it is on again, a second save must do it all.
__noinline static void try_again(byte kind, word room) {
    word at = 0;
    for (; ; at++) {
        check_info = at; fd_reset(); fd_cbm = kind; std_table("A.DBF", 12); EQ(t.open("A.DBF"), OK); EQ(t.attach_work_buffer(work, room), OK);
        change(2, "TWO"); change(9, "NINE"); t.new_record(); t.set_field_text(1, "NEW1"); EQ(t.write_record(), OK); t.new_record(); t.set_field_text(1, "NEW2"); EQ(t.write_record(), OK);
        fd_die_at = fd_ops + at; Error e = t.save(); if (!fd_dead) { EQ(e, OK); break; }
        fd_power_cycle();
        if (!t.is_open()) continue;                    // (only while the new file gets its name: the data is in it)
        if (e != OK) { fk_setnam(""); fk_open(DBF_LFN_CMD, 8, 15); e = t.save(); }           // (at the very end all was saved the first time)
        EQ(e, OK); CHECK(!t.modified()); t.close(); if (t.open("A.DBF") != OK) { CHECK(false); continue; }
        EQ(t.record_count(), 14); t.read_record(2); CHECK(holds("TWO")); t.read_record(9); CHECK(holds("NINE")); t.read_record(12); CHECK(holds("NEW1")); t.read_record(13); CHECK(holds("NEW2")); t.read_record(5); CHECK(holds("REC00005")); CHECK(!fd_link_broken);
    }
    CHECK(at > 20);
}
int main() {
    SECTION("off and on: block commands"); try_again(1, 1500); try_again(1, 300);
    SECTION("off and on: a new file"); try_again(0, 1500); try_again(0, 300);
    many_changes(); small_index(); big_index(); EQ(fd_open_channels() <= 3, 1); return finish(HANGS); }
