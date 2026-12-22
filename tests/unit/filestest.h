// filestest.h - for test_open and test_save: CBFILE with the main program
#define IMG_SIZE 600
#define BIG_OVERLAY
#include "apptest.h"
#include "makedbf.h"
#include "peopletable.h"
#pragma compile("ovl_file.cpp")
void cmd_search() {} void run_search() {} void cmd_export() {} bool design_new() { return false; } bool design_modify() { return false; } void design_form() {} void dot_prompt() {}
static void begin(void) {                            // like a program start
    table.close(); fk_close(DBF_LFN_CMD);
    fd_power_cycle();
    cfg_dev = 0; cfg_name[0] = 0; cfg_order = 0; Dbf::date_order = 0;
    strcpy(dbf_name, "CUSTOMER.DBF"); dbf_device = 8; browse_mode = false; clear_search(); pend_cmd = 0; last_msg_fg = 0;
    ovl_there = 1 << OVL_FILE;
}
static const char* val(unsigned r, byte fld) { static char o[20]; table.read_record(r); table.format_field(fld, o); return o; }
static bool cfg(const char* want) { FakeFile* g = fd_find("C64BASE.CFG"); bool there = g != nullptr; if (there && g->len == strlen(want) && !memcmp(g->data, want, g->len)) return true; say("config: "); if (there) for (unsigned i = 0; i < g->len; i++) put_ch(g->data[i] == 13 ? '/' : g->data[i]); say("\n"); return false; }

