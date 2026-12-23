// ovl_search.cpp - overlay CBSEARCH: Q&A style "retrieve spec" searching.
//
// The search form is the record form with conditions typed into the fields.
// All filled-in fields must match (AND). Per field:
//   Smith          equal (case-insensitive)           =      field is empty
//   Sm..  ..ith    ".." = any characters, ? = one     /x     NOT x
//   >100  <=5      compare (numbers, dates, text)     a;b    a OR b
//   10..20         range (numbers and dates; text: >=A..<=M)
// Dates are typed in the date order setting (F8, D), logical fields as Y or N.
//
// HOW A SEARCH RUNS. The conditions are kept as typed, in spec[field]. cmd_search()
// lets the user fill them in, run_search() goes through the records and tests each one
// with test_field(), and the numbers of those that match go into the result list
// (result_set). After that "filtered" is true, and total(), rec_at() and pos_of() in
// main.cpp use the list instead of the whole table.
//
// HOW A CONDITION IS TAKEN APART, from the outside in:
//
//   test_field     splits at ";" : one of the alternatives must match
//   test_alt       "/" (not), "=" (empty), yes/no fields, and ranges with ".."
//   compare_one    one comparison, as numbers or as text
//   wild           text with ".." and "?"
//
// Each has a parameter 'ok' that becomes false if the text makes no sense for the
// field, so that the user can be told.
//
// The second half of the file is the CSV export (F8 X). It has nothing to do with
// searching; this overlay just had room.
// READING GUIDE. wild() is a small and complete pattern matcher, worth knowing. run_search() shows
// how to keep the user informed and in control during a long job. ob_put() shows why output is
// collected before it is written, and ob_char() how text is turned into UTF-8.
#include "app.h"
#include <string.h>
#include <stdlib.h>
#include <c64/kernalio.h>
#include <c64/memmap.h>

#pragma data(ostamp2)
__export const char ovl2_stamp[] = BUILD_STAMP;

#pragma code(ocode2)
#pragma data(odata2)
#pragma optimize(size, outline)

