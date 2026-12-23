// Typing values into fields and showing them: set_field_text, get_field, format_field; and
// what open() accepts and refuses.
#include "dbftest.h"
#include "makedbf.h"
static Table t;
static char o[260];

static bool num(byte f, const char* in, const char* stored) {
    t.new_record();
    Error e = t.set_field_text(f, in);
    if (!stored) return e == ERR_VALUE;
    const FieldDesc& d = t.field(f);
    memcpy(o, t.rec_buf + t.field_offset[f], d.length); o[d.length] = 0;
    if (e == OK && !strcmp(o, stored)) return true;
    say("  '"); say(in); say("' gives "); say_num(e); say(" '"); say(o); say("'\n");
    return false;
}

static FakeFile* g;
static char copy[600];
static unsigned full;

__noinline static void open_and_show() {
    static const MF f[] = {{"N5", 'N', 5, 0}, {"N82", 'N', 8, 2}, {"N1915", 'N', 19, 15}, {"N19", 'N', 19, 0},
        {"N1", 'N', 1, 0}, {"C10", 'C', 10, 0}, {"D", 'D', 8, 0}, {"L", 'L', 1, 0}, {"M", 'M', 10, 0}, {"F", 'F', 8, 2}, {"C1", 'C', 1, 0}};
    fd_reset();
    m_begin(f, 11, 1);
    m_text("    12   -3.50                   ");  // flag, N5, N82, N1915
    m_text("                  7");                // N19
    m_text("9");
    m_text("  Hi there20201231?");
    m_text("         5    1.25Z");
    m_end("T.DBF");
    SECTION("open and show");
    EQ(t.open("T.DBF"), OK);
    EQ(t.record_count(), 1); EQ(t.field_count(), 11); EQ(t.current_record(), 0);
    t.format_field(0, o); STR(o, "12"); t.format_field(1, o); STR(o, "-3.50");
    t.format_field(2, o); STR(o, ""); t.format_field(3, o); STR(o, "7"); t.format_field(4, o); STR(o, "9");
    t.format_field(5, o); STR(o, "  Hi there"); t.format_field(6, o); STR(o, "31/12/2020");
    t.format_field(7, o); STR(o, ""); t.format_field(9, o); STR(o, "1.25"); t.format_field(10, o); STR(o, "Z");
    t.get_field(6, o); STR(o, "20201231"); t.get_field(99, o); STR(o, "");
    EQ(t.find_field("n82"), 1); EQ(t.find_field("N8"), -1); EQ(t.find_field("N822"), -1); EQ(t.find_field(""), -1);

}

__noinline static void integers() {
    SECTION("numbers");
    CHECK(num(0, "12", "   12")); CHECK(num(0, " 12 ", "   12")); CHECK(num(0, "+12", "   12"));
    CHECK(num(0, "-12", "  -12")); CHECK(num(0, "", "     ")); CHECK(num(0, "99999", "99999"));
    CHECK(num(0, "-9999", "-9999")); CHECK(num(0, "0", "    0")); CHECK(num(0, "12.", "   12")); CHECK(num(1, "12.", "   12.00")); CHECK(num(1, "99999.", "99999.00")); CHECK(num(1, "-5.", "   -5.00")); CHECK(num(1, "100000.", nullptr));
    CHECK(num(0, "12.0", "   12")); CHECK(num(0, "12.000000", "   12"));
    CHECK(num(0, "100000", nullptr)); CHECK(num(0, "-10000", nullptr)); CHECK(num(0, "1.5", nullptr));
    CHECK(num(0, "abc", nullptr)); CHECK(num(0, "1 2", nullptr)); CHECK(num(0, "1a", nullptr)); CHECK(num(0, "-", nullptr));
    CHECK(num(0, "+", nullptr)); CHECK(num(0, ".", nullptr)); CHECK(num(0, "--1", nullptr)); CHECK(num(0, "1-", nullptr));
    CHECK(num(0, "1..2", nullptr)); CHECK(num(0, "1,5", nullptr));
}

__noinline static void decimals() {
    CHECK(num(1, "3", "    3.00")); CHECK(num(1, "3.5", "    3.50")); CHECK(num(1, "3.55", "    3.55"));
    CHECK(num(1, "3.550", "    3.55")); CHECK(num(1, "3.555", nullptr)); CHECK(num(1, ".5", "     .50"));
    CHECK(num(1, "99999.99", "99999.99")); CHECK(num(1, "100000", nullptr)); CHECK(num(1, "-9999.99", "-9999.99"));
    CHECK(num(1, "-99999", nullptr)); CHECK(num(1, "0.00", "    0.00")); CHECK(num(1, "00001.5", "00001.50"));
}

