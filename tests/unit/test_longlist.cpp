// run.py: -dFD_ARENA=3000 -dPOOL_BYTES_OVERRIDE=1000
// The command line: lists longer than the screen, commands that say no, HELP and CLEAR.
#include "cmdtest.h"

__noinline static void long_lists(void) {
    SECTION("a list longer than the screen"); setup(); m_begin(f, 5, 0); m_end("T.DBF"); table.open("T.DBF"); table.attach_work_buffer(pool, 1000);
    static const byte many = 32; for (byte i = 0; i < many; i++) { table.new_record(); table.set_field_text(4, "7"); EQ(table.write_record(), Dbf::OK); } have_index = false; ovl_there = 1 << OVL_CMD; pos = 0;
    fs_keys = " "; fs_waits = 0; out_clear(); strcpy(cmdline, "list num"); execute(); EQ(fs_waits, 0); CHECK(on_screen("32")); CHECK(!on_screen("   1 "));      // one page further
    fs_keys = "{STOP}"; out_clear(); strcpy(cmdline, "list num"); execute(); CHECK(!on_screen("    32")); CHECK(on_screen("*** Interrupted"));
    SECTION("to a file it scrolls"); c("list num to file x"); CHECK(on_screen("32")); CHECK(fd_find("X.TXT") != nullptr);
    SECTION("RUN/STOP"); fs_stop_at = 5; STR(c("count"), "*** Interrupted"); fs_stop_at = 0;
    SECTION("no room for changes"); STR(c("replace all num with 1"), "32 records replaced"); table.save(); table.attach_work_buffer(pool, 100); STR(c("replace all num with 2"), "*** Buffer full: F6, then REST"); CHECK(table.changes_left() == 0);
}
__noinline static void others(void) {
    SECTION("HELP, CLEAR"); setup(); c("help"); CHECK(on_screen("LIST/DISPLAY")); CHECK(on_screen("UPPER TRIM LEN")); STR(c("clear"), "");
    SECTION("digits that are cut off"); STR(q("val('1.23456')"), "1.2346"); STR(q("val('1.234449')"), "1.2344"); STR(q("val('-0.00005')"), "-0.0001"); STR(q("str(1.999,5,2)"), " 2.00" + 1);
    SECTION("too many"); STR(c("sum num,num,num,num,num,num,num,num,num,num,num,num,num"), "*** Too many");
}
int main() { setup(); long_lists(); others(); return finish(HANGS); }