// Capital letter.
static char upc(char c) {
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

// ---- Values ------------------------------------------------------------------

// Leading decimal digits as a number (instead of atol, which would be linked
// into the resident program)
static long num_of(const char* s) {
    // (up to 9 digits fit in a long; a date has 8)
    long v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return v;
}

// Parse a number with up to 'dec' decimals into a long scaled by 10^dec: with 2
// decimals "12.5" becomes 1250. So amounts are compared exactly, without floating
// point.
static bool parse_num(const char* s, byte len, byte dec, long& out) {
    byte i = 0;
    bool neg = false;
    while (i < len && s[i] == ' ') i++;
    if (i < len && (s[i] == '-' || s[i] == '+')) { neg = s[i] == '-'; i++; }
    long v = 0;
    // digits: how many there were at all; fd: how many after the point
    byte digits = 0, fd = 0;
    while (i < len && s[i] >= '0' && s[i] <= '9') { v = v * 10 + (s[i] - '0'); i++; digits++; }
    if (i < len && s[i] == '.') {
        i++;
        while (i < len && s[i] >= '0' && s[i] <= '9') {
            if (fd < dec) { v = v * 10 + (s[i] - '0'); fd++; }
            i++; digits++;
        }
    }
    while (i < len && s[i] == ' ') i++;
    if (i != len || digits == 0) return false;
    while (fd < dec) { v *= 10; fd++; }
    out = neg ? -v : v;
    return true;
}

// A typed date (in the date order setting) -> YYYYMMDD as a number
static bool parse_date(const char* s, byte len, long& out) {
    char ymd[9];
    if (!Dbf::parse_date(s, len, ymd)) return false;
    out = num_of(ymd);
    return true;
}

// The field's value from rec_buf as a comparable number (N, F, D)
static bool field_num(byte f, long& out) {
    const Dbf::FieldDesc& fd = table.field(f);
    table.get_field(f, buf);
    byte len = (byte)strlen(buf);
    if (!len) return false;
    if (fd.type == 'D') {
        if (len != 8) return false;
        out = num_of(buf);
        return true;
    }
    return parse_num(buf, len, fd.decimals, out);
}

// A condition value typed by the user, as a number for this field
static bool value_num(byte f, const char* s, byte len, long& out) {
    const Dbf::FieldDesc& fd = table.field(f);
    if (fd.type == 'D') return parse_date(s, len, out);
    return parse_num(s, len, fd.decimals, out);
}

// Is the field compared as a number (dates too: YYYYMMDD)?
static bool is_numeric(byte f) {
    char t = table.field(f).type;
    return t == 'N' || t == 'F' || t == 'D';
}

// ---- Text matching ---------------------------------------------------------------

// Case-insensitive match of text t against a pattern p of length pl, where ".." matches
// any characters and '?' matches one character. At a ".." its place is remembered
// (star_p, star_t); when a later character doesn't match, we go back there and let the
// ".." take in one character more.
static bool wild(const char* p, byte pl, const char* t) {
    // pi, ti: where we are in the pattern and in the text; star_p, star_t: see above (-1: no ".."
    // yet)
    byte pi = 0, ti = 0;
    int star_p = -1, star_t = 0;
    byte tl = (byte)strlen(t);
    while (ti < tl) {
        if (pi + 1 < pl && p[pi] == '.' && p[pi + 1] == '.') {
            star_p = pi + 2;
            star_t = ti;
            pi += 2;
        } else if (pi < pl && (p[pi] == '?' || upc(p[pi]) == upc(t[ti]))) {
            pi++;
            ti++;
        } else if (star_p >= 0) {
            pi = (byte)star_p;
            ti = ++star_t;
        } else {
            return false;
        }
    }
    while (pi + 1 < pl && p[pi] == '.' && p[pi + 1] == '.') pi += 2;
    return pi == pl;
}

// Compare without looking at capitals: -1, 0 or 1. b has the length bl.
static int text_cmp(const char* a, const char* b, byte bl) {
    byte i = 0;
    for (;;) {
        char ca = upc(a[i]);
        char cb = i < bl ? upc(b[i]) : 0;
        if (ca != cb) return ca < cb ? -1 : 1;
        if (!ca) return 0;
        i++;
    }
}

// ---- Conditions --------------------------------------------------------------------

// the five comparisons: = < <= > >=
enum { OP_EQ, OP_LT, OP_LE, OP_GT, OP_GE };

// Read an optional comparison operator at s; returns its length
static byte read_op(const char* s, byte len, byte& op) {
    op = OP_EQ;
    if (len >= 2 && s[0] == '>' && s[1] == '=') { op = OP_GE; return 2; }
    if (len >= 2 && s[0] == '<' && s[1] == '=') { op = OP_LE; return 2; }
    if (len >= 1 && s[0] == '>') { op = OP_GT; return 1; }
    if (len >= 1 && s[0] == '<') { op = OP_LT; return 1; }
    return 0;
}

// Is the outcome c of a comparison (-1, 0, 1) what the operator asks for?
static bool apply(int c, byte op) {
    switch (op) {
    case OP_LT: return c < 0;
    case OP_LE: return c <= 0;
    case OP_GT: return c > 0;
    case OP_GE: return c >= 0;
    }
    return c == 0;
}

// One comparison "op value" against the field. 'ok' = false if the value
// can't be understood.
static bool compare_one(byte f, byte op, const char* s, byte len, bool& ok) {
    ok = true;
    if (is_numeric(f)) {
        // want: the value typed by the user; have: the one in the record
        long want, have;
        if (!value_num(f, s, len, want)) { ok = false; return false; }
        if (!field_num(f, have)) return false;          // empty never compares
        return apply(have < want ? -1 : (have > want ? 1 : 0), op);
    }
    table.get_field(f, buf);
    return apply(text_cmp(buf, s, len), op);
}

// Find ".." in s (for ranges); returns its index or -1
static int find_dots(const char* s, byte len) {
    for (byte i = 0; i + 1 < len; i++)
        if (s[i] == '.' && s[i + 1] == '.') return i;
    return -1;
}

// Test one alternative (between ';') against field f
static bool test_alt(byte f, const char* s, byte len, bool& ok) {
    ok = true;
    while (len && *s == ' ') { s++; len--; }
    while (len && s[len - 1] == ' ') len--;

    // neg: there was a "/": turn the answer round at the end
    bool neg = false;
    if (len && *s == '/') { neg = true; s++; len--; }

    // r: does it match?
    bool r;
    char type = table.field(f).type;
    if (len == 1 && *s == '=') {
        table.get_field(f, buf);
        r = buf[0] == 0 || (type == 'L' && buf[0] == '?');
    } else if (type == 'L') {
        char c = len ? upc(*s) : 0;
        table.get_field(f, buf);
        char v = upc(buf[0]);
        bool want = (c == 'Y' || c == 'T');
        if (!(c == 'Y' || c == 'T' || c == 'N' || c == 'F') || len != 1) { ok = false; return false; }
        r = want ? (v == 'T' || v == 'Y') : (v == 'F' || v == 'N');
    } else {
        // In a number or a date ".." can only mean a range. In text it stands for any characters,
        // unless the condition begins with > or <.
        int dots = find_dots(s, len);
        bool ranged = dots >= 0 && (is_numeric(f) || *s == '>' || *s == '<');
        if (ranged) {
            // [op]low..[op]high, either side may be empty
            r = true;
            if (dots > 0) {
                byte op;
                byte n = read_op(s, (byte)dots, op);
                if (op == OP_EQ) op = OP_GE;
                r = compare_one(f, op, s + n, (byte)dots - n, ok);
                if (!ok) return false;
            }
            // hs: where the upper end starts
            byte hs = (byte)dots + 2;
            if (r && hs < len) {
                byte op;
                byte n = read_op(s + hs, len - hs, op);
                if (op == OP_EQ) op = OP_LE;
                r = compare_one(f, op, s + hs + n, len - hs - n, ok);
                if (!ok) return false;
            }
        } else {
            byte op;
            byte n = read_op(s, len, op);
            if (op != OP_EQ || is_numeric(f)) {
                r = compare_one(f, op, s + n, len - n, ok);
                if (!ok) return false;
            } else {
                table.get_field(f, buf);
                r = wild(s, len, buf);
            }
        }
    }
    return neg ? !r : r;
}

// Does the record in rec_buf match the condition of field f? (alternatives OR'ed)
static bool test_field(byte f, bool& ok) {
    // s: the alternative being tested; semi: the ";" after it, if there is another one
    const char* s = spec[f];
    ok = true;
    for (;;) {
        const char* semi = strchr(s, ';');
        byte len = semi ? (byte)(semi - s) : (byte)strlen(s);
        if (test_alt(f, s, len, ok)) return true;
        if (!ok) return false;
        if (!semi) return false;
        s = semi + 1;
    }
}

// Are there no conditions at all?
static bool spec_empty() {
    for (byte f = 0; f < form_rows(); f++)
        if (spec[f][0]) return false;
    return true;
}

// ---- Searching -------------------------------------------------------------------

static bool unread = false;               // the drive couldn't read some records
static bool too_many = false;             // more matches than the list can hold

// Matches by record number, before they are put in index order. This memory lies behind
// the overlay's code (see app.h).
static word* const found = (word*)SEARCH_BUFFERS;

// Is rec one of found[0..n) (ascending)?
static bool is_found(word rec, word n) {
    word lo = 0, hi = n;
    while (lo < hi) {
        word mid = (lo + hi) >> 1;
        if (found[mid] < rec) lo = mid + 1; else hi = mid;
    }
    return lo < n && found[lo] == rec;
}

// Every 16 records: show how far it is. True if RUN/STOP was pressed.
static bool progress(const char* what, word done, word of) {
    if (done & 15) return false;
    strcpy(buf, what);
    utoa(done, buf + strlen(buf), 10);
    strcat(buf, " of ");
    utoa(of, buf + strlen(buf), 10);
    strcat(buf, "   (RUN/STOP cancels)");
    message(buf, COL_DIM);
    return C::poll_key() == KEY_STOP;
}

// Fill the result list with the matching records, in the current base order.
// A table that isn't in RAM is read in file order, which is much faster than
// jumping around in it; then one pass over the index puts the matches in order.
void run_search() {
    // sort: go through the file first and put the matches in order afterwards.
    // base: how many records to look at; n: matches; nf: fields that can have conditions
    bool sort = use_index && !table.cached();
    word base = use_index && !sort ? index.count() : table.record_count();
    word n = 0;
    byte nf = form_rows();
    filtered = false;
    too_many = false;
    unread = false;
    for (word p = 0; p < base; p++) {
        if (progress("Searching... ", p, base)) {
            clear_search();
            message("Search cancelled - showing all records", COL_DIM);
            return;
        }
        word rec = use_index && !sort ? index.rec_no(p) : p;
        if (table.read_record(rec) != Dbf::OK) { unread = true; continue; }
        // All conditions must hold, so the first that doesn't is the end for this record.
        bool match = true;
        for (byte f = 0; f < nf && match; f++) {
            if (!spec[f][0]) continue;
            bool ok;
            match = test_field(f, ok);
        }
        if (match) {
            if (n == MAX_RESULTS) {
                too_many = true;
                break;
            }
            if (sort) found[n] = rec;
            else result_set(n, rec);
            n++;
        }
    }
    if (sort) {
        // k: matches that have their place
        word k = 0, count = index.count();
        for (word p = 0; p < count && k < n; p++) {
            if (progress("Putting the matches in order... ", p, count)) break;
            word rec = index.rec_no(p);
            if (is_found(rec, n)) result_set(k++, rec);
        }
        if (k < n)                            // stopped: by record number then
            for (k = 0; k < n; k++) result_set(k, found[k]);
    }
    filtered = true;
    result_count = n;
    pos = 0;
    drawn_top = 0xFFFF;
}

// Check every condition can be understood (against the current record)
static int first_bad_field() {
    byte nf = form_rows();
    if (table.record_count()) table.read_record(0);
    for (byte f = 0; f < nf; f++) {
        if (!spec[f][0]) continue;
        bool ok;
        test_field(f, ok);
        if (!ok) return f;
    }
    return -1;
}

// Show the condition of field f in its box.
static void spec_show(byte f) {
    byte row = ROW_TOP + 2 + f;
    C::set_attr(FORM_COL, row, form_width(f), COL_FIELD_FG, COL_SPEC_BG);
    C::print_field(FORM_COL, row, spec[f], form_width(f));
}

// ---- The search form ---------------------------------------------------------------

// The form for typing the conditions, and everything that happens until the user leaves
// it.
static void search_form() {
    form_frame();
    C::set_attr(72, ROW_TITLE, 8, BLACK, COL_SPEC_BG);
    C::print_field(72, ROW_TITLE, " SEARCH", 8);
    byte nf = form_rows();
    for (byte f = 0; f < nf; f++) spec_show(f);
    help_bar(2);
    message(Dbf::date_order == Dbf::DATE_MDY ? "Type conditions, e.g.  Smith   Sm..   >1000   1/1/1985..12/31/1989   =   /x   a;b" :
            Dbf::date_order == Dbf::DATE_YMD ? "Type conditions, e.g.  Smith   Sm..   >1000   1985-1-1..1989-12-31   =   /x   a;b" :
                                               "Type conditions, e.g.  Smith   Sm..   >1000   1/1/1985..31/12/1989   =   /x   a;b", COL_DIM);

    // f: the field being typed in; up: the way the user is going, to skip memo fields that way
    byte f = 0;
    bool up = false;
    for (;;) {
        for (byte i = 0; i < nf && table.field(f).type == 'M'; i++)     // not searched
            f = up ? (f ? f - 1 : nf - 1) : f + 1 < nf ? f + 1 : 0;
        byte row = ROW_TOP + 2 + f;
        byte w = form_width(f);
        C::put_at(1, row, (char)0x10);
        C::set_attr(FORM_COL, row, w, COL_FIELD_FG, COL_EDIT_BG);
        strcpy(buf, spec[f]);
        byte k = C::input(FORM_COL, row, w, buf, SPEC_LEN);
        C::put_at(1, row, ' ');

        if (k == KEY_STOP) {
            help_bar();
            message(filtered ? "Search unchanged" : "", COL_DIM);
            return;
        }
        if (k == KEY_F7) {                       // clear all conditions
            for (byte i = 0; i < SPEC_FIELDS; i++) spec[i][0] = 0;
            for (byte i = 0; i < nf; i++) spec_show(i);
            f = 0;
            continue;
        }
        strcpy(spec[f], buf);
        spec_show(f);

        if (k == KEY_SHIFT_ENTER) {
            if (spec_empty()) {
                clear_search();
                pos = 0;
                help_bar();
                message("No conditions - showing all records", COL_DIM);
                return;
            }
            // Look for mistakes before the search, which can take minutes, not after it.
            int bad = first_bad_field();
            if (bad >= 0) {
                message2("Can't understand the condition for ", table.field((byte)bad).name, COL_ERR);
                f = (byte)bad;
                continue;
            }
            run_search();
            if (filtered && result_count == 0) {
                clear_search();
                message(unread ? "Nothing matches, but some records can't be read"
                               : "Nothing matches - change the conditions (RUN/STOP leaves)", COL_ERR);
                continue;
            }
            help_bar();
            if (filtered) {
                strcpy(buf, too_many ? "Found more than " : "Found ");
                utoa(result_count, buf + strlen(buf), 10);
                strcat(buf, unread ? " - but some records can't be read" : too_many ? " - these are the first ones. F7 changes the search"
                                     : " - RUN/STOP shows all records again, F7 changes the search");
                message(buf, unread ? COL_ERR : too_many ? COL_MSG : COL_DIM);
            }
            return;
        }
        up = k == KEY_UP;
        if (up) f = f > 0 ? f - 1 : nf - 1;
        else f = (f + 1 < nf) ? f + 1 : 0;
    }
}

// The conditions are typed on the automatic layout, also when the table has
// a form of its own (which may leave fields out, or show them narrower).
void cmd_search() {
    bool list = browse_mode;
    // (both are put back at the end)
    byte keep = form_n;
    browse_mode = false;
    form_n = 0;
    search_form();
    form_n = keep;
    browse_mode = list;
    redraw_all();
}

// ---- Export (F8, X): the records as a CSV file for spreadsheets -----------------
// (here rather than in CBFILE, which is full)

static const byte LFN_FILE = 6;
static const byte LFN_CMD_OTHER = 13;    // command channel of another drive

// secondary address of the export file
static const byte SA_OUT = 6;

// Unicode of the CP437 letters $80-$AF (accents, currency), for UTF-8 output;
// the line drawing characters above that come out as '?'
static const unsigned cp437_hi[48] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7,
    0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE, 0x00EC, 0x00C4, 0x00C5,
    0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
    0x00FF, 0x00D6, 0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192,
    0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA, 0x00BA,
    0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
};

