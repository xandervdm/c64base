// run.py: -dFD_ARENA=5200 -dPOOL_BYTES_OVERRIDE=2100
// CBFILE: a table that grows, and saving with a drive that goes off at any moment.
#include "bigfiletest.h"

__noinline static void growing(void) {
    SECTION("a table that grows gets its memory shared out again"); fd_reset(); people("B.DBF", 3); open("B.DBF"); CHECK(!index.paged()); CHECK(table.cached()); word m = index.max_entries();
    for (byte i = 0; i < 60 && table.changes_left(); i++) { table.new_record(); table.set_field_text(0, "n"); if (table.write_record() == Dbf::OK) index.update(table, table.current_record()); }
    TYPE("{F6}{RET}"); CHECK(have_index); CHECK(index.max_entries() != m || index.paged()); EQ(index.count(), table.record_count());
}
__noinline static void failing(void) {
    SECTION("the drive goes off just before the new file gets its name"); fd_reset(); people("B.DBF", 6); open("B.DBF"); long before; { TYPE("{RET}{CLR}Q{SRET}"); long a = fd_ops; do_save(8, false); before = fd_ops - a; }
    bool seen = false; for (byte k = 1; k < 60 && !seen; k++) { check_info = k; fd_reset(); people("B.DBF", 6); open("B.DBF"); TYPE("{RET}{CLR}Q{SRET}"); fd_die_at = fd_ops + before - k; do_save(8, false); if (!table.is_open()) { seen = true; CHECK(!have_index && !use_index); CHECK(!strncmp(last_msg, "Save failed: ", 13)); CHECK(fd_find("DBFSAVE.TMP") != nullptr || fd_find("B.DBF") != nullptr); } fd_power_cycle(); } CHECK(seen);
}
int main() { growing(); failing(); return finish(HANGS); }
