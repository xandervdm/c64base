// run.py: -dFD_ARENA=6000 -dPOOL_BYTES_OVERRIDE=2300
// The CSV export (F8 X), and records that can't be read.
#include "searchtest.h"

static bool csv(const char* want) {
    FakeFile* g = fd_find("T.CSV");
    bool there = g != nullptr;
    if (!there || g->open_w) return false;
    unsigned n = strlen(want);
    if (g->len != n + 3 || memcmp(g->data, "\xEF\xBB\xBF", 3) || memcmp(g->data + 3, want, n)) {
        for (unsigned i = 3; i < g->len; i++) put_ch(g->data[i] == 10 ? ' ' : g->data[i]);
        return false;
    }
    return true;
}
__noinline static void export_(void) {
    SECTION("export");
    static const char head[] = "NAME,AMT,DAY,OK,MEMO,LONGTEXT\r\n";
    TYPE("{F8}{RET}"); STR(line(23), "7 records exported to t.csv");
    CHECK(csv("NAME,AMT,DAY,OK,MEMO,LONGTEXT\r\n"
        "\"Smith\",10.00,2020-01-01,TRUE,,\"abc\"\r\n\"Smythe\",-10.00,2020-02-15,FALSE,,\"a.b\"\r\n\"smith\",.50,1999-12-31,TRUE,,\"A?C\"\r\n"
        "\"O'Brien\",,,,,\"\"\r\n\"M\xC3\xBCller\",1234.56,2021-01-01,FALSE,,\"a..b\"\r\n\"a \"\"quote\"\"\",0.00,1900-01-01,FALSE,,\" lead\"\r\n"
        "\"Smithsonian\",10.01,2020-01-02,TRUE,,\"=\"\r\n"));
    TYPE("{F8}{RET}n"); STR(line(23), "");                         // exists: not replaced
    s(0, "O'Brien"); run_search(); TYPE("{F8}{RET}y"); CHECK(csv("NAME,AMT,DAY,OK,MEMO,LONGTEXT\r\n\"O'Brien\",,,,,\"\"\r\n")); clear_search();
    TYPE("{F8}{CLR}9:other.csv{RET}"); CHECK(fd_find("OTHER.CSV", 9) != nullptr); TYPE("{F8}{STOP}");
    fd_quota = 1100; TYPE("{F8}{RET}y"); STR(line(23), "Export failed: 72,DISK FULL,00,00"); fd_quota = 6000;
    fd_protected = true; TYPE("{F8}{CLR}q{RET}"); STR(line(23), "Can't write the file: 26,WRITE PROTECT ON,18,00"); fd_protected = false;
    EQ(fd_open_channels(), 2);
}
__noinline static void unreadable(void) {
    SECTION("unreadable records are reported");
    setup(); table.attach_work_buffer(nullptr, 0);
    fd_bad_file = "T.DBF"; fd_bad_at = 225 + 45 * 5 + 3; fd_bad_quiet = true;
    TYPE("{F7}{F7}Sm..{SRET}"); EQ(result_count, 3); CHECK(on_screen("Found 3 - but some records can't be read")); TYPE("{STOP}");
    TYPE("{F7}{F7}zzz{SRET}{STOP}"); TYPE("{F8}{CLR}z{RET}"); CHECK(on_screen("4 records exported - INCOMPLETE"));
    fd_bad_file = nullptr;
}
int main() { setup(); export_(); unreadable(); return finish(HANGS); }
