// Indexes in memory. The order is compared with one the test works out by itself, by simple
// selection; every position, both ways; after building, editing, saving, loading; for text,
// numbers with negative ones, dates and yes/no.
#define PAGED 0
#include "indextest.h"

int main() {
    static const byte sizes[] = {1, 2, 3, 17, 64, 65, 130};
    for (byte i = 0; i < 7; i++) { say_num(sizes[i]); say(" records\n"); all(sizes[i]); }
    refuse();
    return finish(HANGS);
}
