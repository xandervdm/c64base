// run.py: -dFD_ARENA=4300 -dPOOL_BYTES_OVERRIDE=1000
// The structure editor: a new table (F8 N) and changing the fields of the open one (F8 M).
#define IMG_SIZE 1000
#include "apptest.h"
#include "makedbf.h"
#include "peopletable.h"
#pragma compile("ovl_struct_ui.cpp")
static byte menu_does, saves;
bool startup_open() { return false; } bool confirm_discard() { return true; } void cmd_save() {} void cmd_search() {} void run_search() {} void cmd_export() {}
void cmd_menu() { pend_cmd = menu_does; } void design_form() {} void dot_prompt() {} void load_form() {}
bool open_named(const char* name, byte dev) {
    saves++; strcpy(dbf_name, name); dbf_device = dev;
    bool ok = table.open(name, dev) == Dbf::OK; clear_search(); pos = 0; return ok;
}
static void setup(void) {
    fd_reset(); people("A.DBF", 4); strcpy(dbf_name, "A.DBF"); strcpy(idx_name, "A.64X"); dbf_device = 8;
    table.open("A.DBF"); table.attach_work_buffer(pool, 900);
    ovl_there = 1 << OVL_FILE | 1 << OVL_STRUCT; use_index = have_index = false; pos = 0; browse_mode = false; form_n = 0; last_msg_fg = 0; clear_search(); saves = 0;
    redraw_all(); TYPE("{HOME}");
}
static bool fld(byte i, const char* name, char type, byte len, byte dec) {
    const Dbf::FieldDesc& f = table.field(i);
    if (!strcmp(f.name, name) && f.type == type && f.length == len && f.decimals == dec) return true;
    say("  field is "); say(f.name); put_ch(' '); put_ch(f.type); say_num(f.length); put_ch(','); say_num(f.decimals); say("\n"); return false;
}
static const char* val(unsigned r, byte n) { static char o[60]; table.read_record(r); table.format_field(n, o); return o; }

