// cmdtest.h - a small table and a way to run commands, for test_expr and test_cmd
#define IMG_SIZE 500
#include "apptest.h"
#include "makedbf.h"
#include "ovl_cmd.cpp"                 // (included, to call execute() directly)
bool startup_open() { return false; } bool confirm_discard() { return true; } void cmd_save() {} void cmd_menu() {} void cmd_search() {}
void run_search() {} void cmd_export() {} bool open_named(const char*, byte) { return false; } bool design_new() { return false; }
bool design_modify() { return false; } void design_form() {} void load_form() {}

static const MF f[] = {{"NAME", 'C', 8, 0}, {"AMT", 'N', 8, 2}, {"DAY", 'D', 8, 0}, {"OK", 'L', 1, 0}, {"NUM", 'N', 3, 0}};
static const char* const recs[][5] = {{"Smith", "10.00", "20200214", "T", "1"}, {"Jones", "-2.50", "19991231", "F", "2"},
    {"smithy", "0.05", "", "?", "3"}, {"Brown", "1000.00", "20210101", "T", "4"}, {"", "", "20200301", "F", ""}, {"Adams", "3.33", "20200229", "Y", "6"}};
static const byte RN = 6;
static void nothing(byte, word, word) {}
static void setup(void) {
    fd_reset();
    m_begin(f, 5, RN);
    for (byte i = 0; i < RN; i++) {
        m_text(" ");
        for (byte k = 0; k < 5; k++) {
            byte n = f[k].len, l = strlen(recs[i][k]);
            if (f[k].type != 'N') m_text(recs[i][k]);
            for (byte j = l; j < n; j++) m_text(" ");
            if (f[k].type == 'N') m_text(recs[i][k]);
        }
    }
    m_end("T.DBF");
    strcpy(dbf_name, "T.DBF"); strcpy(idx_name, "T.64X");
    EQ(table.open("T.DBF"), Dbf::OK);
    index.set_storage((Dbf::IndexEntry*)pool, 40);
    table.attach_work_buffer(pool + 480, POOL_BYTES - 480);
    index.build_file(table, 0, "T.64X", pool, 480, nothing);
    have_index = true; use_index = false;
    ovl_there = 1 << OVL_CMD;
    pos = 0;
    redraw_all();
}
// Run a command and give what it printed last: the lowest line that isn't empty, or the one
// 'up' lines higher
static const char* c(const char* text, byte up = 0) {
    out_clear();
    fs_keys = "";
    fs_waits = 0;
    strcpy(cmdline, text);
    execute();
    byte r = OUT_BOT;
    while (r > OUT_TOP && !line(r)[0]) r--;
    return line(r - up);
}
static const char* q(const char* expr) {             // the value of an expression
    static char l[90];
    strcpy(l, "? ");
    strcat(l, expr);
    return c(l);
}

// Tables of commands (or expressions) and what must come out, in pairs
__noinline static void table_(const char* const* t, byte n, bool value, int at) {
    for (byte i = 0; i < n; i += 2) {
        const char* r = value ? q(t[i]) : c(t[i]);
        checks++;
        if (strcmp(r, t[i + 1]) && failed_at(t[i], at)) {
            say("     gives '"); say(r); say("', should be '"); say(t[i + 1]); say("'\n");
        }
    }
}
#define VALUES(t)   table_(t, sizeof(t) / sizeof(t[0]), true, __LINE__)
#define COMMANDS(t) table_(t, sizeof(t) / sizeof(t[0]), false, __LINE__)