__noinline static void wide_numbers() {
    CHECK(num(2, "1.5", "  1.500000000000000")); CHECK(num(2, "999", "999.000000000000000")); CHECK(num(2, "1000", nullptr));
    CHECK(num(2, "9999999999999999999", nullptr)); CHECK(num(2, "-99.123456789012345", "-99.123456789012345"));
    CHECK(num(2, "0.1234567890123456", nullptr));
    CHECK(num(3, "1234567890123456789", "1234567890123456789")); CHECK(num(3, "12345678901234567890", nullptr));
    CHECK(num(3, "111111111111111111111111111111111111111111111111111111", nullptr));
    CHECK(num(4, "5", "5")); CHECK(num(4, "-5", nullptr)); CHECK(num(4, "55", nullptr));
    CHECK(num(9, "2", "    2.00"));
}

__noinline static void refused() {
    SECTION("nothing changes in the record if a value is refused");
    t.new_record(); t.set_field_text(1, "7.25"); t.set_field_text(1, "x"); t.format_field(1, o); STR(o, "7.25");
    t.set_field_text(6, "1/2/2003"); t.set_field_text(6, "31/2/2003"); t.format_field(6, o); STR(o, "01/02/2003");
    t.set_field_text(5, "abc"); EQ(t.set_field_text(5, "12345678901"), ERR_VALUE); t.format_field(5, o); STR(o, "abc");

}

__noinline static void other_types() {
    SECTION("other types");
    EQ(t.set_field_text(5, "1234567890"), OK); t.format_field(5, o); STR(o, "1234567890");
    EQ(t.set_field_text(5, "  x y  "), OK); t.format_field(5, o); STR(o, "x y");
    EQ(t.set_field_text(5, ""), OK); t.format_field(5, o); STR(o, "");
    EQ(t.set_field_text(6, ""), OK); t.format_field(6, o); STR(o, "");
    static const char* const yes[] = {"y", "Y", "t", "T"}; static const char* const no[] = {"n", "N", "f", "F"};
    for (byte i = 0; i < 4; i++) {
        EQ(t.set_field_text(7, yes[i]), OK); EQ(t.rec_buf[t.field_offset[7]], 'T'); t.format_field(7, o); STR(o, "Y");
        EQ(t.set_field_text(7, no[i]), OK);  EQ(t.rec_buf[t.field_offset[7]], 'F'); t.format_field(7, o); STR(o, "N");
    }
    EQ(t.set_field_text(7, ""), OK); EQ(t.rec_buf[t.field_offset[7]], '?');
    EQ(t.set_field_text(7, "x"), ERR_VALUE); EQ(t.set_field_text(7, "yes"), ERR_VALUE);
    EQ(t.set_field_text(8, "1"), ERR_READONLY); EQ(t.set_field_text(11, "1"), ERR_RANGE);
    t.set_deleted(true); CHECK(t.is_deleted()); t.set_deleted(false); CHECK(!t.is_deleted());
    t.close(); EQ(fd_open_channels(), 0);

}

__noinline static void bad_files() {
    SECTION("files that aren't good tables");
    EQ(t.open("NO.DBF"), ERR_FILE); EQ(fd_open_channels(), 0); STR(t.last_status(), "62, FILE NOT FOUND,00,00");
    EQ(t.open("T.DBF", 11), ERR_FILE); EQ(fd_open_channels(), 0); CHECK(!t.is_open());
    fd_put("TXT", "This is a text and not a table, but it is long enough to be a header.....", 73);
    EQ(t.open("TXT"), ERR_FORMAT); EQ(fd_open_channels(), 0);
    fd_put("EMPTY", "", 0);
    CHECK(t.open("EMPTY") != OK); EQ(fd_open_channels(), 0);
}

__noinline static void cut_files() {
    // cut the good file at every length: must never be accepted with rubbish, crash or hang
    g = fd_find("T.DBF");
    full = g->len; memcpy(copy, g->data, full);
    for (unsigned n = 0; n <= full; n++) {
        fd_reset(); fd_put("T.DBF", copy, n);
        check_info = n;
        Error e = t.open("T.DBF");
        if (n < 384) CHECK(e != OK);                    // header not complete
        if (n >= full - 1) EQ(e, OK);
        if (e == OK && n < full - 1) EQ(t.read_record(0), ERR_FILE);
        t.close();
        EQ(fd_open_channels(), 0);
    }
}

__noinline static void damaged() {
    // damaged headers
    static const byte at[8]   = {0, 0, 8, 10, 10, 11, 6, 5};
    static const byte val[8]  = {0x83, 0x04, 10, 1, 40, 4, 1, 0xFF};
    static const byte want[8] = {OK, ERR_FORMAT, ERR_FORMAT, ERR_FORMAT, ERR_FORMAT, ERR_TOO_BIG, ERR_FORMAT, ERR_FORMAT};
    for (byte i = 0; i < 8; i++) {
        fd_reset(); fd_put("T.DBF", copy, full);
        g = fd_find("T.DBF");
        char* gd = g->data;
        gd[at[i]] = val[i];
        if (i == 2) gd[9] = 0;
        check_info = i;
        EQ(t.open("T.DBF"), want[i]);
        t.close(); EQ(fd_open_channels(), 0);
    }
}

int main() {
    open_and_show();
    integers();
    decimals();
    wide_numbers();
    refused();
    other_types();
    bad_files();
    cut_files();
    damaged();
    return finish(HANGS);
}
