// ovl_cmd.cpp - overlay CBCMD: a dBASE III style dot prompt.
//
// Commands (4 letter abbreviations work, e.g. DISP, REPL):
//   LIST / DISPLAY [scope] [expr, ...] [FOR cond] [OFF] [TO PRINT | TO FILE name]
//   REPLACE [scope] field WITH expr [, field WITH expr ...] [FOR cond]
//   DELETE / RECALL [scope] [FOR cond]
//   COUNT [scope] [FOR cond]        SUM expr, ... [scope] [FOR cond]
//   GO / GOTO n | TOP | BOTTOM      n (same as GO n)
//   ? expr [, expr ...]             HELP     CLEAR     QUIT
// scope: ALL | NEXT n | RECORD n | REST
//
// Expressions follow dBASE: fields, "text" 'text' [text], numbers, .T. .F.,
// + - * /, = == <> # != < > <= >= $, .AND. .OR. .NOT. !, ( ), and functions.
// Text comparison with = is dBASE's SET EXACT OFF: "Smith" = "Sm" is true.
// Unlike dBASE, comparisons and $ ignore case: "Smith" = "SMITH" is true.
//
// Numbers are exact decimals (a 32 bit integer and a count of decimals), so
// money adds up to the cent; the range is about +-21 million with 2 decimals.
// Dates are YYYYMMDD numbers: they compare, but there is no date arithmetic.
//
// The expression is not compiled: a FOR condition is read again from the
// command line for every record. In 'skip' mode an expression is only read, to
// find where it ends. Values live on a small stack (vs[]); errors set 'err'.
//
// HOW A COMMAND RUNS, using LIST LASTNAME FOR BALANCE > 1000 as the example:
//
//   1. dot_prompt() reads the line into cmdline; execute() starts the lexer,
//      next(), which cuts the line into tokens: LIST, LASTNAME, FOR, BALANCE,
//      >, 1000. The current token is always in 'tok' (and tname, tnum, tstr).
//   2. execute() finds the verb and calls cmd_list(). That reads the rest of the
//      line: expr_list() notes where the expression LASTNAME begins and ends,
//      clause() notes where the condition begins. Nothing is calculated yet.
//   3. visit() goes through the records. For each it calls eval_at() on the
//      condition, and if that is true, the function it was given, here
//      list_one(), which calls eval_at() on LASTNAME and prints the value.
//
// HOW EXPRESSIONS WORK. One function per level of precedence, each calling the next
// tighter one ("recursive descent"): expr (.OR.), and_expr, not_expr, relation (= < $
// ...), sum_expr (+ -), term (* /), unary, primary (a number, a field, a function, or
// an expression in parentheses). Each leaves its result on top of the value stack.
//
// Texts are not copied where that can be avoided: a value only points to the record
// buffer or the command line. New texts (UPPER, joined ones) are made in 'heap', which
// is emptied before every evaluation.
// THE GRAMMAR, if you like it in one piece ([ ] = may be left out, { } = any number of times):
//
//     expr      = and_expr { .OR. and_expr }
//     and_expr  = not_expr { .AND. not_expr }
//     not_expr  = .NOT. not_expr | relation
//     relation  = sum_expr [ (= == <> < <= > >= $) sum_expr ]
//     sum_expr  = term { (+ -) term }
//     term      = unary { (* /) unary }
//     unary     = - unary | [+] primary
//     primary   = number | text | .T. | .F. | field | function ( expr {, expr} ) | ( expr )
//
// Every line is a function below, and does what its line says: that is all there is to
// recursive descent. "2 + 3 * 4" comes out right because sum_expr() asks term() for its right
// side, and term() doesn't come back before it has done the multiplication.
//
// READING GUIDE. next() cuts up the line, expr() and the functions above it calculate, visit()
// goes through the records, execute() ties it together. This is a small programming language in
// 1,500 lines; adding a function means a name in fn_names[], a number in the enum and a "case".
#include "app.h"
#include <string.h>
#include <stdlib.h>
#include <c64/kernalio.h>

#pragma code(ostamp4)
#pragma data(ostamp4)
__export const char ovl4_stamp[] = BUILD_STAMP;

#pragma code(ocode4)
#pragma data(odata4)
#pragma optimize(size, outline)

// ---- Buffers outside the overlay file -------------------------------------------

// Limits: length of a command, remembered commands, columns of a LIST, room for texts
// made while calculating, depth of the value stack.
static const byte LINE_MAX = 78;
static const byte HIST_N   = 2;
static const byte MAX_COLS = 12;
static const word HEAP_SIZE = 400;
static const byte VS_MAX   = 16;

struct Val {
    char t;          // 'C', 'N', 'D' (YYYYMMDD, 0 = empty), 'L'
    byte dec;        // N: decimals
    byte w;          // N: display width
    byte len;        // C: length
    long n;          // N: value * 10^dec, D: YYYYMMDD, L: 0/1
    const char* s;   // C: text (not 0-terminated)
};

// In $0400-$07FF, the C64's normal text screen, which the 80 column display
// leaves unused. The command line and history are kept while other overlays run.
static char* const cmdline    = (char*)(CMD_BUFFERS);                       // 80
static char* const history    = (char*)(CMD_BUFFERS + 80);                  // 2 x 80
static char* const magic      = (char*)(CMD_BUFFERS + 240);                 // 4
static char* const heap       = (char*)(CMD_BUFFERS + 244);                 // 400
static Val* const vs          = (Val*)(CMD_BUFFERS + 644);                  // 16 x 10
static const char** const col_src = (const char**)(CMD_BUFFERS + 804);      // 12 x 2
static const char** const col_end = (const char**)(CMD_BUFFERS + 828);      // 12 x 2
static byte* const col_w      = (byte*)(CMD_BUFFERS + 852);                 // 12
static byte* const rep_field  = (byte*)(CMD_BUFFERS + 864);                 // 12
static long* const sums       = (long*)(CMD_BUFFERS + 876);                 // 12 x 4
static byte* const sum_dec    = (byte*)(CMD_BUFFERS + 924);                 // 12
static char* const line_buf   = (char*)(CMD_BUFFERS + 936);                 // 84 (to 1020)

// ---- State (overlay data: set again whenever the overlay is loaded) ---------------

// (All have a value, even if it is 0: that puts them in the overlay's file. Without one they would
// take memory in the resident part, which is needed for other things.)
static byte ox = 0, oy = 0;          // output cursor
static byte lines = 0;               // lines output by this command (paging)
static bool stop = false;            // RUN/STOP
static const char* err = nullptr;    // error message
static bool failed = false;          // an error occurred (tested instead of err: see fail())
static char err_name[12] = "";

static const char* lp = nullptr;     // lexer: next character
static const char* tok_at = nullptr; // where the current token starts
// The current token: its kind (T_...), and for a name, a number (value and decimals) or a text
// (where it is and how long), what it is exactly.
static byte tok = 0;
static char tname[12] = "";
static long tnum = 0;
static byte tdec = 0;
static const char* tstr = nullptr;
static byte tlen = 0;

static bool skip = false;            // only read expressions
static byte depth = 0;               // expressions inside each other, see too_deep()
static byte vsp = 0;                 // value stack pointer
// bytes of 'heap' in use
static word heap_used = 0;
// the record that is in rec_buf now, for RECNO()
static word cur_rec = 0;