__noinline static void new_table(void) {
    SECTION("new table"); setup(); menu_does = PEND_NEW;
    TYPE("{F8}games{RET}{RET}title{RET}{RET}30{RET}year{RET}n{RET}4{RET}0{RET}price{RET}N{RET}7{RET}2{RET}bought{RET}d{RET}ok{RET}L{RET}{RET}{F6}");
    EQ(saves, 1); CHECK(table.is_open()); EQ(table.field_count(), 5); EQ(table.record_count(), 0); EQ(table.hdr.record_bytes, 30 + 4 + 7 + 8 + 1 + 1);
    CHECK(fld(0, "TITLE", 'C', 30, 0)); CHECK(fld(1, "YEAR", 'N', 4, 0)); CHECK(fld(2, "PRICE", 'N', 7, 2)); CHECK(fld(3, "BOUGHT", 'D', 8, 0)); CHECK(fld(4, "OK", 'L', 1, 0));
    CHECK(fd_find("GAMES.DBF") != nullptr); CHECK(fd_find(dbf_name) != nullptr);
    SECTION("name taken"); TYPE("{F8}a{RET}{RET}x{RET}{RET}{RET}{RET}{F6}{CLR}other{RET}"); EQ(table.field_count(), 1); CHECK(fld(0, "X", 'C', 10, 0));
    SECTION("the name taken, then given up"); { byte b = saves; TYPE("{F8}a{RET}{RET}x{RET}{RET}{RET}{RET}{F6}{STOP}"); EQ(saves, b + 1); CHECK(table.is_open()); CHECK(fld(0, "X", 'C', 10, 0)); }
    SECTION("cancel"); setup(); TYPE("{F8}{STOP}{F8}{RET}{F8}b{RET}{STOP}{F8}b{RET}{F6}{STOP}{F8}b{RET}{RET}x{STOP}{STOP}"); EQ(saves, 0); CHECK(on_screen("Name39"));
    TYPE("{F8}b{RET}{RET}x{RET}{RET}{RET}{RET}{STOP}n{STOP}y"); EQ(saves, 0); EQ(fd_count(), 1); EQ(table.field_count(), 5);
    fs_keys = "b{RET}{RET}x{RET}{STOP}{F6}"; design_new(); CHECK(!strcmp(last_msg, "Add at least one field") || !on_screen(" X ")); EQ(fd_count(), 1); redraw_all();
    SECTION("another drive"); TYPE("{F8}9:b{RET}{RET}x{RET}{RET}{RET}{RET}{F6}"); EQ(dbf_device, 9); CHECK(fld(0, "X", 'C', 10, 0)); EQ(fd_count(), 2); CHECK(fd_find(dbf_name, 9) != nullptr);
    SECTION("disk full, protected"); setup(); fd_protected = true; TYPE("{F8}b{RET}{RET}x{RET}{RET}{RET}{RET}{F6}{RET}"); fd_protected = false; EQ(table.field_count(), 5); EQ(table.record_count(), 4); STR(dbf_name, "A.DBF"); EQ(fd_count(), 1);
}
__noinline static void rules(void) {
    SECTION("wrong answers are asked again"); setup(); menu_does = PEND_NEW;
    TYPE("{F8}b{RET}{RET}1a{RET}{CLR}a b{RET}{CLR}a-b{RET}{CLR}_a{RET}{CLR}a_1{RET}x{RET}m{RET}c{RET}0{RET}255{RET}999{RET}254{RET}{UP}{STOP}y"); EQ(saves, 0);
    TYPE("{F8}b{RET}{RET}a_1{RET}x{RET}m{RET}c{RET}0{RET}255{RET}999{RET}254{RET}A_1{RET}{CLR}b{RET}n{RET}20{RET}0{RET}5{RET}4{RET}16{RET}3{RET}{RET}{F6}"); EQ(table.field_count(), 2); CHECK(fld(0, "A_1", 'C', 254, 0)); CHECK(fld(1, "B", 'N', 5, 3));
    SECTION("no fields"); TYPE("{F8}c{RET}{F6}{F4}{DOWN}{UP}{F6}{STOP}"); EQ(table.field_count(), 2);
    SECTION("too long"); TYPE("{F8}c{RET}{RET}a{RET}{RET}254{RET}b{RET}{RET}254{RET}c{RET}{RET}254{RET}d{RET}{RET}254{RET}e{RET}{RET}8{RET}{RET}{F6}{STOP}n{UP}{F4}{F6}"); EQ(table.field_count(), 4); EQ(table.hdr.record_bytes, 1017);
    TYPE("{F8}d{RET}{RET}a{RET}{RET}254{RET}b{RET}{RET}254{RET}c{RET}{RET}254{RET}d{RET}{RET}254{RET}e{RET}{RET}7{RET}{RET}{F6}"); EQ(table.field_count(), 5); EQ(table.hdr.record_bytes, 1024);
    SECTION("as many fields as fit"); fs_keys = ""; TYPE("{F8}e{RET}{RET}a{RET}{RET}{RET}b{RET}{RET}{RET}c{RET}{RET}{RET}d{RET}{RET}{RET}e{RET}{RET}{RET}f{RET}{RET}{RET}g{RET}{RET}{RET}h{RET}{RET}{RET}i{RET}{RET}{RET}j{RET}{RET}{RET}k{RET}{RET}{RET}l{RET}{RET}{RET}m{RET}{RET}{RET}n{RET}{RET}{RET}o{RET}{RET}{RET}p{RET}{RET}{RET}q{RET}{RET}{RET}r{RET}{RET}{RET}s{RET}{RET}{RET}{F1}{DOWN}{DOWN}{F1}{F6}"); EQ(table.field_count(), 19); CHECK(fld(18, "S", 'C', 10, 0));
    menu_does = PEND_MODIFY; TYPE("{F8}{CLR}{F4}{HOME}{F4}{F6}y"); EQ(table.field_count(), 17); CHECK(fld(0, "B", 'C', 10, 0)); CHECK(fld(16, "R", 'C', 10, 0));
}
__noinline static void modify(void) {
    SECTION("nothing changed"); setup(); menu_does = PEND_MODIFY; TYPE("{F8}{F6}{F8}{STOP}"); EQ(saves, 0); EQ(table.record_count(), 4);
    SECTION("rename, move, insert, remove"); // NAME CITY AMT DAY OK
    TYPE("{F8}{RET}{CLR}who{RET}{RET}{RET}{DOWN}{DOWN}{RET}{RET}{RET}9{RET}1{RET}{F1}extra{RET}n{RET}5{RET}1{RET}{DOWN}{DOWN}{F4}{F6}n{F6}y");
    EQ(saves, 1); EQ(table.field_count(), 5); EQ(table.record_count(), 4);
    CHECK(fld(0, "WHO", 'C', 10, 0)); CHECK(fld(1, "MEMO", 'M', 10, 0)); CHECK(fld(2, "EXTRA", 'N', 5, 1)); CHECK(fld(3, "AMT", 'N', 9, 1)); CHECK(fld(4, "OK", 'L', 1, 0));
    STR(val(1, 0), "Name38"); STR(val(1, 2), ""); STR(val(1, 3), "1.5"); STR(val(1, 4), "Y"); EQ(fd_count(), 1);
    { char m[80]; m[0] = 0; fs_keys = "{RET}{CLR}who{RET}{RET}{RET}{DOWN}{F1}tmp{RET}{RET}{RET}{F6}y"; design_modify(); strcpy(m, last_msg); STR(m, "Copying records... 4 of 4"); setup(); TYPE("{F8}{RET}{CLR}who{RET}{RET}{RET}{DOWN}{DOWN}{RET}{RET}{RET}9{RET}1{RET}{F1}extra{RET}n{RET}5{RET}1{RET}{DOWN}{DOWN}{F4}{F6}y"); }
    SECTION("what the list shows"); fs_keys = "{RET}{CLR}nm{RET}n{RET}{RET}{RET}{DOWN}{DOWN}{F1}q{RET}{RET}{RET}"; fs_waits = 0; design_modify(); CHECK(on_screen("was WHO")); CHECK(on_screen("was C 10")); CHECK(on_screen("new")); CHECK(on_screen("NM           Numeric"));
    SECTION("values that don't fit"); setup(); TYPE("{F8}{RET}{RET}{RET}5{RET}{F6}y{RET}"); EQ(table.record_count(), 4); STR(val(0, 0), "Name3"); CHECK(fld(0, "NAME", 'C', 5, 0));
    SECTION("to another type and back"); setup(); TYPE("{F8}{DOWN}{DOWN}{RET}{RET}c{RET}9{RET}{DOWN}{RET}{RET}c{RET}{RET}{F6}y"); EQ(table.record_count(), 4); CHECK(fld(2, "AMT", 'C', 9, 0)); STR(val(1, 2), "1.50"); TYPE("{F8}{DOWN}{DOWN}{RET}{RET}n{RET}7{RET}2{RET}{DOWN}{RET}{RET}d{RET}{F6}y"); CHECK(fld(2, "AMT", 'N', 7, 2)); CHECK(fld(3, "DAY", 'D', 8, 0)); STR(val(1, 2), "1.50"); { static char d[12]; table.read_record(1); table.format_field(3, d); STR(d, "01/02/1990"); }
    SECTION("a memo field"); setup(); TYPE("{F8}{DOWN}{RET}{CLR}notes{RET}{RET}{F6}y"); CHECK(fld(1, "NOTES", 'M', 10, 0)); EQ(table.record_count(), 4);
    SECTION("disk full, protected, unreadable: nothing is lost"); setup(); { byte b = saves; FakeFile* g = fd_find("A.DBF"); fd_quota = g->len + 100; TYPE("{F8}{RET}{CLR}z{RET}{RET}{RET}{F6}y{RET}"); fd_quota = 4300; EQ(saves, b + 1); EQ(table.record_count(), 4); CHECK(fld(0, "NAME", 'C', 10, 0)); STR(val(3, 0), "Name36"); EQ(fd_count(), 1);
    fd_protected = true; TYPE("{F8}{RET}{CLR}z{RET}{RET}{RET}{F6}y{RET}"); fd_protected = false; EQ(table.record_count(), 4); CHECK(fld(0, "NAME", 'C', 10, 0)); STR(val(3, 0), "Name36"); EQ(fd_count(), 1); }
    EQ(fd_open_channels(), 2);
}
int main() { new_table(); rules(); modify(); return finish(HANGS); }
