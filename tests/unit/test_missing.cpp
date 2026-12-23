// run.py: -dFD_ARENA=2600 -dPOOL_BYTES_OVERRIDE=2000
// CBFILE: tables that can't be read or opened.
#include "bigfiletest.h"

__noinline static void failing(void) {
    SECTION("records that can't be read"); fd_reset(); people("B.DBF", 6); begin(); strcpy(cfg_name, "B.DBF"); cfg_dev = 8; fd_bad_file = "B.DBF"; fd_bad_at = 193 + 37 * 4; startup_open(); CHECK(!have_index); STR(line(23), "No index: a record can't be read. Natural order only"); fd_bad_file = nullptr;
    SECTION("a record that is too long"); static const MF wide[] = {{"A", 'C', 254, 0}, {"B", 'C', 254, 0}, {"C", 'C', 254, 0}, {"D", 'C', 254, 0}, {"E", 'C', 254, 0}}; m_begin(wide, 5, 0); m_end("W.DBF"); begin(); CHECK(!open_named("W.DBF", 8)); CHECK(!strcmp(last_msg, "Record too long or too many fields"));
    SECTION("no field with NAME: the first one"); static const MF plain[] = {{"NOTE", 'M', 10, 0}, {"TOWN", 'C', 8, 0}}; m_begin(plain, 2, 0); m_end("P.DBF"); open("P.DBF"); EQ(index.field(), 1);
}
int main() { failing(); return finish(HANGS); }
