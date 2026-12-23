// run.py: -dFD_ARENA=4000 -dPOOL_BYTES_OVERRIDE=2300 -dTEST_MAX_RESULTS=4
// F7 and F8 X: stopping, more matches than the list can hold, moving up, files on another drive.
#include "searchtest.h"

int main() {
    setup();
    SECTION("RUN/STOP"); fs_stop_at = 1; TYPE("{F7}{F7}..{SRET}"); STR(line(23), "Search cancelled - showing all records"); CHECK(!filtered); fs_stop_at = 0;
    SECTION("too many matches"); TYPE("{F7}{F7}..{SRET}"); EQ(result_count, 4); CHECK(on_screen("Found more than 4 - these are the first ones")); TYPE("{STOP}");
    SECTION("up through the fields, past the memo"); TYPE("{F7}{F7}{UP}abc{UP}t{UP}{DOWN}{DOWN}{DOWN}{SRET}"); STR(spec[5], "abc"); STR(spec[3], "t"); EQ(result_count, 1); EQ(result_get(0), 0); TYPE("{F7}{F7}{SRET}");
    SECTION("export: stopped"); fs_stop_at = 1; TYPE("{F8}{RET}"); fs_stop_at = 0; STR(line(23), "0 records exported to t.csv");
    SECTION("replaced on another drive"); TYPE("{F8}{CLR}9:x.csv{RET}"); word n = fd_find("X.CSV", 9)->len; s(0, "Smythe"); run_search(); TYPE("{F8}{CLR}9:x.csv{RET}y"); STR(line(23), "1 record exported to x.csv"); CHECK(fd_find("X.CSV", 9)->len < n); clear_search();
    SECTION("no such drive"); TYPE("{F8}{CLR}10:x.csv{RET}"); STR(line(23), "The drive doesn't answer"); EQ(fd_open_channels(), 2);
    SECTION("characters"); table.read_record(1); table.set_field_text(0, "\x9E\x82\xDB"); table.write_record(); TYPE("{F8}{CLR}u{RET}"); { FakeFile* g = fd_find("U"); bool ok = false; for (word i = 0; g && i + 6 < g->len; i++) if (!memcmp(g->data + i, "\xE2\x82\xA7\xC3\xA9?", 6)) ok = true; CHECK(ok); }
    return finish(HANGS);
}
