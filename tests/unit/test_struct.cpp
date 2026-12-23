// New tables, and converting every type of value to every other when fields are changed.
#include "dbftest.h"
#include "makedbf.h"
static void silent(word, word) {}
Table t;
static char newrec[300];
static FieldDesc nf[4];
static byte from[4];
static char o[300];

static void def(byte i, const char* name, char type, byte len, byte dec) {
    memset(&nf[i], 0, sizeof(FieldDesc));
    strcpy(nf[i].name, name); nf[i].type = type; nf[i].length = len; nf[i].decimals = dec;
}
// One value 'in' of an old field, converted: the raw text in the new field; *lost
static bool conv(char ot, byte ol, byte od, const char* in, char nt, byte nl, byte nd, const char* out, byte lost) {
    fd_reset();
    MF f = {"A", ot, ol, od};
    m_begin(&f, 1, 1);
    m_text(" ");
    char v[260];
    memset(v, ' ', 255); memcpy(v, in, strlen(in)); v[ol] = 0;
    m_text(v);
    m_end("A.DBF");
    if (t.open("A.DBF") != OK) { say("can't open\n"); return false; }
    def(0, "A", nt, nl, nd); from[0] = 0;
    word l = 99;
    Error e = t.restructure(nf, from, 1, newrec, &l, silent);
    if (e != OK) { say("error "); say_num(e); say("\n"); return false; }
    t.close();
    FakeFile* g = fd_find("A.DBF");
    memcpy(o, g->data + 66, nl); o[nl] = 0;
    if (!strcmp(o, out) && l == lost) return true;
    say("  '"); say(in); say("' gives '"); say(o); say("', lost "); say_num(l); say("\n");
    return false;
}

