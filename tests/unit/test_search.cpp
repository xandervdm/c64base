// run.py: -dFD_ARENA=6000 -dPOOL_BYTES_OVERRIDE=2300
// F7: every kind of condition, with a small second implementation to compare with.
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
int main() {
    setup();
    text(); numbers(); dates(); typed();
    return finish(HANGS);
}