// What the clauses of the command said. col_src/col_end and rep_field hold its
// expressions and fields.
// scope: which records (SC_...), and the n of NEXT n or RECORD n; for_src: where the condition
// starts in the command line; off_clause: OFF, no record numbers; ncols: number of expressions;
// use_fields: there were none, so show the fields; del_flag: DELETE (true) or RECALL
static byte scope = 0;
static word scope_n = 0;
static const char* for_src = nullptr;
static bool has_for = false;         // (a flag: see fail())
static bool off_clause = false;
static byte ncols = 0;
static bool use_fields = false;
static bool header_done = false;
static bool del_flag = false;
static byte to_dev = 0;              // LIST TO: 0 screen only, 4 printer, else a file's drive
static byte lb_n = 0;                // characters in line_buf
// logical file number of the printer or file
static const byte LFN_OUT = 7;

// ---- Output area --------------------------------------------------------------

static const byte OUT_TOP = ROW_TOP, OUT_BOT = ROW_MSG - 1, PROMPT_ROW = ROW_MSG;

// Clear the output area.
static void out_clear() {
    C::set_color(COL_FG, COL_BG);
    C::clear_rect(0, OUT_TOP, 80, OUT_BOT - OUT_TOP + 1);
    C::fill_attr(0, OUT_TOP, 80, OUT_BOT - OUT_TOP + 1, COL_FG, COL_BG);
    ox = 0;
    oy = OUT_TOP;
}

// Something else than the command on the prompt line.
static void prompt_text(const char* s) {
    C::set_attr(0, PROMPT_ROW, 80, COL_MSG, COL_BG);
    C::print_field(0, PROMPT_ROW, s, 80);
}

static void fail(const char* msg);

// LIST ... TO: send the line (printer: PETSCII for lower case mode, CR;
// file: as it is, CR LF)
static void flush_line() {
    char* p = line_buf;
    if (to_dev == 4) {
        for (byte i = 0; i < lb_n; i++) if ((byte)p[i] >= 0x80) p[i] = '?';
        p[lb_n] = 0;
        name_to_petscii(p);                      // a-z, A-Z as the printer's lower case mode wants
        p[lb_n] = 13;
    } else {
        p[lb_n++] = 13;
        p[lb_n] = 10;
    }
    Dbf::serial_write(LFN_OUT, p, lb_n + 1);
    lb_n = 0;
    if (krnio_pstatus[LFN_OUT] & KRNIO_NODEVICE) { fail("No printer"); stop = true; }
}

// The next output line. At the bottom the listing pauses once per screenful, or scrolls
// if it goes to a file or printer as well.
static void newline() {
    ox = 0;
    if (to_dev) flush_line();
    lines++;
    if (oy < OUT_BOT) { oy++; return; }
    if (lines >= OUT_BOT - OUT_TOP && !to_dev) {
        // a long listing: pause, then a fresh page (faster than scrolling)
        prompt_text("Press any key to continue, RUN/STOP to stop");
        if (C::get_key() == KEY_STOP) stop = true;
        prompt_text("");
        lines = 0;
        out_clear();
        return;
    }
    C::scroll_up(OUT_TOP, OUT_BOT);
}

// Print n characters, going on to the next line where needed; collects them for the
// file or printer too.
static void out_chars(const char* s, byte n) {
    while (n) {
        if (ox == 80) newline();
        byte k = 80 - ox;                        // what fits on this line
        if (k > n) k = n;
        if (to_dev) {
            memcpy(line_buf + lb_n, s, k);
            lb_n += k;
        }
        C::print_field(ox, oy, s, k);
        ox += k;
        s += k;
        n -= k;
    }
}

static void out(const char* s) { out_chars(s, (byte)strlen(s)); }
static void out_spaces(byte n) { while (n--) out_chars(" ", 1); }
static void out_line(const char* s) { out(s); newline(); }

// A number, with blanks in front up to 'width'.
static void out_num(word n, byte width) {
    char t[8];
    utoa(n, t, 10);
    byte l = (byte)strlen(t);
    if (l < width) out_spaces(width - l);
    out(t);
}

// "12 records deleted"
static void out_count(word n, const char* what) {
    out_num(n, 0);
    out(n == 1 ? " record " : " records ");
    out_line(what);
}

// Report an error. Only the first one counts; what follows is usually caused by it.
// There are no exceptions: everything checks 'failed' and returns.
//
// It is tested through 'failed', not by comparing 'err' with null: the current Oscar64
// can compile "return !err;" into a compare with a stale register (seen in check(),
// which then failed without an error).
static void fail(const char* msg) {
    if (!failed) { failed = true; err = msg; }
}

// The same, with the name it is about.
static void fail_name(const char* msg, const char* name) {
    if (!failed) { fail(msg); strcpy(err_name, name); }
}

// ---- Lexer ---------------------------------------------------------------------

enum {
    T_END, T_ID, T_NUM, T_STR, T_LP, T_RP, T_COMMA, T_PLUS, T_MINUS, T_MUL, T_DIV,
    T_EQ, T_EQEQ, T_NE, T_LT, T_LE, T_GT, T_GE, T_DOLLAR, T_AND, T_OR, T_NOT,
    T_TRUE, T_FALSE, T_QUEST, T_BAD
};

static char up(char c) { return (c >= 'a' && c <= 'z') ? c - 32 : c; }
static bool is_alpha(char c) { c = up(c); return (c >= 'A' && c <= 'Z') || c == '_'; }
static bool is_dig(char c) { return c >= '0' && c <= '9'; }

// Tokens of one character and what they mean, and the words between dots, such as .AND.
// (without the first dot, which has been read by then).
static const char single[] = "(),+-*/$#?";
static const byte single_tok[] = {T_LP, T_RP, T_COMMA, T_PLUS, T_MINUS, T_MUL, T_DIV, T_DOLLAR, T_NE, T_QUEST};
static const char* const dot_words[] = {"AND.", "OR.", "NOT.", "T.", "Y.", "F.", "N."};
static const byte dot_tok[] = {T_AND, T_OR, T_NOT, T_TRUE, T_TRUE, T_FALSE, T_FALSE};

// Division of signed numbers through unsigned ones: the unsigned routine is
// already in the resident program, the signed one would have to be added there.
static long sdiv(long a, long b) {
    // neg: the answer is negative if just one of the two is
    bool neg = (a < 0) != (b < 0);
    unsigned long q = (unsigned long)(a < 0 ? -a : a) / (unsigned long)(b < 0 ? -b : b);
    return neg ? -(long)q : (long)q;
}

// number -> digits (no 0), at most 10
static byte digits(unsigned long u, char* t) {
    // r: the digits as they come, last one first
    char r[11];
    byte n = 0;
    do { r[n++] = '0' + (byte)(u % 10); u /= 10; } while (u);
    for (byte i = 0; i < n; i++) t[i] = r[n - 1 - i];
    return n;
}

// Multiply by ten, watching for numbers that get too big.
static long mul10(long v) {
    // (a long goes up to 2,147,483,647)
    if (v > 214748364L || v < -214748364L) { fail("Numeric overflow"); return v; }
    return v * 10;
}

// One more digit at the end of a number that isn't negative
static long add_digit(long v, byte d) {
    v = mul10(v);
    if (v > 2147483647L - d) { fail("Numeric overflow"); return v; }
    return v + d;
}

