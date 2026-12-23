// run.py: -dFD_ARENA=1000 -dPOOL_BYTES_OVERRIDE=1000
// CBFONT: the settings file C64BASE.CFG (also damaged ones), and the start screen.
#define IMG_SIZE 200
#include "apptest.h"
static const char soft80_font[1] = {0};
#include "startup.inc"
bool startup_open() { return false; } bool confirm_discard() { return true; } void cmd_save() {} void cmd_menu() {} void cmd_search() {} void dot_prompt() {} void design_form() {} void load_form() {}
void run_search() {} void cmd_export() {} bool open_named(const char*, byte) { return false; } bool design_new() { return false; } bool design_modify() { return false; }

static bool cfg(const char* text, unsigned len, byte dev, const char* name, byte order) {
    fd_reset(); cfg_dev = 0; cfg_name[0] = 0; cfg_order = 0; Dbf::date_order = 0;
    if (len) fd_put(CFG_NAME, text, len, 'S');
    read_config();
    if (cfg_dev == dev && !strcmp(cfg_name, name) && cfg_order == order && Dbf::date_order == order && fd_open_channels() == 0) return true;
    say("  drive "); say_num(cfg_dev); say(" name "); say(cfg_name); say(" order "); say_num(cfg_order); say(" channels "); say_num(fd_open_channels()); say("\n");
    return false;
}
#define CFG(s, d, n, o) CHECK(cfg(s, strlen(s), d, n, o))
int main() {
    SECTION("settings");
    CFG("8:CUSTOMER.DBF\rDMY\r", 8, "CUSTOMER.DBF", Dbf::DATE_DMY); CFG("9:A.DBF\rMDY\r", 9, "A.DBF", Dbf::DATE_MDY); CFG("30:ABCDEFGHIJKL.DBF\rYMD\r", 30, "ABCDEFGHIJKL.DBF", Dbf::DATE_YMD); CFG("8:OLD.DBF", 8, "OLD.DBF", 0); CFG("8:OLD.DBF\r", 8, "OLD.DBF", 0);
    SECTION("damaged settings"); CFG("", 0, "", 0); CFG("8", 0, "", 0); CFG("8:", 0, "", 0); CFG("8:\rYMD", 0, "", Dbf::DATE_YMD); CFG("7:A.DBF\r", 0, "", 0); CFG("31:A.DBF\r", 0, "", 0); CFG("99999:A.DBF\r", 0, "", 0); CFG("x:A.DBF\r", 0, "", 0); CFG(":A.DBF\r", 0, "", 0); CFG("no colon at all in this one", 0, "", 0);
    CFG("8:ABCDEFGHIJKLMNOPQRSTUVWXYZABCDEFGHIJKLMNOPQRSTUVWXYZ", 8, "ABCDEFGHIJKLMNOP", 0); CFG("\r\r\r\r\r\r", 0, "", 0); CHECK(cfg("\0\0\0\0\0\0\0\0", 8, 0, "", 0));
    SECTION("start screen"); memset(fs_screen, ' ', sizeof(fs_screen)); title(); CHECK(on_screen("Version " APP_VERSION)); CHECK(on_screen("A dBASE III and Q&A style database in 80 columns")); { byte n = 0; for (byte r = 4; r < 10; r++) for (byte c = 0; c < 80; c++) if (fs_screen[r][c] != ' ') n++; CHECK(n > 60); }
    CFG("9:A.DBF\rMDY\r", 9, "A.DBF", Dbf::DATE_MDY); fd_put(CFG_NAME, "8:B.DBF\rYMD\r", 12, 'S'); memset(fs_screen, ' ', sizeof(fs_screen)); *(volatile byte*)0xA1 = 3; real_start_screen(); EQ(*(volatile byte*)0xA1, 0); CHECK(on_screen("Version " APP_VERSION)); STR(cfg_name, "B.DBF"); EQ(cfg_dev, 8);
    return finish(HANGS);
}