// (initialised, so they are in the overlay and not in the resident bss)
static char ob[64] = {0};    // output buffer
static byte ob_n = 0;

// Text for the file is collected in ob and written in pieces: writing single characters
// would be very slow.
static void ob_flush() {
    if (ob_n) Dbf::serial_write(LFN_FILE, ob, ob_n);
    ob_n = 0;
}

// One byte to the file.
static void ob_put(char c) {
    if (ob_n == sizeof(ob)) ob_flush();
    ob[ob_n++] = c;
}

// A text to the file.
static void ob_str(const char* s) {
    while (*s) ob_put(*s++);
}

// a character of the table (CP437) as UTF-8
static void ob_char(byte c) {
    if (c < 0x80) { ob_put(c); return; }
    if (c >= 0xB0) { ob_put('?'); return; }
    unsigned u = cp437_hi[c - 0x80];
    // UTF-8 writes a character above 127 as two or three bytes. The first one says how many there
    // are (110xxxxx or 1110xxxx), the others look like 10xxxxxx; the x's are the number's bits.
    if (u < 0x800) {
        ob_put(0xC0 | (u >> 6));
    } else {
        ob_put(0xE0 | (u >> 12));
        ob_put(0x80 | ((u >> 6) & 0x3F));
    }
    ob_put(0x80 | (u & 0x3F));
}

