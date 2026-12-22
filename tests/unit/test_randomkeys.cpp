// run.py: -dFD_ARENA=4300 -dPOOL_BYTES_OVERRIDE=2600
// The main program with keys at random: going around, editing, adding, deleting, finding,
// changing the order. Before every key the screen is compared with one that is drawn
// completely, and the index with the table. At the end all records must survive saving.
#include "edittest.h"
void refresh(void);
static char seen[23][80];
static char keys[700];
static unsigned looks;
static void where(void) { say("     keys: "); for (const char* p = keys; *p && p < fs_keys; p++) put_ch(*p); say("\n"); }

static void check_order(void) {                      // every record once, in the right order
    static byte there[60]; memset(there, 0, 60);
    byte n = table.record_count();
    checks++;
    if (index.count() != n) { if (failed_at("the index has not all records", __LINE__)) where(); return; }
    char last[24], now[24]; last[0] = 0;
    byte fld = index.field();
    for (byte i = 0; i < n; i++) {
        unsigned r = index.rec_no(i);
        if (r >= n || there[r]) { if (failed_at("a record is twice in the index", __LINE__)) where(); return; }
        there[r] = 1;
        if (fld) continue;
        table.read_record(r); table.format_field(0, now); now[10] = 0;
        for (byte k = 0; now[k]; k++) if (now[k] >= 'a' && now[k] <= 'z') now[k] -= 32;
        if (strcmp(last, now) > 0) { if (failed_at("the index is not in order", __LINE__)) { where(); say(last); say(" before "); say(now); say("\n"); } return; }
        strcpy(last, now);
    }
}
static void look(void) {
    looks++;
    for (byte r = 0; r < 23; r++) memcpy(seen[r], fs_screen[r], 80);
    byte fg = last_msg_fg;
    static char msg[81]; strcpy(msg, last_msg);
    drawn_top = 0xFFFF; redraw_all(); refresh();
    message(msg, fg);
    for (byte r = 0; r < 23; r++) if (memcmp(seen[r], fs_screen[r], 80)) {
        checks++;
        if (failed_at("the screen is not what it should be", __LINE__)) {
            where(); say("     row "); say_num(r); say("\n     |");
            char t[81]; t[80] = 0; memcpy(t, seen[r], 80); say(t); say("|\n     |"); memcpy(t, fs_screen[r], 80); say(t); say("|\n");
        }
        break;
    }
    check_order();
}
static unsigned seed = 5;
static byte rnd(byte n) { seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8; return (byte)((seed >> 4) % n); }
static const char* const acts[] = {"{UP}", "{DOWN}", "{DOWN}", "{LEFT}", "{RIGHT}", "+", "-", "{HOME}", "{CLR}", "{F3}", "{F5}", "{F4}", "{F4}",
    "{RET}{CLR}Mm{SRET}", "{RET}{CLR}zz top{RET}{SRET}", "{RET}{CLR}{SRET}", "{RET}abc{STOP}", "{RET}{DOWN}{CLR}5{F4}{SRET}", "{RET}{DOWN}{CLR}9999999{SRET}{STOP}", "{RET}{UP}n{SRET}",
    "{RET}{DEL}{DEL}{SRET}", "{RET}{DOWN}{DOWN}{CLR}31/02/2001{SRET}{STOP}", "{F2}Newest{SRET}{STOP}", "{F2}{STOP}", "{F2}Abc{RET}{RET}7{RET}1/2/1999{RET}y{SRET}{STOP}", "{F2}{SRET}{STOP}",
    "{F1}name2{RET}", "{F1}zzz{RET}", "{F1}{RET}", "{F1}abc{STOP}", "{F1}-5{RET}", "{F6}", "{F7}", "x", "{F1}1/1/1991{RET}"};
int main() {
    for (byte round = 0; round < 40; round++) {
        SECTION("random keys");
        fs_main_hook = nullptr; clear_search(); setup(round % 6 == 5 ? 1 : 10 + round % 20, round % 4 == 3 ? 2 : 0); fs_main_hook = look; SECTION("random keys");
        check_info = round; keys[0] = 0;
        for (byte i = 0; i < 16 && strlen(keys) < 640; i++) strcat(keys, acts[rnd(sizeof(acts) / 2)]);
        fs_keys = keys; fs_waits = 0; app_loop();              // (without keys it leaves the editor by itself)
        SECTION("save and open again");
        static char was[60][38];
        byte n = table.record_count();
        for (byte i = 0; i < n; i++) { table.read_record(i); memcpy(was[i], table.rec_buf, 37); }
        EQ(table.save(), Dbf::OK); table.close(); EQ(table.open("P.DBF"), Dbf::OK); EQ(table.record_count(), n);
        for (byte i = 0; i < n; i++) { check_info = i; table.read_record(i); CHECK(!memcmp(was[i], table.rec_buf, 37)); }
    }
    CHECK(looks > 500);
    return finish(HANGS);
}
