// run.py: -dFD_ARENA=4000 -dPOOL_BYTES_OVERRIDE=1000 -dTEST_OVL_START=0xf600
// Loading the parts of the program: found on this drive or that, damaged, or from another build;
// the start of main(); and leaving the program.
#define IMG_SIZE 1500
#include "apptest.h"
static bool can_open;
bool startup_open() { return can_open; } bool confirm_discard() { return false; } void cmd_save() {} void cmd_menu() {} void cmd_search() {}
void run_search() {} void cmd_export() {} bool open_named(const char*, byte) { return false; } bool design_new() { return false; }
bool design_modify() { return false; } void design_form() {} void load_form() {} void dot_prompt() {}
bool real_use_overlay(byte id);
extern byte ovl_device;
extern const char build_stamp[];

static char part[1500];
// A file with an overlay: load address, stamp, and bytes 0, 1, 2 ...
static void overlay(const char* name, unsigned n, char dev = 8, bool same_build = true) {
    unsigned at = OVL_START;
    memcpy(part, &at, 2);
    for (unsigned i = 2; i < n; i++) part[i] = (char)i;
    memcpy(part + 2, build_stamp, sizeof(BUILD_STAMP));
    if (!same_build) part[12]++;
    FakeFile* f = fd_put(name, part, n);
    f->dev = dev;
}
static bool loaded(unsigned n) {
    for (unsigned i = 40; i < n; i++) if (*(char*)(OVL_START - 2 + i) != (char)i) return false;
    return !memcmp((char*)OVL_START, build_stamp, sizeof(BUILD_STAMP));
}
static void nothing_loaded() { memset((char*)OVL_START, 0, 200); }

__noinline static void loading(void) {
    static const unsigned sizes[] = {60, 513, 514, 515, 1026, 1400};
    for (byte i = 0; i < 6; i++) {                      // 512 bytes are read at a time
        SECTION("sizes"); check_info = sizes[i]; fd_reset(); nothing_loaded(); ovl_device = 8;
        overlay("CBFILE", sizes[i]); CHECK(real_use_overlay(OVL_FILE)); CHECK(loaded(sizes[i])); EQ(fd_open_channels(), 0);
{ static const char* const kb[] = {"0.0", "0.0", "0.5", "0.5", "1.0", "1.0"}; const char* l = line(23); CHECK(!strncmp(l, "Loading file functions from drive 8...", 39 - 1)); CHECK(strstr(l, kb[i]) != nullptr); }
        long ops = fd_ops; CHECK(real_use_overlay(OVL_FILE)); EQ(fd_ops, ops);                  // it is there already
        overlay("CBFORM", 60); CHECK(real_use_overlay(OVL_FORM));                                // so that the next one is read
    }
    SECTION("as a .PRG file"); fd_reset(); overlay("CBCMD.PRG", 300); nothing_loaded(); CHECK(real_use_overlay(OVL_CMD)); CHECK(loaded(300));
    SECTION("on another drive"); fd_reset(); overlay("CBSTRUCT", 300, 9); ovl_device = 8; CHECK(real_use_overlay(OVL_STRUCT)); EQ(program_device(), 9); CHECK(loaded(300));
    overlay("CBSEARCH", 300, 8); overlay("CBSEARCH", 300, 9); CHECK(real_use_overlay(OVL_SEARCH)); EQ(program_device(), 9);        // (put on 8 only)
    SECTION("not there"); fd_reset(); CHECK(!real_use_overlay(OVL_FILE)); STR(line(23), "CBFILE not found on drives 8-11"); EQ(fd_open_channels(), 0);
    SECTION("another build"); fd_reset(); overlay("CBFILE", 300, 8, false); CHECK(!real_use_overlay(OVL_FILE)); STR(line(23), "CBFILE on drive 8 is from a different build - copy all files again");
    SECTION("a file that isn't an overlay"); fd_reset(); fd_put("CBFILE", "\x01\x08text", 6); CHECK(!real_use_overlay(OVL_FILE)); STR(line(23), "CBFILE not found on drives 8-11"); fd_put("CBFILE", "\x01", 1); CHECK(!real_use_overlay(OVL_FILE)); EQ(fd_open_channels(), 0);
    SECTION("an error while loading"); fd_reset(); overlay("CBFILE", 900); fd_bad_file = "CBFILE"; fd_bad_at = 700; CHECK(!real_use_overlay(OVL_FILE)); STR(line(23), "CBFILE not found on drives 8-11"); fd_bad_file = nullptr; CHECK(real_use_overlay(OVL_FILE)); CHECK(loaded(900));
}
__noinline static void starting(void) {
    SECTION("the start of main()"); fd_reset(); ovl_there = 1 << OVL_FONT | 1 << OVL_FILE;
    strcpy(spec[3], "x"); *(volatile char*)0xBA = 9; can_open = false; app_main(); EQ(ovl_device, 9); EQ(spec[3][0], 0); CHECK(on_screen("C64 BASE " APP_VERSION)); CHECK(!browse_mode);
    *(volatile char*)0xBA = 1; can_open = true; app_main(); EQ(ovl_device, 8); CHECK(on_screen("F8-Menu"));
}
// Leaving: the program jumps to the C64's reset routine, whose address is at $FFFC
static void after_reset(void) {
    CHECK(!table.is_open()); EQ(fd_open_channels(), 0);
    finish(HANGS);
    __asm { jmp $0000 }                                  // (this ends the emulator)
}
int main() {
    loading();
    starting();
    SECTION("leaving");
    fd_reset(); static const char dbf[] = {3, 90, 1, 1, 1, 0, 0, 0, 65, 0, 3, 0}; memset(part, 0, 32 + 33); memcpy(part, dbf, 12); part[32] = 'A'; part[43] = 'C'; part[48] = 2; part[64] = 13; memcpy(part + 65, " xy\x1a", 4); fd_put("A.DBF", part, 69);
    EQ(table.open("A.DBF"), Dbf::OK); table.attach_work_buffer(pool, 500);
    table.read_record(0); table.set_field_text(0, "z"); table.write_record();
    TYPE("{STOP}"); CHECK(table.is_open());              // unsaved changes, and the user stays (confirm_discard)
    ovl_there = 0; TYPE("{STOP}"); CHECK(table.is_open());                                       // CBFILE is missing: rather stay than lose them
    table.save();
    *(void**)0xfffc = after_reset;
    TYPE("{STOP}");
    CHECK(false);                                        // never here
    return finish(HANGS);
}
