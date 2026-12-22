// edittest.h - the main program without overlays, for test_edit and test_monkey
#define IMG_SIZE 1800
#include "apptest.h"
#include "makedbf.h"
#include "peopletable.h"
bool startup_open() { return false; } bool confirm_discard() { return true; } void cmd_save() {} void cmd_menu() {} void cmd_search() {}
void run_search() {} void cmd_export() {} bool open_named(const char*, byte) { return false; } bool design_new() { return false; }
bool design_modify() { return false; } void design_form() {} void load_form() {} void dot_prompt() {}
static void nothing(byte, word, word) {}
static void setup(byte n, byte fld = 0) {
    fd_reset(); people("P.DBF", n);
    strcpy(dbf_name, "P.DBF"); strcpy(idx_name, "P.64X");
    EQ(table.open("P.DBF"), Dbf::OK);
    index.set_storage((Dbf::IndexEntry*)pool, 50);
    table.attach_work_buffer(pool + 600, 2000);
    index.build_file(table, fld, "P.64X", pool, 600, nothing);
    have_index = use_index = true; pos = 0; browse_mode = false; form_n = 0; drawn_top = 0xFFFF;
    clear_search(); last_msg_fg = 0; redraw_all(); TYPE("{HOME}");
}
static const char* val(unsigned r, byte fld) { static char o[20]; table.read_record(r); table.format_field(fld, o); return o; }
static const char* shown(byte fld) {                 // what the form shows for a field
    const char* l = line(3 + fld);
    const char* c = strchr(l, ':');
    static char o[40];
    memcpy(o, c + 2, 30); o[30] = 0;
    byte n = 0; while (o[n] && !(o[n] == ' ' && o[n + 1] == ' ')) n++;
    o[n] = 0;
    return o;
}
