// The same for indexes that stay in their file: see test_index.cpp.
#define PAGED 1
#define TEST_SPLIT 0xa280
#include "indextest.h"

int main() {
    static const byte sizes[] = {1, 2, 3, 17, 64, 65, 130};
    for (byte i = 0; i < 7; i++) { say_num(sizes[i]); say(" records\n"); all(sizes[i]); }
    refuse();
    return finish(HANGS);
}
