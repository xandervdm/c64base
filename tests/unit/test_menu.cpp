// run.py: -dFD_ARENA=4000 -dPOOL_BYTES_OVERRIDE=2000
// The F8 menu and choosing the index field.
#define MAIN_END 0xd800                      // (no search results here)
#include "filestest.h"

__noinline static void menu(void) {
    SECTION("menu"); fd_reset(); people("A.DBF", 6); begin(); strcpy(cfg_name, "A.DBF"); cfg_dev = 8; startup_open(); redraw_all();
    fs_keys = "?1{RET}{STOP}"; cmd_menu(); EQ(pend_cmd, 0); fs_keys = "x"; cmd_menu(); EQ(pend_cmd, PEND_EXPORT); fs_keys = "F"; cmd_menu(); EQ(pend_cmd, PEND_FORM); fs_keys = "m"; cmd_menu(); EQ(pend_cmd, PEND_MODIFY); fs_keys = "N"; cmd_menu(); EQ(pend_cmd, PEND_NEW); pend_cmd = 0;
    TYPE("{RET}{CLR}Zed{SRET}"); fs_keys = "m"; cmd_menu(); EQ(pend_cmd, 0); fs_keys = "i"; cmd_menu(); STR(line(23), "Save the changes first (F6)"); TYPE("{F6}{RET}");
    TYPE("{F8}D"); CHECK(on_screen("MM/DD/YYYY")); CHECK(cfg("8:A.DBF\rMDY\r")); TYPE("{F8}d"); CHECK(on_screen("DAY: 1990-0")); TYPE("{F8}d"); CHECK(cfg("8:A.DBF\rDMY\r"));
    SECTION("index field"); TYPE("{F8}I{STOP}"); EQ(index.field(), 0); TYPE("{F8}I{DOWN}{RET}"); EQ(index.field(), 2); CHECK(on_screen("Sort AMT")); TYPE("{F8}I{RIGHT}{RET}"); EQ(index.field(), 3); TYPE("{F8}I{DOWN}{DOWN}{RET}"); EQ(index.field(), 0); TYPE("{F8}I{UP}{RET}"); EQ(index.field(), 4); TYPE("{F8}I{LEFT}{LEFT}{LEFT}{RET}"); EQ(index.field(), 0); TYPE("{F8}I{LEFT}{LEFT}{LEFT}{RET}"); EQ(index.field(), 2);
    begin(); strcpy(cfg_name, "A.DBF"); cfg_dev = 8; startup_open(); EQ(index.field(), 2);                      // remembered
    people("A.DBF", 7); begin(); strcpy(cfg_name, "A.DBF"); cfg_dev = 8; startup_open(); EQ(index.field(), 2); EQ(index.count(), 7);   // out of date: built again
    SECTION("index can't be written"); fd_protected = true; TYPE("{F8}I{RET}"); STR(line(23), "Index built, but not saved (disk full or protected?)"); CHECK(have_index && use_index); fd_protected = false; EQ(fd_open_channels(), 2);
}
int main() { menu(); return finish(HANGS); }