// a + b, watching for the same (the sum would silently change its sign)
static long add(long a, long b) {
    long s = a + b;
    // Two numbers with the same sign must give a sum with that sign. If not, it didn't fit.
    if ((a < 0) == (b < 0) && (s < 0) != (a < 0)) fail("Numeric overflow");
    return s;
}

// Divide by ten, rounded.
static long div10(long v) {                   // rounded
    return sdiv(v + (v < 0 ? -5 : 5), 10);
}

// The lexer: read the next token of the command line.
static void next() {
    while (*lp == ' ') lp++;
    tok_at = lp;
    char c = *lp;
    tok = T_END;
    if (!c) return;
    if (is_dig(c) || (c == '.' && is_dig(lp[1]))) {
        tnum = 0;
        tdec = 0;
        // frac: we are behind the point
        bool frac = false;
        while (is_dig(*lp) || (*lp == '.' && !frac)) {
            if (*lp == '.') frac = true;
            else {
                tnum = add_digit(tnum, *lp - '0');
                if (frac) tdec++;
            }
            lp++;
        }
        tok = T_NUM;
        return;
    }
    if (is_alpha(c)) {
        byte n = 0;
        while (is_alpha(*lp) || is_dig(*lp)) {
            if (n < 11) tname[n++] = up(*lp);
            lp++;
        }
        tname[n] = 0;
        tok = T_ID;
        return;
    }
    lp++;
    if (c == '"' || c == '\'' || c == '[') {
        char close = c == '[' ? ']' : c;
        tstr = lp;
        while (*lp && *lp != close) lp++;
        tlen = (byte)(lp - tstr);
        if (!*lp) { fail("Missing quote"); tok = T_BAD; return; }
        lp++;
        tok = T_STR;
        return;
    }
    const char* p = strchr(single, c);
    if (p) { tok = single_tok[p - single]; return; }
    // eq: the next character is "=", as in <= >= == !=
    bool eq = *lp == '=';
    if (c == '=') { tok = eq ? T_EQEQ : T_EQ; if (eq) lp++; return; }
    if (c == '!') { tok = eq ? T_NE : T_NOT; if (eq) lp++; return; }
    if (c == '<') {
        if (*lp == '>') { lp++; tok = T_NE; return; }
        tok = eq ? T_LE : T_LT; if (eq) lp++; return;
    }
    if (c == '>') { tok = eq ? T_GE : T_GT; if (eq) lp++; return; }
    if (c == '.') {
        for (byte i = 0; i < 7; i++) {
            const char* w = dot_words[i];
            byte k = 0;
            while (w[k] && up(lp[k]) == w[k]) k++;
            if (!w[k]) { lp += k; tok = dot_tok[i]; return; }
        }
    }
    tok = T_BAD;
    fail("Syntax error");
}

// Go on reading at p: to calculate an expression again for the next record.
static void rewind_to(const char* p) {
    lp = p;
    next();
}

// Keyword: the full word, or at least its first 4 letters (dBASE style).
static bool kw(const char* word) {
    if (tok != T_ID) return false;
    byte n = (byte)strlen(tname);
    byte wl = (byte)strlen(word);
    if (n > wl || (n < 4 && n != wl)) return false;
    // (strncmp() would take up resident memory)
    bool same = true;
    for (byte i = 0; i < n; i++) if (tname[i] != word[i]) same = false;
    return same;
}

// ---- Values on the stack -----------------------------------------------------------

// A new value on the stack, "false" to begin with. After an error it returns a valid
// place anyway, so that callers needn't check.
static Val* push() {
    if (vsp == VS_MAX) { fail("Too complex"); return vs; }
    Val* v = vs + vsp++;
    v->t = 'L';
    v->n = 0;
    v->dec = 0;
    v->w = 10;
    return v;
}

// The value on top of the stack.
static Val* top() { return vs + vsp - 1; }

// n bytes for a text that lives until the next evaluation.
static char* halloc(byte n) {
    if (heap_used + n > HEAP_SIZE) { fail("Text too long"); return heap; }
    char* p = heap + heap_used;
    heap_used += n;
    return p;
}

// Must be of type t, else it is an error.
static bool check(Val* v, char t) {
    if (v->t != t) fail("Data type mismatch");
    return !failed;
}

// Make v a number: n with 'dec' decimals.
static void set_num(Val* v, long n, byte dec) {
    v->t = 'N';
    v->n = n;
    v->dec = dec;
    v->w = 10;
}

// Make v a text of n characters; it isn't copied.
static void set_str(Val* v, const char* s, byte n) {
    v->t = 'C';
    v->s = s;
    v->len = n;
}

// Make v a yes/no value.
static void set_log(Val* v, bool b) {
    v->t = 'L';
    v->n = b;
}

// text -> number with 'dec' decimals (extra decimals rounded). False if not a number.
static bool parse_num(const char* s, byte n, byte dec, long& out) {
    while (n && *s == ' ') { s++; n--; }
    while (n && s[n - 1] == ' ') n--;
    bool neg = n && *s == '-';
    if (n && (*s == '-' || *s == '+')) { s++; n--; }
    long v = 0;
    byte d = 0;
    // d: decimals so far; extra: there were more than fit; round_up: the first of those was 5 or
    // more
    bool frac = false, round_up = false, extra = false;
    for (byte i = 0; i < n; i++) {
        char c = s[i];
        if (c == '.' && !frac) { frac = true; continue; }
        if (!is_dig(c)) return false;
        if (frac && d == dec) {
            if (!extra) round_up = c >= '5';
            extra = true;
            continue;
        }
        v = add_digit(v, c - '0');
        if (frac) d++;
    }
    while (d < dec) { v = mul10(v); d++; }
    if (round_up) v++;
    out = neg ? -v : v;
    return true;
}

// number (vdec decimals) -> right aligned text: 'width' chars, 'dec' decimals
static bool fmt_num(long v, byte vdec, byte dec, byte width, char* o) {
    if (dec > 15) return false;                  // (t[] has room for 15, like a field)
    while (vdec > dec) { v = div10(v); vdec--; }
    while (vdec < dec) { v = mul10(v); vdec++; }
    bool neg = v < 0;
    unsigned long u = neg ? -v : v;
    // t: the text from back to front, because dividing by 10 gives the last digit first
    char t[20];
    byte n = 0;
    do {
        if (n == dec && dec) t[n++] = '.';
        t[n++] = '0' + (byte)(u % 10);
        u /= 10;
    } while (u || n <= dec);
    if (neg) t[n++] = '-';
    if (n > width || failed) return false;
    byte pad = width - n;
    memset(o, ' ', pad);
    for (byte i = 0; i < n; i++) o[pad + i] = t[n - 1 - i];
    o[width] = 0;
    return true;
}

// Bring two numbers to the same decimals, so that they can be added or compared.
static void align(Val* a, Val* b) {
    while (a->dec < b->dec) { a->n = mul10(a->n); a->dec++; }
    while (b->dec < a->dec) { b->n = mul10(b->n); b->dec++; }
}

// The part before the decimal point.
static long whole(Val* v) {                    // integer part
    long n = v->n;
    for (byte i = 0; i < v->dec; i++) n = sdiv(n, 10);
    return n;
}

