// run.py: -dFD_ARENA=6000 -dPOOL_BYTES_OVERRIDE=3000
// F7: the results come in the order of the index, whether the table is in memory or not.
#include "searchtest.h"

static void nothing(byte, word, word) {}
__noinline static void ordered(void) {                 // results come in index order
    SECTION("in the order of the index"); setup();
    index.build_file(table, 0, "T.64X", pool, 720, nothing); have_index = use_index = true;
    for (byte k = 0; k < 2; k++) {                      // in memory, then read from the drive
        check_info = k; EQ(table.cached(), k == 0);
        STR(s(0, ".."), "64530271"); STR(s(0, "/Sm.."), "6453"); STR(s(1, ">5"), "4507"); STR(s(0, "Smythe"), "1"); STR(s(0, "zz"), "");
        use_index = false; STR(s(0, "/Sm.."), "3456"); use_index = true;
        table.attach_work_buffer(pool + 720, 150);
    }
}
int main() { ordered(); return finish(HANGS); }