__noinline static void text(void) {
    SECTION("text");
    CHECK(conv('C', 5, 0, "abc", 'C', 8, 0, "abc     ", 0)); CHECK(conv('C', 5, 0, "abcde", 'C', 3, 0, "abc", 1));
    CHECK(conv('C', 5, 0, "abc", 'C', 3, 0, "abc", 0));      CHECK(conv('C', 5, 0, " abc", 'C', 4, 0, " abc", 0));
    CHECK(conv('C', 5, 0, "", 'C', 3, 0, "   ", 0));
    CHECK(conv('N', 8, 2, "   12.50", 'C', 8, 0, "12.50   ", 0)); CHECK(conv('N', 8, 2, "12345.50", 'C', 4, 0, "1234", 1));
    CHECK(conv('L', 1, 0, "T", 'C', 3, 0, "T  ", 0)); CHECK(conv('L', 1, 0, "?", 'C', 3, 0, "   ", 0));
    date_order = DATE_DMY; CHECK(conv('D', 8, 0, "20200214", 'C', 10, 0, "14/02/2020", 0));
    date_order = DATE_YMD; CHECK(conv('D', 8, 0, "20200214", 'C', 12, 0, "2020-02-14  ", 0));
    date_order = DATE_DMY; CHECK(conv('D', 8, 0, "20200214", 'C', 8, 0, "20200214", 0)); CHECK(conv('D', 8, 0, "20200214", 'C', 9, 0, "20200214 ", 0));
    CHECK(conv('D', 8, 0, "20200214", 'C', 4, 0, "2020", 1)); CHECK(conv('D', 8, 0, "", 'C', 10, 0, "          ", 0));
}
__noinline static void numbers(void) {
    SECTION("numbers");
    CHECK(conv('N', 8, 2, "   12.50", 'N', 10, 3, "    12.500", 0)); CHECK(conv('N', 8, 2, "   12.50", 'N', 8, 0, "      13", 0));
    CHECK(conv('N', 8, 2, "   12.49", 'N', 8, 0, "      12", 0));   CHECK(conv('N', 8, 2, "   12.49", 'N', 8, 1, "    12.5", 0));
    CHECK(conv('N', 8, 2, "  -12.50", 'N', 8, 0, "     -13", 0));   CHECK(conv('N', 8, 2, "   99.95", 'N', 8, 1, "   100.0", 0));
    CHECK(conv('N', 8, 2, "    9.99", 'N', 2, 0, "10", 0));         CHECK(conv('N', 8, 2, "    9.99", 'N', 1, 0, " ", 1));
    CHECK(conv('N', 8, 2, "  -99.99", 'N', 4, 0, "-100", 0));       CHECK(conv('N', 8, 2, "  -99.99", 'N', 3, 0, "   ", 1));
    CHECK(conv('N', 5, 0, "12345", 'N', 4, 0, "    ", 1));          CHECK(conv('N', 5, 0, "", 'N', 8, 2, "        ", 0));
    CHECK(conv('N', 8, 2, "     .50", 'N', 6, 1, "   0.5", 0));     CHECK(conv('N', 8, 2, "    -.50", 'N', 6, 1, "  -0.5", 0));
}
__noinline static void to_numbers(void) {
    CHECK(conv('C', 12, 0, "42", 'N', 6, 1, "  42.0", 0)); CHECK(conv('C', 12, 0, "  42 ", 'N', 6, 0, "    42", 0));
    CHECK(conv('C', 12, 0, "abc", 'N', 6, 0, "      ", 1)); CHECK(conv('C', 12, 0, "4x", 'N', 6, 0, "      ", 1));
    CHECK(conv('C', 12, 0, "1 2", 'N', 6, 0, "      ", 1)); CHECK(conv('C', 12, 0, "-", 'N', 6, 0, "      ", 1));
    CHECK(conv('C', 12, 0, "+7", 'N', 6, 0, "     7", 0)); CHECK(conv('C', 12, 0, "1.2.3", 'N', 6, 1, "      ", 1));
    CHECK(conv('C', 60, 0, "123456789012345678901234567890123456789012345678901234567", 'N', 19, 2, "                   ", 1));
    CHECK(conv('C', 60, 0, "1.23456789012345678901234567890123456789012345", 'N', 19, 15, "  1.234567890123457", 0));
    CHECK(conv('C', 60, 0, "0.99999999999999999999999", 'N', 19, 15, "  1.000000000000000", 0));
    CHECK(conv('C', 60, 0, "9999999999999999999", 'N', 19, 0, "9999999999999999999", 0));
    CHECK(conv('C', 60, 0, "9999999999999999999.5", 'N', 19, 0, "                   ", 1));
    CHECK(conv('D', 8, 0, "20200214", 'N', 8, 0, "20200214", 0)); CHECK(conv('L', 1, 0, "T", 'N', 3, 0, "   ", 1));
}
__noinline static void dates_logical(void) {
    SECTION("dates and yes/no");
    CHECK(conv('C', 12, 0, "14/2/2020", 'D', 8, 0, "20200214", 0)); CHECK(conv('C', 12, 0, "30/2/2020", 'D', 8, 0, "        ", 1));
    CHECK(conv('C', 12, 0, "20200214", 'D', 8, 0, "20200214", 0)); CHECK(conv('N', 8, 0, "20200214", 'D', 8, 0, "20200214", 0));
    CHECK(conv('N', 8, 0, "     123", 'D', 8, 0, "        ", 1)); CHECK(conv('C', 12, 0, "", 'D', 8, 0, "        ", 0));
    CHECK(conv('C', 5, 0, "Yes", 'L', 1, 0, "T", 0)); CHECK(conv('C', 5, 0, "true", 'L', 1, 0, "T", 0));
    CHECK(conv('C', 5, 0, "no", 'L', 1, 0, "F", 0)); CHECK(conv('C', 5, 0, "F", 'L', 1, 0, "F", 0));
    CHECK(conv('C', 5, 0, "maybe", 'L', 1, 0, "?", 1)); CHECK(conv('C', 5, 0, "", 'L', 1, 0, "?", 0));
    CHECK(conv('L', 1, 0, "Y", 'L', 1, 0, "Y", 0));
}
__noinline static void fields(void) {
    SECTION("moving, renaming, adding and removing fields");
    fd_reset(); std_table("A.DBF", 12);
    EQ(t.open("A.DBF"), OK);
    def(0, "HOW", 'L', 1, 0); from[0] = 4; def(1, "NEW", 'C', 3, 0); from[1] = 0xFF;
    def(2, "NAME", 'C', 10, 0); from[2] = 1; def(3, "NEWL", 'L', 1, 0); from[3] = 0xFF;
    word lost;
    EQ(t.restructure(nf, from, 4, newrec, &lost, silent), OK); EQ(lost, 0);
    EQ(t.open("A.DBF"), OK); EQ(t.record_count(), 12); EQ(t.field_count(), 4); EQ(t.hdr.record_bytes, 16);
    EQ(t.hdr.year, 126); EQ(t.hdr.month, 12); EQ(t.hdr.day, 22);
    for (byte i = 0; i < 12; i++) {
        EQ(t.read_record(i), OK);
        const char* r = std_record(i);
        EQ(t.rec_buf[1], r[32]); CHECK(!memcmp(t.rec_buf + 2, "   ", 3)); CHECK(!memcmp(t.rec_buf + 5, r + 6, 10)); EQ(t.rec_buf[15], '?');
    }
    SECTION("what restructure refuses");
    from[0] = 9; EQ(t.restructure(nf, from, 4, newrec, &lost, silent), ERR_VALUE); from[0] = 0;
    EQ(t.restructure(nf, from, 0, newrec, &lost, silent), ERR_TOO_BIG);
    nf[1].length = 0; EQ(t.restructure(nf, from, 4, newrec, &lost, silent), ERR_VALUE); nf[1].length = 3;
    static char w[400]; t.attach_work_buffer(w, 400); t.read_record(0); t.write_record();
    EQ(t.restructure(nf, from, 4, newrec, &lost, silent), ERR_RANGE);
    CHECK(t.is_open()); t.close(); EQ(fd_open_channels(), 0);
}
__noinline static void create(void) {
    SECTION("create");
    fd_reset();
    static const byte date[3] = {126, 1, 2};
    def(0, "NAME", 'C', 20, 0); def(1, "PRICE", 'N', 7, 2); def(2, "MEMO", 'M', 10, 0);
    EQ(t.create("N.DBF", 8, nf, 2, date), OK); EQ(fd_open_channels(), 0);
    EQ(t.open("N.DBF"), OK); EQ(t.record_count(), 0); EQ(t.field_count(), 2); STR(t.field(1).name, "PRICE"); EQ(t.field(1).decimals, 2);
    EQ(t.hdr.day, 2); EQ(t.read_record(0), ERR_RANGE); EQ(t.hdr.version, 3); EQ(fd_find("N.DBF")->len, 98);
    EQ(t.create("N.DBF", 8, nf, 2, date), ERR_FILE); CHECK(t.last_status()[0] == '6'); EQ(fd_find("N.DBF")->len, 98); EQ(fd_open_channels(), 0);
    EQ(t.create("O.DBF", 8, nf, 3, date), OK); EQ(fd_find("O.DBF")->data[0], 0x83);
    EQ(t.create("P.DBF", 8, nf, 0, date), ERR_TOO_BIG); EQ(t.create("P.DBF", 11, nf, 2, date), ERR_FILE);
    fd_protected = true; EQ(t.create("P.DBF", 8, nf, 2, date), ERR_FILE); fd_protected = false;
    EQ(fd_open_channels(), 0);
    // first record of an empty table, on every kind of drive
    static char w[200];
    for (byte k = 0; k < 2; k++) {
        fd_cbm = k;
        t.open("N.DBF"); t.attach_work_buffer(w, 200);
        t.new_record(); EQ(t.set_field_text(0, "First"), OK); EQ(t.set_field_text(1, "3"), OK); EQ(t.write_record(), OK); EQ(t.save(), OK);
        EQ(t.record_count(), k + 1); EQ(t.read_record(k), OK); t.format_field(0, o); STR(o, "First");
        EQ(fd_find("N.DBF")->len, 97 + 28 * (k + 1) + 1);
    }
    t.close();
}
int main() { text(); numbers(); to_numbers(); dates_logical(); fields(); create(); return finish(HANGS); }
