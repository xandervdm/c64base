// formtest.h - for test_formread and test_designer: the reader of .FMT forms and the main program
#define IMG_SIZE 1000
#include "apptest.h"
#include "makedbf.h"
#include "peopletable.h"
#pragma optimize(size, outline)
#include "loadform.inc"
bool startup_open() { return false; } bool confirm_discard() { return true; } void cmd_save() {} void cmd_search() {} void run_search() {} void cmd_export() {}
void cmd_menu() { pend_cmd = PEND_FORM; } bool open_named(const char*, byte) { return false; } bool design_new() { return false; } bool design_modify() { return false; } void dot_prompt() {}
static void setup(void) {
    fd_reset(); people("A.DBF", 3); strcpy(dbf_name, "A.DBF"); strcpy(idx_name, "A.64X");
    table.open("A.DBF"); table.attach_work_buffer(pool, 900);
    ovl_there = 1 << OVL_FILE | 1 << OVL_FORM; use_index = have_index = false; pos = 0; browse_mode = false; form_n = 0; last_msg_fg = 0;
    redraw_all(); TYPE("{HOME}");
}
static void fmt(const char* text) { fd_put("A.FMT", text, strlen(text), 'S'); last_msg[0] = 0; load_form(); redraw_all(); TYPE("{HOME}"); }
static bool slot(byte k, byte f, byte row, byte col, byte w) {
    FormSlot s; ioram_get(&s, (const FormSlot*)FORM_SLOTS + k, sizeof(s));
    if (s.field == f && s.row == row && s.col == col && s.width == w) return true;
    say("slot: field "); say_num(s.field); say(" row "); say_num(s.row); say(" col "); say_num(s.col); say(" width "); say_num(s.width); say("\n"); return false;
}
static bool at(byte row, byte col, const char* s) { return !memcmp(fs_screen[row] + col, s, strlen(s)); }
#ifdef ROUND_TRIP
// The form must be the same after saving and reading it again
static byte old_draw[600]; static byte old_slots[64];
static void round_trip(void) {
    byte n = form_n;
    ioram_get(old_slots, (void*)FORM_SLOTS, 64); for (unsigned i = 0; i < 600; i += 100) ioram_get(old_draw + i, (byte*)FORM_DRAW + i, 100);
    static char before[1800]; for (byte r = 0; r < 22; r++) memcpy(before + r * 80, fs_screen[r + 1], 80);
    load_form(); redraw_all(); TYPE("{HOME}");
    EQ(form_n, n); CHECK(!form_lossy); static byte b[100]; ioram_get(b, (void*)FORM_SLOTS, n * 4); CHECK(!memcmp(b, old_slots, n * 4));
    for (byte r = 0; r < 22; r++) { check_info = r; CHECK(!memcmp(before + r * 80, fs_screen[r + 1], 80)); }
}
#endif
