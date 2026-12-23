// run.py: -dFD_ARENA=4300 -dPOOL_BYTES_OVERRIDE=2600
// The main program: things that seldom happen while looking and editing.
#include "edittest.h"

__noinline static void rooms(void) {
    SECTION("the index is full"); setup(5); index.set_storage((Dbf::IndexEntry*)pool, 5); index.build_file(table, 0, "P.64X"); TYPE("{F2}New{SRET}"); EQ(table.record_count(), 6); CHECK(!have_index && !use_index); STR(line(23), "Index full - switched to natural order"); EQ(rec_at(pos), 5); STR(shown(0), "New");
    SECTION("no room to mark a record as deleted"); setup(20); use_index = false; table.attach_work_buffer(pool + 600, 39 * 2 + 5); CHECK(!table.cached()); TYPE("{F4}{DOWN}{F4}{DOWN}{F4}"); STR(line(23), "No room for more changes - save (F6) first"); CHECK(!on_screen("DELETED")); TYPE("{UP}"); CHECK(on_screen("DELETED"));
    SECTION("F5 without an index"); setup(5); have_index = use_index = false; TYPE("{F5}"); EQ(pend_cmd, 0); EQ(ovl_missing & (1 << OVL_STRUCT), 1 << OVL_STRUCT); CHECK(!use_index);
    SECTION("F5 with a search"); setup(10); filtered = true; result_count = 2; result_set(0, 3); result_set(1, 7); pos = 1; ovl_there |= 1 << OVL_SEARCH; TYPE("{F5}"); CHECK(!use_index); EQ(rec_at(pos), 7); TYPE("{F5}"); CHECK(use_index); filtered = false;
}
__noinline static void layouts(void) {
    SECTION("nothing but memo fields"); fd_reset(); static const MF memo[] = {{"M1", 'M', 10, 0}, {"M2", 'M', 10, 0}}; m_begin(memo, 2, 1); m_text("                     "); m_end("M.DBF"); table.open("M.DBF"); table.attach_work_buffer(pool, 500); have_index = use_index = false; pos = 0; redraw_all(); TYPE("{RET}"); STR(line(23), "Memo fields can't be edited here"); CHECK(!table.modified());
    SECTION("list: a column that doesn't fit is left out"); static const MF wide[] = {{"A", 'C', 24, 0}, {"B", 'C', 24, 0}, {"C", 'C', 24, 0}, {"D", 'C', 9, 0}, {"E", 'C', 9, 0}}; m_begin(wide, 5, 0); m_end("W.DBF"); table.open("W.DBF"); table.attach_work_buffer(pool, 500); table.new_record(); table.set_field_text(0, "one"); table.set_field_text(3, "four"); table.write_record(); pos = 0;
    TYPE("{F3}"); CHECK(on_screen("one")); CHECK(!on_screen("four")); static const MF tight[] = {{"A", 'C', 24, 0}, {"B", 'C', 24, 0}, {"C", 'C', 20, 0}, {"DD", 'C', 9, 0}}; m_begin(tight, 4, 0); m_end("X.DBF"); table.open("X.DBF"); table.attach_work_buffer(pool, 500); table.new_record(); table.set_field_text(3, "123456789"); table.write_record(); pos = 0; browse_mode = true; redraw_all(); TYPE("{HOME}"); CHECK(on_screen("1234567")); CHECK(!on_screen("12345678")); browse_mode = false;
    SECTION("file names with capitals"); { char o[17]; name_to_ascii(o, "\xC1\xDA" "AZ\x61\x7A.64X"); STR(o, "AZazAZ.64x"); name_to_petscii(o); STR(o, "\xC1\xDA" "AZ\xC1\xDA.64X"); }
}
int main() { rooms(); layouts(); return finish(HANGS); }