// Field number of a name, -1 if none (Table::find_field would join the resident part)
static int field_no(const char* name) {
    for (byte i = 0; i < table.field_count(); i++)
        if (!strcmp(table.field(i).name, name)) return i;
    return -1;
}

// The value of field f in the current record.
static void field_val(byte f, Val* v) {
    const Dbf::FieldDesc& fd = table.field(f);
    // raw: the field as it is in the record
    const char* raw = table.rec_buf + table.field_offset[f];
    byte w = fd.length;
    if (fd.type == 'N' || fd.type == 'F') {
        long n;
        if (!parse_num(raw, w, fd.decimals, n)) n = 0;
        set_num(v, n, fd.decimals);
        v->w = w;
    } else if (fd.type == 'D') {
        v->t = 'D';
        if (raw[0] == ' ' || !parse_num(raw, 8, 0, v->n)) v->n = 0;    // YYYYMMDD
    } else if (fd.type == 'L') {
        char c = up(raw[0]);
        set_log(v, c == 'T' || c == 'Y');
    } else {
        set_str(v, raw, w);
    }
}

// ---- Expressions -------------------------------------------------------------------

// (Only announced here: primary() needs it for what is inside parentheses, and it needs primary().
// Something in this circle has to be used before it is written down.)
static void expr();

// A ")" must follow.
static void need_rp() {
    if (tok != T_RP) fail("Missing )");
    else next();
}

// Is v true? It must be a yes/no value.
static bool truth(Val* v) {
    if (skip || failed) return false;
    return check(v, 'L') && v->n;
}

// The functions, and their numbers in the same order.
static const char* const fn_names[] = {
    "UPPER", "TRIM", "LEN", "SUBSTR", "LEFT", "RIGHT",
    "STR", "VAL", "INT", "CTOD", "DTOC", "YEAR", "MONTH", "DAY", "RECNO", "DELETED", "IIF"
};
enum {
    F_UPPER, F_TRIM, F_LEN, F_SUBSTR, F_LEFT, F_RIGHT,
    F_STR, F_VAL, F_INT, F_CTOD, F_DTOC, F_YEAR, F_MONTH, F_DAY, F_RECNO, F_DELETED, F_IIF,
    F_COUNT
};

// Argument i as a whole number; dflt if it wasn't given.
static int arg_int(Val* a, byte argc, byte i, int dflt) {
    if (i >= argc) return dflt;
    return check(a + i, 'N') ? (int)whole(a + i) : 0;
}

// Function call: name in tname, lexer at the name. Result on the stack.
static void function() {
    byte f = 0;
    // f: which function; base: where its arguments start on the stack; argc: how many there are
    while (f < F_COUNT && strcmp(fn_names[f], tname)) f++;
    if (f == F_COUNT) fail_name("Unknown function", tname);
    next();                                   // (
    next();
    byte base = vsp;
    byte argc = 0;
    if (tok != T_RP) {
        for (;;) {
            expr();
            argc++;
            if (tok != T_COMMA || failed) break;
            next();
        }
    }
    need_rp();
    Val x = vs[base];                          // the first argument
    Val* a = vs + base;                        // and the others after it
    vsp = base;
    Val* r = push();                           // the result: where the first argument was
    if (!argc && f < F_RECNO) fail("Missing value");
    if (skip || failed) return;
    char ymd[11];
    switch (f) {
    case F_UPPER: {
        if (!check(&x, 'C')) break;
        char* p = halloc(x.len);
        for (byte i = 0; i < x.len; i++) p[i] = up(x.s[i]);
        set_str(r, p, x.len);
        break;
    }
    case F_TRIM: {
        if (!check(&x, 'C')) break;
        byte e = x.len;
        while (e && x.s[e - 1] == ' ') e--;
        set_str(r, x.s, e);
        break;
    }
    case F_LEN:
        if (check(&x, 'C')) set_num(r, x.len, 0);
        break;
    case F_SUBSTR: case F_LEFT: case F_RIGHT: {
        if (!check(&x, 'C')) break;
        // start: from 1, like in dBASE; cnt: how many characters. LEFT and RIGHT are kinds of
        // SUBSTR.
        int start, cnt;
        if (f == F_SUBSTR) {
            start = arg_int(a, argc, 1, 1);
            cnt = arg_int(a, argc, 2, 255);
        } else {
            cnt = arg_int(a, argc, 1, 0);
            start = f == F_RIGHT ? x.len - cnt + 1 : 1;
        }
        if (start < 1) { cnt += start - 1; start = 1; }
        if (cnt > x.len - start + 1) cnt = x.len - start + 1;
        if (cnt < 0) cnt = 0;
        set_str(r, x.s + start - 1, (byte)cnt);
        break;
    }
    case F_STR: {
        if (!check(&x, 'N')) break;
        byte w = (byte)arg_int(a, argc, 1, 10);
        byte d = (byte)arg_int(a, argc, 2, 0);
        if (w < 1 || w > 20) w = 10;
        char* p = halloc(w + 1);
        if (!fmt_num(x.n, x.dec, d, w, p)) memset(p, '*', w);
        set_str(r, p, w);
        break;
    }
    case F_VAL: {
        if (!check(&x, 'C')) break;
        byte d = 0;
        for (byte i = 0; i < x.len; i++)
            if (x.s[i] == '.') { d = x.len - i - 1; break; }
        if (d > 4) d = 4;
        long n;
        if (!parse_num(x.s, x.len, d, n)) n = 0;
        set_num(r, n, d);
        break;
    }
    case F_INT:
        if (check(&x, 'N')) set_num(r, whole(&x), 0);
        break;
    case F_CTOD:
        if (!check(&x, 'C')) break;
        r->t = 'D';
        if (!Dbf::parse_date(x.s, x.len, ymd) || !parse_num(ymd, 8, 0, r->n)) r->n = 0;
        break;
    case F_DTOC: {
        if (!check(&x, 'D')) break;
        char* p = halloc(11);
        memset(p, ' ', 10);
        if (x.n) {
            digits(x.n, ymd);
            Dbf::format_date(ymd, p);
        }
        set_str(r, p, 10);
        break;
    }
    case F_YEAR: case F_MONTH: case F_DAY:
        if (!check(&x, 'D')) break;
        {
            // A date is the number YYYYMMDD: dividing by 100 takes the day off, the remainder is
            // it.
            unsigned long u = x.n;
            set_num(r, f == F_YEAR ? u / 10000 : f == F_MONTH ? (u / 100) % 100 : u % 100, 0);
        }
        break;
    case F_RECNO:    set_num(r, cur_rec + 1, 0); break;
    case F_DELETED:  set_log(r, table.is_deleted()); break;
    case F_IIF:
        if (argc == 3) *r = truth(&x) ? a[1] : a[2];
        else fail("Syntax error");
        break;
    }
}

// The tightest level: a single value.
static void primary() {
    if (tok == T_NUM) {
        set_num(push(), tnum, tdec);
        next();
    } else if (tok == T_STR) {
        set_str(push(), tstr, tlen);
        next();
    } else if (tok == T_TRUE || tok == T_FALSE) {
        set_log(push(), tok == T_TRUE);
        next();
    } else if (tok == T_LP) {
        next();
        expr();
        need_rp();
    } else if (tok == T_ID) {
        // A name with "(" behind it is a function, otherwise a field. The lexer has read the name,
        // so look ahead, without using anything up.
        const char* p = lp;
        while (*p == ' ') p++;
        if (*p == '(') { function(); return; }
        int f = field_no(tname);
        Val* v = push();
        if (f < 0) { fail_name("Variable not found", tname); return; }
        next();
        if (!skip) field_val((byte)f, v);
    } else {
        push();
        fail("Syntax error");
    }
}

