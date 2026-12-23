// run.py: -dFD_ARENA=5000 -dPOOL_BYTES_OVERRIDE=1000
// The form designer, with keys at random. To be fast it only draws again what changed; before
// every key the screen is compared with one that is drawn completely. And whatever comes
// out must be the same after saving and loading.
#define MAIN_END 0xd800                      // (no search results here)
#define ROUND_TRIP
#include "formtest.h"
#define line design_line
#define say design_say
#include "ovl_form.cpp"
#undef line
#undef say

static char seen[ROWS][80];
static unsigned keys_seen;
static char keys[1100];
static void look(void) {
    keys_seen++;
    for (byte r = 0; r < ROWS; r++) memcpy(seen[r], fs_screen[TOP + r], 80);
    draw_all();
    for (byte r = 0; r < ROWS; r++) if (memcmp(seen[r], fs_screen[TOP + r], 80)) {
        checks++;
        if (failed_at("the screen is not what the form looks like", __LINE__)) {
            say("     keys: "); for (const char* p = keys; *p && p < fs_keys; p++) put_ch(*p); say("\n");
            char t[81]; t[80] = 0; memcpy(t, seen[r], 80); say("     screen row "); say_num(TOP + r); say("\n     |"); say(t); say("|\n     |"); memcpy(t, fs_screen[TOP + r], 80); say(t); say("|\n");
            for (byte i = 0; i < nb; i++) { say("     box "); say_num(boxes[i].r1); put_ch(' '); say_num(boxes[i].c1); put_ch(' '); say_num(boxes[i].r2); put_ch(' '); say_num(boxes[i].c2); say("\n"); }
        }
        return;
    }
}
static unsigned seed = 12321;
static byte rnd(byte n) { seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8; return (byte)((seed >> 4) % n); }
static const char* const moves[] = {"{RIGHT}", "{LEFT}", "{DOWN}", "{UP}", "{RIGHT}{RIGHT}{RIGHT}", "{DOWN}{DOWN}{DOWN}", "{HOME}", "{CLR}", "{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}"};
static const char* const acts[] = {"{RET}", "{RET}", "{RET}", "{F3}", "{F3}", "{F4}", "a", "b c", " ", "x \"y", "it's ", "{DEL}", "-", "+", "{F1}{DOWN}{RET}", "{F1}{RET}", "{RET}{RIGHT}{DOWN}{RET}", "{F3}{DOWN}{RIGHT}{RIGHT}{F3}{RET}", "{SRET}", "{F2}", "{F5}"};
int main() {
    setup();
    fs_hook = look;
    for (byte round = 0; round < 60; round++) {
        check_info = round; SECTION("random keys");
        if (round % 5 == 0) { fs_hook = nullptr; setup(); fs_hook = look; }
        strcpy(keys, "{F8}");
        for (byte i = 0; i < 40 && strlen(keys) < 1040; i++) strcat(keys, rnd(3) ? moves[rnd(sizeof(moves) / 2)] : acts[rnd(sizeof(acts) / 2)]);
        fs_keys = keys; fs_waits = 0; app_loop(); checks++;           // (without keys it leaves by itself)
        fs_hook = nullptr;
        CHECK(!nf || save());
        if (nf && !changed) { SECTION("save and load"); redraw_all(); TYPE("{HOME}"); round_trip(); }
        fs_hook = look;
    }
    CHECK(keys_seen > 500);
    return finish(HANGS);
}
