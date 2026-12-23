// run.py: -dFD_ARENA=6000 -dPOOL_BYTES_OVERRIDE=2300
// A big table in the program: F5 builds its index (CBSTRUCT's big_index), or doesn't.
#define IMG_SIZE 500
#include "apptest.h"
#include "makedbf.h"
#include "peopletable.h"
#pragma compile("ovl_struct.cpp")
static byte menu_does;
bool startup_open() { return false; } bool confirm_discard() { return true; } void cmd_save() {} void cmd_menu() { pend_cmd = menu_does; } void cmd_search() {}
void run_search() {} void cmd_export() {} bool open_named(const char*, byte) { return false; } void design_form() {} void load_form() {} void dot_prompt() {}

static const unsigned N = 90;
static void setup(void) {
    fd_reset(); fd_can_p = true; m_begin(pf, 5, N); fd_put("A.DBF", img, img_n);
    fk_setnam("0:A.DBF,P,A"); fk_open(9, 8, 9);
    for (byte i = 0; i < N; i++) fk_write(9, person(i % 40), 37);
    fk_write(9, "\x1a", 1); fk_close(9);
    strcpy(dbf_name, "A.DBF"); strcpy(idx_name, "A.64X"); EQ(table.open("A.DBF"), Dbf::OK);
    index.set_storage((Dbf::IndexEntry*)pool, DBF_INDEX_WINDOW + 20, true); table.attach_work_buffer(pool + (DBF_INDEX_WINDOW + 20) * 12, 1200);
    CHECK(!table.cached()); have_index = use_index = false; first_field = 0; pos = 5; browse_mode = false; form_n = 0; last_msg_fg = 0; clear_search(); ovl_there = 1 << OVL_STRUCT | 1 << OVL_FILE;
    redraw_all(); fs_stop_at = 0;
}
static bool same_file(const char* name) { return !strcmp(name, "A.DBF") || !strcmp(name, "A.64X"); }
int main() {
    SECTION("F5 builds it"); setup(); TYPE("{F5}"); CHECK(have_index && use_index); EQ(index.count(), N); EQ(pos, 0); STR(line(23), "In the order of NAME"); CHECK(on_screen("Sort NAME")); EQ(rec_at(0), 39); EQ(rec_at(1), 79); EQ(fd_count(), 2);
    TYPE("{F5}{F5}"); CHECK(use_index);
    SECTION("RUN/STOP"); setup(); fs_stop_at = 3; TYPE("{F5}"); CHECK(!have_index && !use_index); STR(line(23), "Cancelled - natural order"); EQ(fd_count(), 1); EQ(fd_open_channels() <= 2, 1);
    SECTION("the disk is full"); setup(); fd_quota = 4000; TYPE("{F5}"); CHECK(!have_index); STR(line(23), "No index: disk full or damaged? Natural order only"); EQ(fd_count(), 1);
    SECTION("unsaved changes"); setup(); table.read_record(1); table.set_field_text(0, "Q"); table.write_record(); TYPE("{F5}"); STR(line(23), "Save the changes first (F6)"); CHECK(table.modified());
    SECTION("the overlay isn't there"); setup(); ovl_there = 0; TYPE("{F5}"); CHECK(!have_index);
    SECTION("too many fields for the editor"); { byte n = table.num_fields; table.num_fields = 20; CHECK(!design_modify()); STR(line(23), "This table has more fields than the structure editor can show"); table.num_fields = n; }
    SECTION("no table"); table.close(); CHECK(!design_modify()); TYPE("{F5}{F1}{F2}{F4}{RET}"); 
    SECTION("a list on a slow drive: a key stops the drawing, and it is finished later"); setup(); fd_can_p = false; table.open("A.DBF"); table.attach_work_buffer(pool + 1100, 300); TYPE("{F3}"); fs_ahead_at = 5; TYPE("{RIGHT}"); CHECK(!memcmp(line(4), "Name", 4)); CHECK(!memcmp(line(21), "Name", 4));
    return finish(HANGS);
}
