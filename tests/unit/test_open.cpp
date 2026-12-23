// run.py: -dFD_ARENA=3400 -dPOOL_BYTES_OVERRIDE=2000
// The program starts: which table it opens.
#define MAIN_END 0xd800                      // (no search results here)
#include "filestest.h"

__noinline static void start(void) {
    SECTION("start with CUSTOMER.DBF");
    fd_reset(); people("CUSTOMER.DBF", 12); begin(); fs_keys = "";
    CHECK(startup_open()); CHECK(table.is_open()); CHECK(have_index && use_index); EQ(index.field(), 0); CHECK(fd_find("CUSTOMER.64X") != nullptr); CHECK(cfg("8:CUSTOMER.DBF\rDMY\r"));
    SECTION("start with the remembered table");
    people("B.DBF", 5); begin(); strcpy(cfg_name, "B.DBF"); cfg_dev = 8; CHECK(startup_open()); STR(dbf_name, "B.DBF"); EQ(table.record_count(), 5);
    SECTION("the remembered table is gone"); begin(); strcpy(cfg_name, "GONE.DBF"); cfg_dev = 8; CHECK(startup_open()); STR(dbf_name, "CUSTOMER.DBF"); CHECK(cfg("8:CUSTOMER.DBF\rDMY\r"));
    begin(); strcpy(cfg_name, "B.DBF"); cfg_dev = 10; CHECK(startup_open()); STR(dbf_name, "CUSTOMER.DBF");
    SECTION("nothing there: the picker"); fd_reset(); begin(); fd_put("TEXT", "x", 1, 'S'); people("ZZ.DBF", 3); fs_keys = "{RET}"; CHECK(startup_open()); STR(dbf_name, "ZZ.DBF"); EQ(fs_waits, 0);
}
int main() { start(); return finish(HANGS); }
