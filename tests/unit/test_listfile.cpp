// run.py: -dFD_ARENA=5900 -dPOOL_BYTES_OVERRIDE=1000
// The command line: lists to a file, and unreadable and empty tables.
#include "cmdtest.h"

static bool txt(const char* name, const char* want) {
    FakeFile* g = fd_find(name);
    bool there = g != nullptr;
    if (!there || g->open_w) return false;
    if (g->len == strlen(want) && !memcmp(g->data, want, g->len)) return true;
    for (unsigned i = 0; i < g->len; i++) put_ch(g->data[i] == 10 ? '/' : g->data[i]);
    return false;
}
static const char* ck(const char* text, const char* keys) { fs_keys = keys; out_clear(); strcpy(cmdline, text); execute(); byte r = OUT_BOT; while (r > OUT_TOP && !line(r)[0]) r--; return line(r); }
__noinline static void to_file(void) {
    SECTION("TO FILE"); setup();
    c("list off name, amt for num<3 to file l1"); CHECK(txt("L1.TXT", "NAME     AMT      \r\nSmith       10.00\r\nJones       -2.50\r\n             0.00\r\n"));
    EQ(fd_open_channels(), 2);
    ck("list off num to file l1", "n"); ck("list off num record 1 to file l1", "y"); CHECK(txt("L1.TXT", "NUM \r\n  1\r\n"));
    STR(c("list to file t.dbf"), "*** That is the open table"); c("list to file a.b"); CHECK(fd_find("A.B") != nullptr);
    fd_quota = 700; STR(c("list to file big"), "*** 72,DISK FULL,00,00"); fd_quota = 5900; fd_protected = true; STR(c("list to file no"), "*** 26,WRITE PROTECT ON,18,00"); fd_protected = false; EQ(fd_open_channels(), 2);
    SECTION("read errors stop a command"); table.attach_work_buffer(nullptr, 0); table.invalidate(); fd_bad_file = "T.DBF"; fd_bad_at = 193 + 29 * 3; STR(c("count"), "*** Read error"); STR(c("sum amt"), "*** Read error"); fd_bad_file = nullptr;
    SECTION("an empty table"); m_begin(f, 5, 0); m_end("T.DBF"); table.open("T.DBF"); pos = 0; have_index = use_index = false; static const char* const t7[] = {
        "list", "*** No records", "count", "*** No records", "go top", "*** No records", "? 1+1", "2",
    };
    COMMANDS(t7);
}
int main() { setup(); to_file(); return finish(HANGS); }
