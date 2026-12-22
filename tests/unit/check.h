// check.h - what every unit test uses. A test program calls CHECK(condition), EQ(number,
// expected) or STR(text, expected) as often as it likes and ends with "return finish(HANGS);" (HANGS: see fakeio.h). The
// output is read by tests/run.py.
//
// (No printf: Oscar64's stdio brings the real file library along.)
#ifndef CHECK_H
#define CHECK_H
#include <string.h>
#include <c64/types.h>

static unsigned long checks;
static unsigned fails;
static const char* section_name = "";
static long check_info;            // shown with a failure, e.g. a loop counter

static void put_ch(char c) {
    __asm {
        lda c
        jsr $ffd2
    }
}
static void say(const char* s) {
    for (; *s; s++) put_ch(*s == '\n' ? 13 : *s < ' ' || *s > '~' ? '~' : *s);
}
static void say_num(long v) {
    char d[12];
    byte n = 0;
    if (v < 0) { put_ch('-'); v = -v; }
    unsigned long u = v;
    do { d[n++] = '0' + (byte)(u % 10); u /= 10; } while (u);
    while (n) put_ch(d[--n]);
}

static bool failed_at(const char* what, int line) {
    if (++fails > 25) return false;
    say("FAIL line "); say_num(line); say(" ["); say(section_name); say(", "); say_num(check_info); say("]: ");
    say(what); say("\n");
    return true;
}
static void eq_num(long a, long b, const char* what, int line) {
    checks++;
    if (a == b || !failed_at(what, line)) return;
    say("     is "); say_num(a); say(", should be "); say_num(b); say("\n");
}
static void eq_str(const char* a, const char* b, const char* what, int line) {
    checks++;
    if (!strcmp(a, b) || !failed_at(what, line)) return;
    say("     is '"); say(a); say("', should be '"); say(b); say("'\n");
}
static void check_it(bool ok, const char* what, int line) {
    checks++;
    if (!ok) failed_at(what, line);
}
#define CHECK(c)    check_it(c, #c, __LINE__)
#define EQ(a, b)    eq_num((long)(a), (long)(b), #a, __LINE__)
#define STR(a, b)   eq_str(a, b, #a, __LINE__)
#define SECTION(s)  do { section_name = s; check_info = 0; } while (0)

static int finish(unsigned hangs) {
    section_name = "all of it";
    eq_num(hangs, 0, "reads from a channel that has ended", 0);
    say("RESULT "); say_num(checks); say(" checks, "); say_num(fails); say(" failed\n");
    return fails ? 1 : 0;
}
#endif