// Every ( ), function, .NOT. and sign makes the functions here call each other again, and the
// 6502's stack has only 256 bytes: beyond some depth the C64 would crash. True if it is
// enough (an error; the caller must leave a value). Else depth-- when leaving.
static bool too_deep() {
    if (depth == 8) { fail("Too complex"); push(); return true; }
    depth++;
    return false;
}

// A sign in front.
static void unary() {
    if (tok == T_MINUS) {
        if (too_deep()) return;
        next();
        unary();
        depth--;
        Val* v = top();
        if (!skip && check(v, 'N')) v->n = -v->n;
        return;
    }
    if (tok == T_PLUS) next();
    primary();
}

// Pop the right operand; returns the left one (on top now). The right one is at a + 1.
static Val* binary() {
    vsp--;
    return vs + vsp - 1;
}

// Is the operation to be left out, because we only read the expression, or after an
// error?
static bool idle() { return skip || failed; }

// a = a * b, exact, then rounded to at most 4 decimals. The product can have 20 digits, more
// than a long: so it is made digit by digit, as on paper.
// mx, my: the digits of both; mp: the product, first digit first
static char mx[11] = {0}, my[11] = {0};
static byte mp[22] = {0};
static void multiply(Val* a, Val* b) {
    bool neg = (a->n < 0) != (b->n < 0);
    byte n = digits(a->n < 0 ? -a->n : a->n, mx);
    byte m = digits(b->n < 0 ? -b->n : b->n, my);
    byte len = n + m;
    memset(mp, 0, sizeof(mp));
    for (byte i = n; i-- > 0;)
        for (byte j = m; j-- > 0;) {
            byte t = mp[i + j + 1] + (mx[i] - '0') * (my[j] - '0');
            mp[i + j + 1] = t % 10;
            mp[i + j] += t / 10;
        }
    // 1.25 * 0.5 = 0.625: the decimals of both together
    byte dec = a->dec + b->dec;
    byte drop = dec > 4 ? dec - 4 : 0;               // digits to leave out at the end
    long v = 0;
    for (byte i = 0; i + drop < len; i++) v = add_digit(v, mp[i]);
    if (drop && drop <= len && mp[len - drop] >= 5) v = add(v, 1);
    a->n = neg ? -v : v;
    a->dec = dec - drop;
}

// * and /
static void term() {
    unary();
    while (!failed && (tok == T_MUL || tok == T_DIV)) {
        byte op = tok;
        next();
        unary();
        Val* a = binary();
        Val* b = a + 1;
        if (idle() || !check(a, 'N') || !check(b, 'N')) continue;
        if (op == T_MUL) {
            multiply(a, b);
        } else {
            if (!b->n) { fail("Division by zero"); return; }
            // at least 2 decimals (dBASE's SET DECIMALS TO 2)
            byte want = a->dec > b->dec ? a->dec : b->dec;
            if (want < 2) want = 2;
            // Make the first number bigger before dividing, so the whole number that comes out has
            // the decimals in it: 10 / 4 becomes 1000 / 4 = 250, which with 2 decimals is 2.50.
            for (byte k = want + b->dec - a->dec; k; k--) a->n = mul10(a->n);
            if (failed) return;
            // rounded: one more if the rest is at least half of the divisor
            bool neg = (a->n < 0) != (b->n < 0);
            unsigned long x = a->n < 0 ? -a->n : a->n, y = b->n < 0 ? -b->n : b->n;
            unsigned long quot = x / y, rest = x - quot * y;
            if (rest >= y - rest) quot++;
            a->n = neg ? -(long)quot : (long)quot;
            a->dec = want;
        }
    }
}

// + and -, for numbers, and to join texts
static void sum_expr() {
    term();
    while (!failed && (tok == T_PLUS || tok == T_MINUS)) {
        bool minus = tok == T_MINUS;
        next();
        term();
        Val* a = binary();
        Val* b = a + 1;
        if (idle()) continue;
        if (a->t == 'N' && b->t == 'N') {
            align(a, b);
            a->n = add(a->n, minus ? -b->n : b->n);
            if (b->w > a->w) a->w = b->w;
        } else if (a->t == 'C' && b->t == 'C') {
            char* p = halloc(a->len + b->len);
            if (failed) return;
            byte n = a->len;
            if (minus) while (n && a->s[n - 1] == ' ') n--;   // blanks move to the end
            memcpy(p, a->s, n);
            memcpy(p + n, b->s, b->len);
            memset(p + n + b->len, ' ', a->len - n);
            set_str(a, p, a->len + b->len);
        } else {
            fail("Data type mismatch");
        }
    }
}

// = == <> < <= > >= and $. The result is a yes/no value.
static void relation() {
    sum_expr();
    if (tok < T_EQ || tok > T_DOLLAR || failed) return;
    byte op = tok;
    next();
    sum_expr();
    Val* a = binary();
    Val* b = a + 1;
    if (idle()) return;
    // c: -1, 0 or 1 for smaller, equal, bigger; what that means for the operator is at the end
    int c = 0;
    if (op == T_DOLLAR) {
        // a contained in b (any case)
        if (!check(a, 'C') || !check(b, 'C')) return;
        c = 1;
        for (word i = 0; i + a->len <= b->len && c; i++) {
            byte k = 0;
            while (k < a->len && up(b->s[i + k]) == up(a->s[k])) k++;
            if (k == a->len) c = 0;
        }
        op = T_EQ;
    } else if (a->t != b->t) {
        fail("Data type mismatch");
        return;
    } else if (a->t == 'C') {
        // for the length of b (SET EXACT OFF), == for the longer; trailing blanks
        // don't count. Upper and lower case count as the same (unlike dBASE).
        byte n = op == T_EQEQ && a->len > b->len ? a->len : b->len;
        for (byte i = 0; i < n && !c; i++) {
            byte x = up(i < a->len ? a->s[i] : ' ');
            byte y = up(i < b->len ? b->s[i] : ' ');
            if (x != y) c = x < y ? -1 : 1;
        }
    } else {
        if (a->t == 'N') align(a, b);
        c = a->n < b->n ? -1 : a->n > b->n ? 1 : 0;
    }
    set_log(a, op == T_EQ || op == T_EQEQ ? c == 0 : op == T_NE ? c != 0 :
               op == T_LT ? c < 0 : op == T_LE ? c <= 0 : op == T_GT ? c > 0 : c >= 0);
}

// .NOT.
static void not_expr() {
    if (tok == T_NOT) {
        if (too_deep()) return;
        next();
        not_expr();
        depth--;
        Val* v = top();
        if (!skip && !failed) set_log(v, !truth(v));
        return;
    }
    relation();
}

// .AND.
static void and_expr() {
    not_expr();
    while (!failed && tok == T_AND) {
        next();
        not_expr();
        Val* a = binary();
        if (!idle()) set_log(a, truth(a) && truth(a + 1));
    }
}

