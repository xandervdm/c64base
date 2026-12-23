// run.py: -dFD_ARENA=4300 -dPOOL_BYTES_OVERRIDE=2600
// The main program without overlays: going through records, the list, editing, adding,
// deleting, finding.
#include "edittest.h"

__noinline static void moving(void) {
    SECTION("form view");
    setup(40); STR(shown(0), "Name00"); STR(shown(2), "-39.50"); STR(shown(3), "01/04/1993"); STR(shown(4), "Y"); CHECK(on_screen("Rec 40/40")); CHECK(on_screen("Sort NAME")); CHECK(on_screen("p.dbf")); CHECK(fs_screen[1][0] == '#' && fs_screen[22][0] == '#' && fs_screen[22][79] == '#' && fs_screen[21][5] == ' ');
    TYPE("{UP}"); EQ(pos, 0); TYPE("{DOWN}{RIGHT}+"); EQ(pos, 3); STR(shown(0), "Name03"); TYPE("{UP}{LEFT}"); EQ(pos, 1); TYPE("-"); EQ(pos, 0);
    TYPE("{CLR}"); EQ(pos, 39); STR(shown(0), "Name39"); TYPE("{DOWN}"); EQ(pos, 39); TYPE("{HOME}"); EQ(pos, 0);
    TYPE("{DOWN}{DOWN}{F5}"); CHECK(!use_index); EQ(pos, 37); STR(shown(0), "Name02"); TYPE("{HOME}"); STR(shown(0), "Name39"); TYPE("{F5}"); EQ(pos, 39); STR(line(23), "Index order");
    SECTION("list view");
    TYPE("{HOME}{F3}"); CHECK(browse_mode); CHECK(on_screen("Page 1 of 3")); CHECK(!memcmp(line(4), "Name00", 6)); CHECK(!memcmp(line(21), "Name17", 6)); STR(line(22), "");
    TYPE("{RIGHT}"); EQ(pos, 18); CHECK(!memcmp(line(4), "Name18", 6)); TYPE("{DOWN}{DOWN}{RIGHT}"); EQ(pos, 38); CHECK(on_screen("Page 3 of 3")); CHECK(!memcmp(line(7), "Name39", 6)); STR(line(8), "");
    TYPE("{RIGHT}"); EQ(pos, 38); TYPE("{LEFT}{RIGHT}"); EQ(pos, 38); TYPE("{UP}{RIGHT}"); TYPE("{LEFT}{LEFT}{LEFT}"); EQ(pos, 1); TYPE("{HOME}{UP}"); EQ(pos, 0);
    for (byte i = 0; i < 18; i++) TYPE("{DOWN}"); EQ(pos, 18); CHECK(on_screen("Page 2 of 3")); TYPE("{UP}"); CHECK(on_screen("Page 1 of 3"));
    TYPE("{CLR}{LEFT}{RIGHT}"); EQ(pos, 39); TYPE("{F3}"); CHECK(!browse_mode); STR(shown(0), "Name39"); CHECK(!on_screen("Page"));
}
__noinline static void editing(void) {
    SECTION("editing");
    setup(40);
    TYPE("{RET}{CLR}Zed{RET}{DEL}{DEL}{DEL}5{RET}5/6/2001{STOP}"); STR(val(39, 0), "Name00"); STR(line(23), "Changes discarded"); CHECK(!table.modified());
    TYPE("{RET}{CLR}Zed{RET}{CLR}7{RET}{CLR}5/6/2001{RET}{CLR}n{RET}"); STR(val(39, 0), "Zed"); STR(val(39, 2), "7.00"); STR(val(39, 3), "05/06/2001"); STR(val(39, 4), "N"); CHECK(table.modified()); CHECK(on_screen("p.dbf*")); EQ(pos, 39); STR(shown(0), "Zed");
    TYPE("{HOME}{RET}{CLR}Abc{SRET}"); STR(val(38, 0), "Abc"); EQ(pos, 0); EQ(index.rec_no(0), 38);
    SECTION("up and down between fields, past the memo field");
    TYPE("{RET}{UP}{CLR}n{UP}{UP}{CLR}1.25{UP}{DOWN}{SRET}"); STR(val(38, 4), "N"); STR(val(38, 2), "1.25"); STR(val(38, 0), "Abc");
    SECTION("cursor in the text"); TYPE("{RET}{LEFT}{LEFT}X{RIGHT}Y{HOME}-{SRET}"); STR(val(38, 0), "-AXbYc"); TYPE("{RET}{HOME}{INST}{INST}{SRET}"); STR(val(38, 0), "-AXbYc"); TYPE("{RET}1234567890{DEL}{SRET}"); STR(val(38, 0), "-AXbYc123");
    SECTION("wrong values must be corrected");
    TYPE("{RET}{DOWN}{CLR}abc{RET}{CLR}9999.99{RET}{CLR}30/2/2001{RET}{CLR}1/2/2001{RET}{CLR}x{RET}{CLR}y{RET}"); unsigned r = rec_at(pos); STR(val(r, 2), "9999.99"); STR(val(r, 3), "01/02/2001"); STR(val(r, 4), "Y");
    TYPE("{RET}{DOWN}{CLR}10000{RET}{CLR}1{SRET}"); STR(val(r, 2), "1.00"); EQ(fs_waits, 0);
}
__noinline static void adding(void) {
    SECTION("adding");
    setup(5);
    TYPE("{F2}{STOP}"); EQ(table.record_count(), 5); STR(line(23), "Record not added"); EQ(pos, 0); STR(shown(0), "Name35");
    TYPE("{F2}Name37x{RET}{RET}{RET}{RET}"); EQ(table.record_count(), 6); EQ(pos, 3); STR(shown(0), "Name37x"); STR(shown(2), ""); STR(shown(4), ""); EQ(index.count(), 6);
    TYPE("{F3}{F2}Aaa{SRET}"); EQ(table.record_count(), 7); EQ(pos, 0); CHECK(!browse_mode); STR(shown(0), "Aaa");
    SECTION("no room left"); table.save(); index.save(table, "P.64X"); table.attach_work_buffer(pool + 600, 37 * 7 + 160); index.clear(); index.build_file(table, 0, "P.64X");
    TYPE("{F2}a{SRET}"); CHECK(on_screen("Room for 3 more changes")); TYPE("{F2}b{SRET}{F2}c{SRET}{F2}d{SRET}"); EQ(table.record_count(), 11); TYPE("{F2}e{SRET}"); EQ(table.record_count(), 11); STR(line(23), "No room for more changes - save (F6) first");
    SECTION("an empty table"); setup(0); CHECK(on_screen("Rec -/0")); STR(line(23), "No records - F2 adds one"); TYPE("{RET}{DOWN}{UP}{CLR}{F4}{F1}{F3}{DOWN}{RIGHT}{F3}{F5}{F5}"); EQ(pos, 0); TYPE("{F2}First{SRET}"); EQ(table.record_count(), 1); EQ(pos, 0); STR(shown(0), "First");
}
__noinline static void deleting(void) {
    SECTION("deleting"); setup(5); TYPE("{DOWN}{F4}"); CHECK(on_screen("DELETED")); table.read_record(3); CHECK(table.is_deleted()); TYPE("{DOWN}"); CHECK(!on_screen("DELETED")); TYPE("{UP}{F3}"); CHECK(!memcmp(fs_screen[5], "*Name36", 7)); TYPE("{F3}{F4}"); CHECK(!on_screen("DELETED")); STR(line(23), "Recalled"); EQ(pos, 1);
}
__noinline static void finding(void) {
    SECTION("find: text"); setup(40);
    TYPE("{F1}name2{RET}"); EQ(pos, 20); STR(line(23), "Found"); TYPE("{F1}NAME33{RET}"); EQ(pos, 33); TYPE("{F1}name335{RET}"); EQ(pos, 34); STR(line(23), "Not found - showing nearest"); TYPE("{F1}zz{RET}"); EQ(pos, 39); TYPE("{F1}{RET}{F1}abc{STOP}"); EQ(pos, 39); TYPE("{F1}a{RET}"); EQ(pos, 0);
    TYPE("{F5}{F1}"); STR(line(23), "Find needs the index order (F5)");
    SECTION("find: numbers"); setup(40, 2); TYPE("{F1}5.5{RET}"); STR(line(23), "Found"); STR(shown(2), "5.50"); TYPE("{F1}-39.5{RET}"); EQ(pos, 0); TYPE("{F1}5{RET}"); STR(line(23), "Not found - showing nearest"); STR(shown(2), "5.50"); TYPE("{F1}abc{RET}"); STR(line(23), "Not a value for this field"); STR(shown(2), "5.50"); TYPE("{F1}999{RET}"); EQ(pos, 39);
    SECTION("find: dates"); setup(40, 3); TYPE("{F1}1991{RET}"); STR(line(23), "Found"); CHECK(strstr(shown(3), "1991") != nullptr); TYPE("{F1}1/1/1990{RET}"); EQ(pos, 0); STR(line(23), "Found"); TYPE("{F1}1/1/2050{RET}"); EQ(pos, 39); TYPE("{F1}31/2/1990{RET}"); STR(line(23), "Not a value for this field");
    SECTION("find: yes/no"); setup(40, 4); TYPE("{F1}y{RET}"); EQ(pos, 20); TYPE("{F1}n{RET}"); EQ(pos, 0);
    SECTION("find in a search result"); setup(40); filtered = true; result_count = 3; result_set(0, 35); result_set(1, 20); result_set(2, 5); TYPE("{F1}name1{RET}"); EQ(pos, 1); TYPE("{F1}name05{RET}"); EQ(pos, 1); TYPE("{F1}name04{RET}"); EQ(pos, 0); TYPE("{F1}z{RET}"); EQ(pos, 2);
    TYPE("{F2}New{SRET}"); EQ(result_count, 4); EQ(rec_at(3), 40); TYPE("{STOP}"); CHECK(!filtered); STR(shown(0), "New");
}
__noinline static void unreadable(void) {
    SECTION("records that can't be read"); setup(40); use_index = false; table.attach_work_buffer(pool + 600, 300);
    fd_bad_file = "P.DBF"; fd_bad_at = 193 + 37 * 10; TYPE("{HOME}{DOWN}"); STR(shown(0), "Name38"); pos = 12; TYPE("{DOWN}"); STR(shown(0), ""); CHECK(on_screen("Can't read this record")); TYPE("{RET}"); CHECK(on_screen("Can't read this record")); TYPE("{F4}"); CHECK(!table.modified()); TYPE("{F3}{F3}{HOME}"); STR(shown(0), "Name39"); fd_bad_file = nullptr;
}
int main() { moving(); editing(); adding(); deleting(); finding(); unreadable(); return finish(HANGS); }
