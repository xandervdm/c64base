// apptest.h - for tests of the program itself: main.cpp and one or two overlays together in one
// piece of memory, on the fake drive, screen and keyboard. See tests/run.py for what is
// changed in the copies of the sources.
//
//   TYPE("{F1}lon{RET}")    press keys; the main loop runs until they are used up
//   STR(line(23), "Found")  what is on a line of the screen, without blanks around it
#ifndef APPTEST_H
#define APPTEST_H
#include "check.h"
#include "app.h"
#include <fake/fakeio.h>
#pragma section(arena, 0, , , bss)
// (BIG_OVERLAY: for tests with CBFILE, more room for code; the buffers of the other overlays at
// $F600 aren't needed then)
#ifndef MAIN_END
#define MAIN_END 0xd000                      // (above are the search results, up to $D800)
#endif
#ifdef BIG_OVERLAY
#pragma region(main, 0x0a00, MAIN_END, , , {code, data, bss, heap, stack, dbf_fcode, dbf_fdata, dbf_scode, dbf_sdata, ostamp1, ocode1, odata1})
#pragma region(arena, 0xdc00, 0xfe00, , , {arena, buffers})
#else
#pragma region(main, 0x0a00, MAIN_END, , , {code, data, bss, heap, stack, dbf_fcode, dbf_fdata, dbf_scode, dbf_sdata, ostamp1, ocode1, odata1, ostamp2, ocode2, odata2, ostamp3, ocode3, odata3, ostamp4, ocode4, odata4, ostamp6, ocode6, odata6, buffers})
#pragma region(arena, 0xdc00, 0xf600, , , {arena})
#endif
#ifndef TEST_STACK
#define TEST_STACK 1200
#endif
#pragma stacksize(TEST_STACK)
#pragma heapsize(0)
#pragma compile("main.cpp")

int app_main();
int app_loop();
void redraw_all();
static unsigned ovl_there;                  // bit n: overlay n is part of this test
static unsigned ovl_missing;                // ... was asked for but isn't
bool use_overlay(byte id) {
    index.release();
    if (ovl_there & (1 << id)) return true;
    ovl_missing |= 1 << id;
    return false;
}
void start_screen() {}

static char line_[81];
static const char* line(byte row) {
    memcpy(line_, fs_screen[row], 80);
    byte n = 80;
    while (n && line_[n - 1] == ' ') n--;
    line_[n] = 0;
    const char* p = line_;
    while (*p == ' ') p++;
    return p;
}
__noinline static bool on_screen(const char* s) {
    byte n = strlen(s);
    for (byte r = 0; r < 25; r++) for (byte c = 0; c + n <= 80; c++)
        if (!memcmp(fs_screen[r] + c, s, n)) return true;
    return false;
}
static void show_screen(void) {
    for (byte r = 0; r < 25; r++) { fs_screen[r][80] = 0; say("|"); say(fs_screen[r]); say("|\n"); }
}
static void type_at(const char* keys, int at) {
    fs_keys = keys;
    fs_waits = 0;
    app_loop();
    checks++;
    if (fs_waits && failed_at("the program waits for a key", at)) show_screen();
}
#pragma optimize(size, outline)
#define TYPE(k) type_at(k, __LINE__)
#endif