// .OR., the loosest level: a complete expression.
static void expr() {
    if (too_deep()) return;
    and_expr();
    while (!failed && tok == T_OR) {
        next();
        and_expr();
        Val* a = binary();
        if (!idle()) set_log(a, truth(a) || truth(a + 1));
    }
    depth--;
}

// Evaluate the expression at 'src' (for the record in rec_buf): vs[0].
static Val* eval_at(const char* src) {
    // Nothing of the last evaluation is needed any more, so all memory is free again: no need to
    // keep track of single texts.
    heap_used = 0;
    vsp = 0;
    depth = 0;
    skip = false;
    rewind_to(src);
    expr();
    return vs;
}

// Read over an expression: returns where it ends.
static const char* skip_expr() {
    skip = true;
    vsp = 0;
    depth = 0;
    expr();
    skip = false;
    return tok_at;
}

// Text of a value for output (max 80 bytes, not 0-terminated); returns the length.
static byte val_text(Val* v, char* o) {
    if (v->t == 'C') {
        byte n = v->len > 80 ? 80 : v->len;
        memcpy(o, v->s, n);
        return n;
    }
    if (v->t == 'N') {
        byte w = v->w < 20 ? v->w : 20;
        if (fmt_num(v->n, v->dec, v->dec, w, o)) return w;
        // wider than the column: better out of line than not at all
        if (!fmt_num(v->n, v->dec, v->dec, 20, o)) { memset(o, '*', w); return w; }
        byte i = 0;
        while (o[i] == ' ') i++;
        memmove(o, o + i, 20 - i);
        return 20 - i;
    }
    if (v->t == 'D') {
        memset(o, ' ', 10);
        if (v->n) {
            char ymd[11];
            digits(v->n, ymd);
            Dbf::format_date(ymd, o);
        }
        return 10;
    }
    memcpy(o, v->n ? ".T." : ".F.", 3);
    return 3;
}

// Store a value into field f of rec_buf.
static void store(byte f, Val* v) {
    const Dbf::FieldDesc& fd = table.field(f);
    char* dst = table.rec_buf + table.field_offset[f];
    byte w = fd.length;
    char t = fd.type == 'F' ? 'N' : fd.type;
    if (t == 'M') { fail("Memo field"); return; }
    if (!check(v, t)) return;
    if (t == 'C') {
        memset(dst, ' ', w);
        memcpy(dst, v->s, v->len < w ? v->len : w);
    } else if (t == 'N') {
        char s[24];
        if (w > 20 || !fmt_num(v->n, v->dec, fd.decimals, w, s)) {
            fail_name("Numeric overflow", fd.name);
            return;
        }
        memcpy(dst, s, w);
    } else if (t == 'D') {
        char ymd[11];
        memset(dst, ' ', 8);
        if (v->n) { digits(v->n, ymd); memcpy(dst, ymd, 8); }
    } else {
        dst[0] = v->n ? 'T' : 'F';
    }
}

// ---- Scope and the record loop -------------------------------------------------------

enum { SC_DEFAULT, SC_ALL, SC_NEXT, SC_RECORD, SC_REST };

static const char* const clause_words[] = {"ALL", "REST", "NEXT", "RECORD", "FOR", "OFF", "TO"};

// Is the current token the start of a clause? Its number in clause_words, from 1; else
// 0.
static byte clause_word() {
    for (byte i = 0; i < 7; i++)
        if (kw(clause_words[i])) return i + 1;
    return 0;
}

// Scope and condition clauses. True if one was read.
static bool clause() {
    // c: 1 ALL, 2 REST, 3 NEXT, 4 RECORD, 5 FOR, 6 OFF, 7 TO
    byte c = clause_word();
    if (!c) return false;
    next();
    if (c <= 2) scope = c == 1 ? SC_ALL : SC_REST;
    else if (c <= 4) {
        scope = c == 3 ? SC_NEXT : SC_RECORD;
        if (tok != T_NUM || tdec) fail("Syntax error");
        scope_n = (word)tnum;
        next();
    } else if (c == 5) { for_src = tok_at; has_for = true; skip_expr(); }
    else if (c == 6) off_clause = true;
    else if (kw("PRINT")) { to_dev = 4; next(); }
    else if (kw("FILE")) {
        // TO FILE name, on the table's drive: "S0:name" in line_buf, opened later
        char* d = line_buf;
        strcpy(d, "S0:");
        d += 3;
        const char* p = lp;
        while (*p == ' ') p++;
        byte n = 0;
        while (*p && *p != ' ' && n < 16) d[n++] = *p++;
        d[n] = 0;
        rewind_to(p);
        if (!strchr(d, '.')) strcat(d, ".txt");
        to_dev = dbf_device;
    } else fail("TO PRINT or TO FILE?");
    return true;
}

// The rest of the line may hold nothing but clauses.
static bool only_clauses() {
    while (!failed && tok != T_END)
        if (!clause()) { fail("Syntax error"); return false; }
    return !failed;
}

// Does the current record pass the FOR condition (if there is one)?
static bool cond_true(bool has, const char* src) {
    return !has || truth(eval_at(src));
}

// Visit the records of the scope; 'fn' gets each one that passes FOR (already in
// rec_buf). 'def_all': the default scope is ALL, else it is the current record (unless
// FOR is given). 'modifies': records are changed. Returns the number of records passed
// to fn.
static word visit(bool def_all, bool modifies, bool (*fn)(word rec)) {
    word t = total();
    if (!t) { fail("No records"); return 0; }
    // sc, n: the scope to use, with the default filled in; first, count: the positions to visit
    byte sc = scope;
    word n = scope_n;
    if (sc == SC_DEFAULT) {
        sc = SC_ALL;
        if (!def_all && !has_for) { sc = SC_NEXT; n = 1; }
    }
    word first = 0, count = t;
    if (sc == SC_REST || sc == SC_NEXT) {
        first = pos;
        count = t - pos;
        if (sc == SC_NEXT && n < count) count = n;
    } else if (sc == SC_RECORD) {
        if (!n || n > table.record_count()) { fail("No such record"); return 0; }
        count = 1;
    }
    // Changes in index order can move records in the index: go by record
    // number for ALL, or note the records of REST/NEXT first.
    // Imagine REPLACE LASTNAME WITH "Aa" while going through the records by LASTNAME: every record
    // changed moves to the front, and the ones behind it are skipped or done twice.
    bool natural = modifies && sc == SC_ALL && !filtered && use_index;
    bool noted = modifies && !natural && !filtered && use_index && sc != SC_RECORD;
    if (noted) {
        if (count > MAX_RESULTS) { fail("Too many - use ALL"); return 0; }
        for (word i = 0; i < count; i++) result_set(i, rec_at(first + i));
    }
    if (natural) count = table.record_count();

    word done = 0;
    for (word i = 0; i < count && !failed && !stop; i++) {
        word rec = sc == SC_RECORD ? n - 1 : natural ? i : noted ? result_get(i) : rec_at(first + i);
        if (table.read_record(rec) != Dbf::OK) { fail("Read error"); break; }
        cur_rec = rec;
        if (!natural && sc != SC_RECORD) pos = first + i;
        if (!cond_true(has_for, for_src)) continue;
        if (failed) break;
        done++;
        if (!fn(rec)) break;
        if (C::poll_key() == KEY_STOP) stop = true;
    }
    if (sc == SC_RECORD || natural) {
        word p = pos_of(cur_rec);
        if (p < total() && rec_at(p) == cur_rec) pos = p;
    }
    return done;
}

