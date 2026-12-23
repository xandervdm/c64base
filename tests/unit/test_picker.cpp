// run.py: -dFD_ARENA=3400 -dPOOL_BYTES_OVERRIDE=2000
// The file picker (F8 O), and what happens to unsaved changes.
#define MAIN_END 0xd800                      // (no search results here)
#include "filestest.h"

__noinline static void picker(void) {
    SECTION("picker"); fd_reset(); people("A.DBF", 3); people("B.DBF", 4); fd_put("NOT.TXT", "x", 1); fd_put("BAD.DBF", "rubbish", 7); people("C.DBF", 6); begin(); strcpy(cfg_name, "A.DBF"); cfg_dev = 8; startup_open(); redraw_all();
    fs_keys = "{F8}O{DOWN}{DOWN}{DOWN}{DOWN}{DOWN}"; app_loop(); 
    TYPE("{F8}o{DOWN}{RET}"); STR(dbf_name, "B.DBF"); EQ(table.record_count(), 4); CHECK(cfg("8:B.DBF\rDMY\r"));
    TYPE("{F8}O{DOWN}{DOWN}{RET}"); STR(dbf_name, "B.DBF"); CHECK(table.is_open()); STR(line(23), "Not a dBASE III file"); EQ(table.record_count(), 4);
    TYPE("{F8}O{CLR}{UP}{DOWN}{RET}"); STR(dbf_name, "C.DBF"); TYPE("{F8}O{STOP}"); STR(dbf_name, "C.DBF");
    TYPE("{F8}Ot{CLR}a.dbf{RET}"); STR(dbf_name, "A.DBF"); TYPE("{F8}Ot{CLR}nope.dbf{RET}"); STR(dbf_name, "A.DBF"); CHECK(on_screen("Cannot open: 62, FILE NOT FOUND")); TYPE("{F8}Ot{CLR}9:b.dbf{RET}"); STR(dbf_name, "A.DBF"); EQ(dbf_device, 8);
    TYPE("{F8}Od{STOP}"); TYPE("{F8}OD{STOP}"); STR(dbf_name, "A.DBF");
    SECTION("unsaved changes"); TYPE("{RET}{CLR}Q{SRET}{F8}O{STOP}"); CHECK(table.modified()); STR(dbf_name, "A.DBF"); TYPE("{F8}On{DOWN}{RET}"); STR(dbf_name, "B.DBF"); TYPE("{F8}Ot{CLR}a.dbf{RET}"); STR(val(rec_at(0), 0), "Name37"); TYPE("{RET}{CLR}Q{SRET}{F8}Oy{DOWN}{RET}"); TYPE("{F8}Ot{CLR}a.dbf{RET}"); STR(val(rec_at(2), 0), "Q");
    EQ(fd_open_channels(), 2);
}
int main() { picker(); return finish(HANGS); }
