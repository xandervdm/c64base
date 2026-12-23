// run.py: -dFD_ARENA=1500
// A small table and its index in memory. Small enough to fit without optimising too: coverage.py
// needs one of those for lines that the optimiser merges with others.
#include "dbftest.h"
#include "makedbf.h"
Table t;
static char work[700];
static IndexEntry store[16];
Index ix(store, 16);
int main() {
    fd_reset(); std_table("A.DBF", 6); EQ(t.open("A.DBF"), OK); EQ(t.attach_work_buffer(work, 700), OK); EQ(ix.build_file(t, 1, "A.64X"), OK);
    static const char* const names[] = {"REC00002X", "A", "REC00003", "ZZ", "REC00000A"};      // to the middle, both ends, and next to an equal one
    static const char* const order[] = {"012345", "501234", "501234", "012345", "051234"};
    for (byte i = 0; i < 5; i++) {
        SECTION("moving record 5"); check_info = i; t.read_record(5); EQ(t.set_field_text(1, names[i]), OK); EQ(t.write_record(), OK); EQ(ix.update(t, 5), OK);
        char seen[7]; for (byte p = 0; p < 6; p++) seen[p] = '0' + (byte)ix.rec_no(p); seen[6] = 0;
        STR(seen, i == 0 ? "012534" : i == 2 ? "012354" : order[i]);
    }
    EQ(t.save(), OK); EQ(ix.save(t, "A.64X"), OK); EQ(t.open("A.DBF"), OK); EQ(ix.load(t, "A.64X"), OK); EQ(ix.count(), 6); t.close();
    return finish(HANGS);
}