// expression list up to a clause word: col_src/col_end, ncols
static void expr_list() {
    while (tok != T_END && !failed && !clause_word()) {
        if (ncols == MAX_COLS) { fail("Too many"); return; }
        col_src[ncols] = tok_at;
        col_end[ncols] = skip_expr();
        ncols++;
        if (tok != T_COMMA) break;
        next();
    }
}

// The value of column i for the current record. LIST without expressions shows the
// fields themselves ('use_fields').
static Val* col_value(byte i) {
    if (use_fields) {
        vsp = 0;
        Val* v = push();
        field_val(i, v);
        return v;
    }
    return eval_at(col_src[i]);
}

// A column's heading: the expression as it was typed, or the field name. Not
// 0-terminated.
static const char* col_name(byte i, byte& len) {
    if (use_fields) {
        const char* nm = table.field(i).name;
        len = (byte)strlen(nm);
        return nm;
    }
    len = (byte)(col_end[i] - col_src[i]);
    while (col_src[i][len - 1] == ' ') len--;        // (blanks before the next word)
    return col_src[i];
}

// ---- LIST / DISPLAY -------------------------------------------------------------------

// One line of a LIST. The first one also prints the heading.
static bool list_one(word rec) {
    char t[84];
    if (!header_done) {
        // column widths from this first record: the value, or the heading if longer
        for (byte i = 0; i < ncols && !failed; i++) {
            byte w = val_text(col_value(i), t), hl;
            col_name(i, hl);
            col_w[i] = w > hl ? w : hl;
        }
        if (failed) return false;
        if (!off_clause) out("Record#  ");
        for (byte i = 0; i < ncols; i++) {
            byte hl;
            const char* h = col_name(i, hl);
            if (hl > col_w[i]) hl = col_w[i];
            for (byte k = 0; k < hl; k++) t[k] = up(h[k]);
            out_chars(t, hl);
            out_spaces(col_w[i] - hl + 1);
        }
        newline();
        header_done = true;
    }
    if (!off_clause) {
        out_num(rec + 1, 7);
        out(table.is_deleted() ? " *" : "  ");
    }
    for (byte i = 0; i < ncols && !failed; i++) {
        byte n = val_text(col_value(i), t);
        if (failed) break;
        out_chars(t, n);
        if (i + 1 < ncols) out_spaces(n < col_w[i] ? col_w[i] - n + 1 : 1);
    }
    newline();
    return !failed && !stop;
}

// LIST TO FILE: open the file named in line_buf ("S0:name") for writing.
// Asks before replacing one.
static bool open_file() {
    char* p = line_buf;
    name_to_petscii(p + 3);
    if (!strcmp(p + 3, dbf_name)) { fail("That is the open table"); return false; }
    char* cmd = heap;                            // (not used before the first record)
    strcpy(cmd, p + 1);                          // 0:name,S,W
    strcat(cmd, ",S,W");
    for (byte tries = 0; ; tries++) {
        krnio_setnam(cmd);
        krnio_open(LFN_OUT, to_dev, 6);
        // (63 is FILE EXISTS)
        byte st = table.drive_status(nullptr, 0);
        if (st < 20) return true;
        krnio_close(LFN_OUT);
        if (st != 63 || tries) { fail(table.last_status()); return false; }
        if (ask("That file exists - replace it? Y/N") != 'y') { stop = true; return false; }
        table.dos_command(p);                    // S0:name
    }
}

// LIST and DISPLAY; they differ in the records they take by themselves.
static void cmd_list(bool display) {
    while (!failed && tok != T_END) {
        if (clause()) continue;
        if (ncols) { fail("Syntax error"); return; }
        expr_list();
    }
    if (failed) return;
    use_fields = !ncols;
    if (use_fields) ncols = table.field_count();
    header_done = false;
    if (to_dev == 4) {
        krnio_setnam("");                        // the printer in lower case mode
        krnio_open(LFN_OUT, 4, 7);
    } else if (to_dev && !open_file()) {
        to_dev = 0;
        return;
    }
    lb_n = 0;
    if (!failed) visit(!display, false, list_one);
    if (to_dev) {
        if (lb_n) newline();
        krnio_close(LFN_OUT);
        // a full disk shows when the file is closed
        if (to_dev != 4 && table.drive_status(nullptr, 0) >= 20) fail(table.last_status());
    }
}

// ---- REPLACE / DELETE / RECALL -----------------------------------------------------------

// Store the changed record in memory, and keep the index in step.
static bool keep_record(word rec) {
    if (table.write_record() == Dbf::ERR_FULL) {
        fail("Buffer full: F6, then REST");
        table.invalidate();
        return false;
    }
    if (have_index) index.update(table, rec);
    return true;
}

// REPLACE for one record: all or none of its fields are changed.
static bool replace_one(word rec) {
    for (byte i = 0; i < ncols && !failed; i++)
        store(rep_field[i], eval_at(col_src[i]));
    if (failed) { table.invalidate(); return false; }
    return keep_record(rec);
}

// DELETE or RECALL for one record.
static bool delete_one(word rec) {
    table.set_deleted(del_flag);
    return keep_record(rec);
}

// REPLACE: read the pairs "field WITH expression", then do it.
static void cmd_replace() {
    while (!failed && tok != T_END) {
        if (clause()) continue;
        if (tok != T_ID) { fail("Syntax error"); return; }
        int f = field_no(tname);
        if (f < 0) { fail_name("Variable not found", tname); return; }
        next();
        if (!kw("WITH")) { fail("Syntax error"); return; }
        next();
        if (ncols == MAX_COLS) { fail("Too many"); return; }
        rep_field[ncols] = (byte)f;
        col_src[ncols] = tok_at;
        col_end[ncols] = skip_expr();
        ncols++;
        if (tok == T_COMMA) next();
    }
    if (failed) return;
    if (!ncols) { fail("Syntax error"); return; }
    word n = visit(false, true, replace_one);
    if (!failed) out_count(n, "replaced");
}

// DELETE and RECALL.
static void cmd_delete(bool del) {
    del_flag = del;
    if (!only_clauses()) return;
    word n = visit(false, true, delete_one);
    if (!failed) out_count(n, del ? "deleted" : "recalled");
}

// ---- COUNT / SUM -------------------------------------------------------------------------

// COUNT: visit() does the counting.
static bool count_one(word rec) {
    (void)rec;
    return true;
}

// SUM: add this record's values to the totals.
static bool sum_one(word rec) {
    (void)rec;
    for (byte i = 0; i < ncols && !failed; i++) {
        Val* v = col_value(i);
        if (!check(v, 'N')) return false;
        Val* s = push();
        set_num(s, sums[i], sum_dec[i]);
        align(s, v);
        sums[i] = add(s->n, v->n);
        sum_dec[i] = s->dec;
    }
    return !failed;
}

// COUNT
static void cmd_count() {
    if (!only_clauses()) return;
    word n = visit(true, false, count_one);
    if (!failed) out_count(n, "");
}

