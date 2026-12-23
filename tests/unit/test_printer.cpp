// run.py: -dFD_PAPER=256 -dFD_ARENA=3000 -dPOOL_BYTES_OVERRIDE=1000
// The command line: LIST ... TO PRINT.
#include "cmdtest.h"

__noinline static void printing(void) {
    SECTION("TO PRINT"); setup(); fd_printer = true;
    c("list off name, num for num<3 to print");
    CHECK(strstr(fd_paper, "\xD3" "MITH") != nullptr); CHECK(strstr(fd_paper, "\xCA" "ONES") != nullptr); CHECK(strstr(fd_paper, "\n") == nullptr); CHECK(strstr(fd_paper, "BROWN") == nullptr); EQ(fd_open_channels(), 2);
    fd_paper_n = 0; table.read_record(0); table.set_field_text(0, "M\x81ller"); table.write_record(); c("list off name record 1 to print"); CHECK(strstr(fd_paper, "\xCD?LLER") != nullptr);
    SECTION("no printer"); fd_printer = false; c("list to print"); CHECK(on_screen("*** No printer")); EQ(fd_open_channels(), 2);
}
int main() { setup(); printing(); return finish(HANGS); }
