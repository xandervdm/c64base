// run.py: -dFD_ARENA=3400 -dPOOL_BYTES_OVERRIDE=2100
// Packing with the main program, and leaving it with unsaved changes.
#define MAIN_END 0xd800                      // (no search results here)
#include "filestest.h"

__noinline static void packing(void) {
    SECTION("pack"); fd_reset(); people("A.DBF", 7); begin(); strcpy(cfg_name, "A.DBF"); cfg_dev = 8; startup_open(); redraw_all();
    TYPE("{HOME}{F4}{DOWN}{DOWN}{F4}{F8}Pn"); EQ(table.record_count(), 7); TYPE("{F8}Py"); EQ(table.record_count(), 5); STR(line(23), "Packed and saved, 5 records"); EQ(index.count(), 5); for (byte i = 0; i < 5; i++) { table.read_record(i); CHECK(!table.is_deleted()); }
    TYPE("{F3}{F6}{RET}"); CHECK(browse_mode); CHECK(on_screen("Page 1 of 1")); TYPE("{F3}");
    SECTION("quit asks"); TYPE("{RET}{CLR}Ac{SRET}"); fs_keys = "{STOP}"; CHECK(!confirm_discard()); fs_keys = "n"; CHECK(confirm_discard()); fs_keys = "y"; CHECK(confirm_discard()); CHECK(!table.modified()); fs_keys = ""; CHECK(confirm_discard());
}
int main() { packing(); return finish(HANGS); }