// SUM: the totals, one per line.
static void cmd_sum() {
    while (!failed && tok != T_END) {
        if (clause()) continue;
        if (ncols) { fail("Syntax error"); return; }
        expr_list();
    }
    if (failed) return;
    if (!ncols) { fail("SUM what?"); return; }
    use_fields = false;
    for (byte i = 0; i < ncols; i++) { sums[i] = 0; sum_dec[i] = 0; }
    word n = visit(true, false, sum_one);
    if (failed || stop) return;
    out_count(n, "summed");
    char t[24], h[40];
    for (byte i = 0; i < ncols; i++) {
        byte hl;
        const char* nm = col_name(i, hl);
        if (hl > 38) hl = 38;
        for (byte k = 0; k < hl; k++) h[k] = up(nm[k]);
        h[hl] = 0;
        out(h);
        out(" = ");
        if (!fmt_num(sums[i], sum_dec[i], sum_dec[i], 20, t)) strcpy(t, "***");
        byte s = 0;
        while (t[s] == ' ') s++;
        out_line(t + s);
    }
}

// ---- GO / SKIP / ? ----------------------------------------------------------------------

// Go to a record by its number.
static void go_record(word rec) {
    // p: its position in what is shown now, if it is
    word p = pos_of(rec);
    if (rec >= table.record_count()) fail("No such record");
    else if (p >= total() || rec_at(p) != rec) fail("Not in the search result");
    else pos = p;
}

// GO n, GO TOP, GO BOTTOM
static void cmd_go() {
    word t = total();
    if (!t) fail("No records");
    else if (kw("TOP")) pos = 0;
    else if (kw("BOTTOM")) pos = t - 1;
    else if (tok == T_NUM && !tdec) go_record((word)tnum - 1);
    else fail("Syntax error");
}

// "?" calculates for the current record.
static void cmd_print() {
    if (total()) {
        cur_rec = rec_at(pos);
        table.read_record(cur_rec);
    }
    char t[84];
    while (!failed && tok != T_END) {
        const char* src = tok_at;
        skip_expr();
        const char* after = tok_at;
        byte n = val_text(eval_at(src), t);
        if (failed) return;
        out_chars(t, n);
        rewind_to(after);
        if (tok == T_COMMA) { next(); out(" "); }
        else if (tok != T_END) { fail("Syntax error"); return; }
    }
}

static const char* const help_text[] = {
    "LIST/DISPLAY [expr,..] [OFF] [TO PRINT|TO FILE x]  REPLACE f WITH expr,..  DELETE",
    "RECALL  COUNT  SUM expr,..   [ALL|NEXT n|RECORD n|REST] [FOR cond]   GO n   ? expr",
    "UPPER TRIM LEN SUBSTR LEFT RIGHT STR VAL INT CTOD DTOC YEAR MONTH DAY RECNO IIF"
};

// ---- The prompt ----------------------------------------------------------------------

static const char* const verbs[] = {
    "LIST", "DISPLAY", "REPLACE", "DELETE", "RECALL", "COUNT", "SUM", "GOTO", "GO",
    "HELP", "CLEAR", "QUIT"
};

// Run one command line; false to leave the prompt. The verbs' numbers are their places
// in verbs[].
static bool execute() {
    err = nullptr;
    failed = false;
    err_name[0] = 0;
    stop = false;
    lines = 0;
    scope = SC_DEFAULT;
    scope_n = 0;
    has_for = false;
    to_dev = 0;
    off_clause = false;
    ncols = 0;
    cur_rec = total() ? rec_at(pos) : 0;

    rewind_to(cmdline);
    // v: which verb, 12 if none
    byte v = 0;
    while (v < 12 && !kw(verbs[v])) v++;
    if (tok == T_END) return true;
    if (tok == T_QUEST) { next(); cmd_print(); }
    else if (tok == T_NUM) go_record((word)tnum - 1);
    else {
        if (v < 12) next();
        switch (v) {
        case 0: case 1:  cmd_list(v == 1); break;
        case 2:          cmd_replace(); break;
        case 3: case 4:  cmd_delete(v == 3); break;
        case 5:          cmd_count(); break;
        case 6:          cmd_sum(); break;
        case 7: case 8:  cmd_go(); break;
        case 9:          for (byte i = 0; i < 3; i++) out_line(help_text[i]); break;
        case 10:         out_clear(); break;
        case 11:         return false;
        default:         fail("Unknown command");
        }
    }
    if (ox) newline();
    if (failed) {
        out("*** ");
        out(err);
        if (err_name[0]) { out(": "); out(err_name); }
        newline();
    } else if (stop) {
        out_line("*** Interrupted");
    }
    return true;
}

// The "." key: read commands and run them until RUN/STOP or QUIT.
__noinline static void prompt_loop() {
    // The history survives other overlays; start afresh after a new program start.
    if (memcmp(magic, "DOT!", 4)) {
        memset(history, 0, HIST_N * 80);
        memcpy(magic, "DOT!", 4);
    }
    out_clear();
    out_line("C64 BASE " APP_VERSION "  (" __DATE__ ")");
    C::set_attr(0, ROW_HELP, 80, COL_BAR_FG, COL_BAR_BG);
    C::print_field(0, ROW_HELP,
        " Commands: LIST DISPLAY REPLACE DELETE COUNT SUM GO HELP  \x18-Last  STOP-Back", 80);
    // hist: which remembered command is shown; HIST_N: none, a new one
    byte hist = HIST_N;
    for (;;) {
        title_bar();
        C::set_attr(0, PROMPT_ROW, 80, COL_FG, COL_BG);
        C::print_field(0, PROMPT_ROW, ".", 80);
        cmdline[0] = 0;
        byte k;
        for (;;) {
            k = C::input(2, PROMPT_ROW, 78, cmdline, LINE_MAX);
            if (k != KEY_UP && k != KEY_DOWN) break;
            // older / newer commands
            if (k == KEY_UP && hist && history[(hist - 1) * 80]) hist--;
            else if (k == KEY_DOWN && hist < HIST_N) hist++;
            if (hist < HIST_N) strcpy(cmdline, history + hist * 80);
            else cmdline[0] = 0;
            C::print_field(2, PROMPT_ROW, "", 78);
        }
        if (k == KEY_STOP) break;
        if (k != KEY_ENTER) continue;
        if (cmdline[0]) {
            memmove(history, history + 80, (HIST_N - 1) * 80);     // newest last
            strcpy(history + (HIST_N - 1) * 80, cmdline);
        }
        hist = HIST_N;
        if (ox) newline();
        out(". ");
        out_line(cmdline);
        if (!execute()) break;
    }
    drawn_top = 0xFFFF;                      // the main screen shows the current record
    help_bar();
    message("");
}

// The command line, with its own stack (see app.h): each level of brackets or functions
// takes some 65 bytes of it. (volatile: else the optimiser thinks nobody needs this.)
static word old_sp = 0;
__noinline void dot_prompt() {
    __asm volatile {
        lda __sp
        sta old_sp
        lda __sp + 1
        sta old_sp + 1
        lda #<CMD_STACK_TOP
        sta __sp
        lda #>CMD_STACK_TOP
        sta __sp + 1
        // (In here the program runs on the other stack. It must be a JSR to a function that isn't
        // "inlined", so that all of it, and nothing else, uses that stack.)
        jsr prompt_loop
        lda old_sp
        sta __sp
        lda old_sp + 1
        sta __sp + 1
    }
}
