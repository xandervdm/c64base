// run.py: -dFD_ARENA=6000 -dPOOL_BYTES_OVERRIDE=3000
// F7: every kind of condition, with a small second implementation to compare with; and the
// CSV export (F8 X).
#include "searchtest.h"

__noinline static void text(void) {
    SECTION("text");
    STR(s(0, "Smith"), "02"); STR(s(0, "SMITH"), "02"); STR(s(0, "Smi"), ""); STR(s(0, "Sm.."), "0127"); STR(s(0, "..th"), "02");
    STR(s(0, "..mit.."), "027"); STR(s(0, "Sm?th"), "02"); STR(s(0, "Sm?th.."), "0127"); STR(s(0, "S..n"), "7"); STR(s(0, "s..i..n"), "7");
    STR(s(0, ".."), "01234567"); STR(s(0, "?????"), "02"); STR(s(0, "?.."), "01234567"); STR(s(0, "="), ""); STR(s(5, "="), "3");
    STR(s(0, "/Smith"), "134567"); STR(s(0, "/Sm.."), "3456"); STR(s(5, "/="), "0124567"); STR(s(0, "/"), "01234567");
    STR(s(0, "Smith;O'Brien"), "023"); STR(s(0, "Smith;O'Brien;x"), "023"); STR(s(0, " Smith ; O'Brien "), "023");
    STR(s(0, ">S"), "0127"); STR(s(0, ">=smith"), "0127"); STR(s(0, ">Smith"), "17"); STR(s(0, "<b"), "6"); STR(s(0, "<=O'BRIEN"), "3456");
    STR(s(0, ">=M..<=P"), "35"); STR(s(0, ">=smith..<=smith"), "02"); STR(s(0, "a..e"), ""); STR(s(0, "M\x81ller"), "5"); STR(s(0, "M?ller"), "5");
    STR(s(5, "a..b"), "15"); STR(s(5, "a?b"), "1"); STR(s(5, "lead"), ""); STR(s(5, " lead"), ""); STR(s(5, "..lead"), "6"); STR(s(0, "...."), "01234567");
}
__noinline static void numbers(void) {
    SECTION("numbers");
    STR(s(1, "10"), "0"); STR(s(1, "10.00"), "0"); STR(s(1, "10.0"), "0"); STR(s(1, "+10"), "0"); STR(s(1, ">10"), "457"); STR(s(1, ">=10"), "0457");
    STR(s(1, "<0"), "1"); STR(s(1, "<=0"), "16"); STR(s(1, "-10"), "1"); STR(s(1, "0"), "6"); STR(s(1, ".5"), "2"); STR(s(1, "0.5"), "2");
    STR(s(1, "0..10"), "026"); STR(s(1, "..0"), "16"); STR(s(1, "10.."), "0457"); STR(s(1, "-10..0.5"), "126"); STR(s(1, ">0..<10"), "2"); STR(s(1, ">0..<=10"), "02");
    STR(s(1, "="), "3"); STR(s(1, "/="), "0124567"); STR(s(1, "/10"), "1234567"); STR(s(1, "10;-10"), "01"); STR(s(1, "<0;>1000"), "15");
}
__noinline static void dates(void) {
    SECTION("dates");
    Dbf::date_order = Dbf::DATE_DMY;
    STR(s(2, "1/1/2020"), "0"); STR(s(2, "15/2/2020"), "1"); STR(s(2, "15-2-20"), "1"); STR(s(2, ">31/12/1999"), "01457"); STR(s(2, "1/1/2020..29/2/2020"), "0147");
    STR(s(2, "..1/1/2000"), "26"); STR(s(2, "1/1/2021.."), "5"); STR(s(2, "="), "3"); STR(s(2, "2020-01-02"), "7"); STR(s(2, "/1/1/2020"), "1234567");
    Dbf::date_order = Dbf::DATE_MDY; STR(s(2, "2/15/2020"), "1"); STR(s(2, "1.1.2020..1.2.2020"), "07");
    Dbf::date_order = Dbf::DATE_YMD; STR(s(2, "2020-2-15"), "1"); STR(s(2, "2020.1.1..2020.1.2"), "07");
    Dbf::date_order = Dbf::DATE_DMY;
    SECTION("yes/no"); STR(s(3, "Y"), "0247"); STR(s(3, "t"), "0247"); STR(s(3, "n"), "156"); STR(s(3, "F"), "156"); STR(s(3, "="), "3"); STR(s(3, "/y"), "1356"); STR(s(3, "y;n"), "0124567");
}
__noinline static void typed(void) {
    SECTION("the form");
    for (byte i = 0; i < SPEC_FIELDS; i++) spec[i][0] = 0;
    TYPE("{F7}Sm..{DOWN}>=10{SRET}");
    CHECK(filtered); EQ(result_count, 2); CHECK(on_screen("Found 1/2")); CHECK(on_screen("Smith")); EQ(rec_at(1), 7);
    TYPE("{DOWN}{DOWN}{DOWN}"); EQ(pos, 1); TYPE("{F3}"); CHECK(on_screen("Smithsonian")); TYPE("{F3}{STOP}"); CHECK(!filtered); EQ(rec_at(pos), 7);
    TYPE("{F7}{F7}{SRET}"); CHECK(!filtered); STR(line(23), "No conditions - showing all records");
    TYPE("{F7}{DOWN}abc{SRET}{STOP}"); CHECK(!filtered);
    TYPE("{F7}{DOWN}{CLR}{DOWN}31/2/2020{SRET}{CLR}15/2/2020{SRET}"); CHECK(filtered); EQ(result_count, 1);
    TYPE("{F7}{F7}zzz{SRET}{STOP}"); CHECK(!filtered); EQ(total(), RN);
    SECTION("adding a record while a result is shown"); 
}
// what is in the CSV file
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
int main() {
    setup();
    text(); numbers(); dates(); typed(); export_(); unreadable();
    return finish(HANGS);
}
