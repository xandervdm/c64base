// run.py: -dFD_ARENA=5900 -dPOOL_BYTES_OVERRIDE=1000
// The command line: the prompt with its keys, from the main loop.
#define MAIN_END 0xd800                      // (no search results here)
#include "cmdtest.h"

__noinline static void prompt(void) {
    SECTION("the prompt"); setup();
    TYPE(".go 3{RET}{STOP}"); EQ(pos, 2); TYPE(".go 1{RET}go 2{RET}{UP}{UP}{RET}{STOP}"); EQ(pos, 0); TYPE(".GO 4{RET}quit{RET}"); EQ(pos, 3); TYPE(".{UP}{DOWN}{DOWN}{RET}{STOP}"); EQ(pos, 3);
}
int main() { prompt(); return finish(HANGS); }