static char ex_status[40] = "";   // the drive's answer (not in buf: message2() uses that)

// Status of drive 'dev' into ex_status: through the table's command channel, or a
// short-lived one on another drive
static byte status_of(byte dev) {
    // own: the drive's command channel is open already, for the table
    bool own = dev == table.device();
    byte lfn = own ? DBF_LFN_CMD : LFN_CMD_OTHER;
    if (!own) {
        krnio_setnam("");
        if (!krnio_open(lfn, dev, 15)) return 255;
    }
    krnio_pstatus[lfn] = KRNIO_OK;
    int n = (int)Dbf::serial_read(lfn, ex_status, 39);
    if (!own) krnio_close(lfn);
    if (n > 0 && ex_status[n - 1] == 13) n--;
    ex_status[n > 0 ? n : 0] = 0;
    if (n < 2) return 255;
    return (byte)((ex_status[0] - '0') * 10 + (ex_status[1] - '0'));
}

// Send a command to a drive, whether or not it is the table's.
static void dos_cmd(byte dev, const char* cmd) {
    if (dev == table.device()) { table.dos_command(cmd); return; }
    krnio_setnam("");
    if (!krnio_open(LFN_CMD_OTHER, dev, 15)) return;
    Dbf::serial_write(LFN_CMD_OTHER, cmd, (int)strlen(cmd));
    krnio_close(LFN_CMD_OTHER);
}

