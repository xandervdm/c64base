// run.py: -dFD_ARENA=3400 -dPOOL_BYTES_OVERRIDE=2100
// Saving with the main program: all of it, in place, to another drive, a full disk.
#define MAIN_END 0xd800                      // (no search results here)
#include "filestest.h"

__noinline static void saving(void) {
    SECTION("save"); fd_reset(); people("A.DBF", 6); begin(); strcpy(cfg_name, "A.DBF"); cfg_dev = 8; startup_open(); redraw_all();
    TYPE("{RET}{CLR}Zed{SRET}{F6}{STOP}"); CHECK(table.modified()); TYPE("{F6}{RET}"); CHECK(!table.modified()); STR(line(23), "Saved, 6 records"); STR(val(rec_at(pos), 0), "Zed"); EQ(pos, 5);
    TYPE("{F6}{CLR}7{RET}"); STR(line(23), "Drive must be 8 to 30"); TYPE("{F2}New{SRET}{F6}{CLR}9{RET}"); EQ(dbf_device, 9); CHECK(on_screen("9:a.dbf")); CHECK(cfg("9:A.DBF\rDMY\r")); CHECK(fd_find("A.64X", 9) != nullptr);
    TYPE("{F8}S{CLR}8{RET}"); EQ(dbf_device, 8); EQ(table.record_count(), 7);
    SECTION("in place"); fd_cbm = true; TYPE("{RET}{CLR}Aa{SRET}{F6}{RET}"); STR(line(23), "Saved, 7 records (changes written in place)"); STR(val(rec_at(pos), 0), "Aa"); fd_cbm = false;
    SECTION("a full disk"); TYPE("{RET}{CLR}Ab{SRET}"); fd_quota = 1200; TYPE("{F6}{RET}"); CHECK(on_screen("Save failed: 72,DISK FULL")); CHECK(table.modified()); STR(val(rec_at(pos), 0), "Ab"); fd_quota = 3400; TYPE("{F6}{RET}"); CHECK(!table.modified()); CHECK(have_index);
}
int main() { saving(); return finish(HANGS); }
