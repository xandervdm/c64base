// Dates and field definitions of the dbf library: everything that needs no drive.
#include "dbftest.h"

static char ymd[12], out[12];
static bool p(const char* s) { memset(ymd, '#', 12); return parse_date(s, (byte)strlen(s), ymd); }

static bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }
static const byte mdays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

static void two(char* d, int v) { d[0] = '0' + v / 10; d[1] = '0' + v % 10; }

int main() {
    SECTION("typed dates");
    date_order = DATE_DMY;
    CHECK(p("14/2/2020"));   STR(ymd, "20200214");
    CHECK(p("14.2.2020"));   STR(ymd, "20200214");
    CHECK(p("14-2-2020"));   STR(ymd, "20200214");
    CHECK(p("  1/1/2000  ")); STR(ymd, "20000101");
    CHECK(p("20200214"));    STR(ymd, "20200214");
    CHECK(p("2020-02-14"));  STR(ymd, "20200214");
    CHECK(p("2020-2-4"));    STR(ymd, "20200204");
    CHECK(p("1/1/00"));      STR(ymd, "20000101");
    CHECK(p("1/1/29"));      STR(ymd, "20290101");
    CHECK(p("1/1/30"));      STR(ymd, "19300101");
    CHECK(p("31/12/99"));    STR(ymd, "19991231");
    date_order = DATE_MDY;
    CHECK(p("2/14/2020"));   STR(ymd, "20200214");
    CHECK(!p("14/2/2020"));
    CHECK(p("2020-02-14"));  STR(ymd, "20200214");
    date_order = DATE_YMD;
    CHECK(p("20-2-14"));     STR(ymd, "20200214");
    CHECK(p("85/12/31"));    STR(ymd, "19851231");
    CHECK(!p("14-2-2020"));

    SECTION("not dates");
    static const char* const bad[] = {
        "", " ", "1", "1/1", "1/1/", "/1/1/2000", "1//2000", "1/1/1/2000", "a/1/2000", "1/1/200",
        "1/1/20000", "1/1/2", "0/1/2000", "1/0/2000", "32/1/2000", "1/13/2000", "31/4/2000",
        "31/6/2000", "31/9/2000", "31/11/2000", "30/2/2000", "29/2/2001", "29/2/1900", "29/2/2100",
        "001/1/2000", "1/001/2000", "2020021", "202002144", "1 1 2000", "1/1/20 0", "-1/1/2000",
        "20201301", "20200230", "2000/1", "////", "1/1/2000x", "99999999", "00000000", "1:1:2000"
    };
    date_order = DATE_DMY;
    for (byte i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) { check_info = i; CHECK(!p(bad[i])); }

    SECTION("every day, all orders: format, then parse");
    // years at the edges of the leap year rules and of the centuries
    static const int years[] = {1800, 1899, 1900, 1904, 1930, 1999, 2000, 2001, 2004, 2029, 2100, 2400, 9999};
    for (byte o = 0; o < 3; o++) {
        date_order = o;
        for (byte yi = 0; yi < 13; yi++) {
            int y = years[yi];
            for (byte m = 1; m <= 12; m++) {
                byte last = mdays[m - 1] + (m == 2 && leap(y) ? 1 : 0);
                for (byte d = 1; d <= last + 1; d++) {
                    char in[9];
                    two(in, y / 100); two(in + 2, y % 100); two(in + 4, m); two(in + 6, d); in[8] = 0;
                    format_date(in, out);
                    check_info = y * 10000L + m * 100 + d;
                    bool ok = p(out);
                    if (d <= last) { if (!ok || strcmp(ymd, in)) CHECK(false); else checks++; }
                    else if (ok) CHECK(false);
                    else checks++;
                }
            }
        }
    }
    date_order = DATE_DMY; format_date("20200214", out); STR(out, "14/02/2020"); STR(date_pattern(), "DD/MM/YYYY");
    date_order = DATE_MDY; format_date("20200214", out); STR(out, "02/14/2020"); STR(date_pattern(), "MM/DD/YYYY");
    date_order = DATE_YMD; format_date("20200214", out); STR(out, "2020-02-14"); STR(date_pattern(), "YYYY-MM-DD");

    SECTION("field definitions");
    struct Def { const char* name; char type; byte len, dec; bool ok; };
    static const Def defs[] = {
        {"A", 'C', 1, 0, true}, {"A", 'C', 254, 0, true}, {"A", 'C', 0, 0, false}, {"A", 'C', 255, 0, false},
        {"A", 'C', 10, 1, false}, {"ABCDEFGHIJ", 'C', 10, 0, true}, {"A_1", 'C', 10, 0, true},
        {"1A", 'C', 10, 0, false}, {"_A", 'C', 10, 0, false}, {"", 'C', 10, 0, false}, {"a", 'C', 10, 0, false},
        {"A B", 'C', 10, 0, false}, {"A-B", 'C', 10, 0, false},
        {"A", 'N', 1, 0, true}, {"A", 'N', 19, 0, true}, {"A", 'N', 20, 0, false}, {"A", 'N', 0, 0, false},
        {"A", 'N', 19, 15, true}, {"A", 'N', 19, 16, false}, {"A", 'N', 3, 1, true}, {"A", 'N', 2, 1, false},
        {"A", 'N', 5, 3, true}, {"A", 'N', 5, 4, false}, {"A", 'N', 1, 1, false},
        {"A", 'D', 8, 0, true}, {"A", 'D', 10, 0, false}, {"A", 'L', 1, 0, true}, {"A", 'L', 2, 0, false},
        {"A", 'M', 10, 0, true}, {"A", 'M', 9, 0, false}, {"A", 'F', 10, 0, false}, {"A", 'X', 10, 0, false}
    };
    static FieldDesc f[3];
    for (byte i = 0; i < sizeof(defs) / sizeof(Def); i++) {
        memset(f, 0, sizeof(f));
        strcpy(f[0].name, defs[i].name);
        f[0].type = defs[i].type; f[0].length = defs[i].len; f[0].decimals = defs[i].dec;
        check_info = i;
        EQ(check_field(f[0]) == OK, defs[i].ok);
    }
    memset(f, 0, sizeof(f));
    strcpy(f[0].name, "AB"); f[0].type = 'L'; f[0].length = 1;
    f[0].name[5] = 'X';                                 // rubbish after the name's end
    EQ(check_field(f[0]), ERR_VALUE);
    f[0].length = 254; f[1].length = 254; f[2].length = 254;
    EQ(record_length(f, 0), 1);
    EQ(record_length(f, 3), 763);
    return finish(HANGS);
}
