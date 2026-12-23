// bigfiletest.h - for test_bigfile, test_growing and test_missing: CBFILE with tables of any size
#define MAIN_END 0xdc00                      // (no search results and no .FMT forms here)
#include "filestest.h"

static void big(const char* name, byte n) {
    m_begin(pf, 5, n); fd_put(name, img, img_n);
    char cmd[24]; strcpy(cmd, "0:"); strcat(cmd, name); strcat(cmd, ",P,A"); fk_setnam(cmd); fk_open(9, 8, 9);
    for (byte i = 0; i < n; i++) fk_write(9, person(i % 40), 37);
    fk_write(9, "\x1a", 1); fk_close(9);
}
static void build(void) { have_index = index.build_big(table, first_field, idx_name, pool, POOL_BYTES, [](byte, word, word) { return false; }) == Dbf::OK; use_index = have_index; clear_search(); pos = 0; drawn_top = 0xFFFF; pend_cmd = 0; redraw_all(); }
void big_index() { build(); }
static void open(const char* name) { begin(); strcpy(cfg_name, name); cfg_dev = 8; startup_open(); ovl_there = 1 << OVL_FILE | 1 << OVL_STRUCT; redraw_all(); }