// Texts for the export: the DOS command, the file's name as typed, and as shown to the user.
static char out_cmd[28] = "";     // (overlay variables: locals would be resident)
static char ex_name[20] = "";
static char ex_shown[17] = "";

// Open 'name' (PETSCII) on 'dev' for writing as LFN_FILE; asks before replacing a file
// of that name. False (with a message) if it can't.
static bool open_out(const char* name, byte dev) {
    char* cmd = out_cmd;
    for (byte tries = 0; tries < 2; tries++) {
        strcpy(cmd, "0:");
        strcat(cmd, name);
        strcat(cmd, ",S,W");
        krnio_setnam(cmd);
        if (!krnio_open(LFN_FILE, dev, SA_OUT)) break;
        byte st = status_of(dev);
        if (st < 20) return true;
        krnio_close(LFN_FILE);
        if (st != 63 || tries) {
            message2("Can't write the file: ", ex_status, COL_ERR);
            return false;
        }
        if (ask("A file of that name exists - replace it? Y/N") != 'y') {
            message("");
            return false;
        }
        strcpy(cmd, "S0:");
        strcat(cmd, name);
        dos_cmd(dev, cmd);
    }
    message("The drive doesn't answer", COL_ERR);
    return false;
}

// F8 X. Asks for a name, then writes a line with the field names and one line per
// record, in the order and selection shown now, without the deleted records.
void cmd_export() {
    // name: with its extension replaced, in the same case
    // file name: the table's, with .csv
    char* name = ex_name;
    name_to_ascii(name, dbf_name);
    char* dot = name + strlen(name);
    while (dot > name && *dot != '.') dot--;
    bool upper = *dot == '.' && dot[1] >= 'A' && dot[1] <= 'Z';
    if (*dot == '.') *dot = 0;
    strcat(name, upper ? ".CSV" : ".csv");
    byte dev = dbf_device;
    C::clear_rect(0, ROW_MSG, 80, 1);
    C::set_attr(0, ROW_MSG, 80, COL_MSG, COL_BG);
    C::print_at(1, ROW_MSG, "Export to:");
    C::set_attr(12, ROW_MSG, 20, COL_FIELD_FG, COL_EDIT_BG);
    C::print_at(34, ROW_MSG, "CSV for spreadsheets, 9:name for drive 9");
    if (C::input(12, ROW_MSG, 20, name, 19) != KEY_ENTER || !name[0]) { message(""); return; }
    char* nm = name;
    char* colon = strchr(name, ':');
    if (colon && colon != name && colon - name <= 2) {
        *colon = 0;
        int d = (int)num_of(name);
        if (d >= 8 && d <= 30) dev = (byte)d;
        nm = colon + 1;
    }
    nm[16] = 0;
    char* shown = ex_shown;
    strcpy(shown, nm);
    name_to_petscii(nm);
    if (!open_out(nm, dev)) return;

    // UTF-8 byte order mark (so spreadsheets read accents right), heading
    ob_n = 0;
    ob_str("\xEF\xBB\xBF");
    byte nf = table.field_count();
    for (byte f = 0; f < nf; f++) {
        if (f) ob_put(',');
        ob_str(table.field(f).name);
    }
    ob_str("\r\n");

    word t = total(), n = 0;
    unread = false;
    for (word p = 0; p < t; p++) {
        if ((p & 15) == 0) {
            strcpy(buf, "Exporting... ");
            utoa(p, buf + strlen(buf), 10);
            strcat(buf, " of ");
            utoa(t, buf + strlen(buf), 10);
            message(buf, COL_DIM);
            if (C::poll_key() == KEY_STOP) break;
        }
        if (table.read_record(rec_at(p)) != Dbf::OK) {
            unread = true;
            break;
        }
        if (table.is_deleted()) continue;
        for (byte f = 0; f < nf; f++) {
            const Dbf::FieldDesc& fd = table.field(f);
            // v: the field as it is in the record. (format_field() isn't used: it would show dates
            // and numbers for people, and this file is for programs.)
            const char* v = table.rec_buf + table.field_offset[f];
            byte len = fd.length;
            if (f) ob_put(',');
            if (fd.type == 'C') {
                while (len && v[len - 1] == ' ') len--;
                ob_put('"');
                for (byte i = 0; i < len; i++) {
                    if (v[i] == '"') ob_put('"');      // "" inside quotes
                    ob_char(v[i]);
                }
                ob_put('"');
            } else if (fd.type == 'D') {
                if (v[0] != ' ') {                       // ISO: YYYY-MM-DD
                    for (byte i = 0; i < 8; i++) {
                        if (i == 4 || i == 6) ob_put('-');
                        ob_put(v[i]);
                    }
                }
            } else if (fd.type == 'L') {
                char c = v[0] & 0xDF;
                if (c == 'T' || c == 'Y') ob_str("TRUE");
                else if (c == 'F' || c == 'N') ob_str("FALSE");
            } else if (fd.type != 'M') {                 // numbers, without blanks
                for (byte i = 0; i < len; i++) if (v[i] != ' ') ob_put(v[i]);
            }
        }
        ob_str("\r\n");
        n++;
    }
    ob_flush();
    krnio_close(LFN_FILE);
    table.invalidate();
    byte st = status_of(dev);
    if (st >= 20) { message2("Export failed: ", ex_status, COL_ERR); return; }
    if (unread) {
        utoa(n, buf, 10);
        strcat(buf, " records exported - INCOMPLETE: the next one can't be read");
        message(buf, COL_ERR);
        return;
    }
    utoa(n, buf, 10);
    strcat(buf, n == 1 ? " record exported to " : " records exported to ");
    strcat(buf, shown);
    message(buf, COL_DIM);
}

#undef FIND_NAME
#define FIND_NAME find_in_search
#include "find.h"
