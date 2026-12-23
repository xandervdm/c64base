// run.py: -dFD_ARENA=5600 -dPOOL_BYTES_OVERRIDE=1700
// CBFILE with a big table, whose index stays in its file: opening, saving, packing.
#define TEST_STACK 800
#include "bigfiletest.h"

__noinline static void paged(void) {
    SECTION("a big table opens without an index"); fd_reset(); big("A.DBF", 50); open("A.DBF"); CHECK(index.paged()); CHECK(!have_index); STR(line(23), "Not indexed yet - F5 puts it in order (that can take minutes)"); EQ(fd_find("A.64X") == nullptr, 1);
    TYPE("{F5}"); CHECK(have_index); EQ(index.count(), 50);
    SECTION("saving merges the change into the index"); TYPE("{RET}{CLR}Zed{SRET}{F6}{RET}"); STR(line(23), "Saved, 50 records"); EQ(index.rec_no(49), 39); CHECK(have_index && use_index); EQ(pos, 49);
    SECTION("open again: slow drive, so not in the order of the index"); open("A.DBF"); CHECK(have_index); CHECK(!use_index); STR(line(23), "Natural order: index order (F5) is slow for big tables on this drive"); EQ(index.rec_no(49), 39);
    fd_can_p = true; open("A.DBF"); CHECK(use_index); STR(line(23), "Index loaded");
    SECTION("packing"); TYPE("{F4}{F8}Py"); CHECK(on_screen("Packed and saved, 49 records")); CHECK(have_index); EQ(index.count(), 49);
    SECTION("to another drive"); TYPE("{F6}{CLR}9{RET}"); EQ(dbf_device, 9); CHECK(have_index); CHECK(fd_find("A.64X", 9) != nullptr);
}
int main() { paged(); return finish(HANGS); }
