// run.py: -dFD_ARENA=1200 -dPOOL_BYTES_OVERRIDE=1500 -dFD_DIR=1500
// CBFILE: the file picker with a long directory, or with a drive that isn't there.
#include "bigfiletest.h"

__noinline static void picking(void) {
    SECTION("more files than rows"); fd_reset(); people("A.DBF", 3); open("A.DBF"); fd_more_files = 30;
    fs_keys = "{F8}O{CLR}{UP}{UP}{HOME}{DOWN}{CLR}{HOME}{RET}"; fs_waits = 0; app_loop(); EQ(fs_waits, 0); STR(dbf_name, "A.DBF"); CHECK(table.is_open()); fd_more_files = 60; fs_keys = "{F8}O{CLR}{HOME}{RET}"; app_loop(); STR(dbf_name, "A.DBF"); fd_more_files = 0;
    SECTION("no name typed, or a wrong one, with no table open"); fs_keys = "{F8}Ot{STOP}{STOP}"; fs_waits = 0; app_loop(); EQ(fs_waits, 0); STR(dbf_name, "A.DBF"); table.close(); fs_keys = "{F8}Ot{CLR}nope{RET}{STOP}{RET}"; app_loop(); EQ(fs_waits, 0); STR(dbf_name, "A.DBF"); CHECK(table.is_open());
    { fs_keys = "{F8}O{STOP}"; long a = fd_ops; app_loop(); long once = fd_ops - a; fs_keys = "{F8}Ot{STOP}{STOP}"; a = fd_ops; app_loop(); CHECK(fd_ops - a > once); }       // (the directory is shown again)
    SECTION("up at the top"); fs_keys = "{F8}O{HOME}{UP}{UP}{RET}"; app_loop(); STR(dbf_name, "A.DBF"); EQ(fs_waits, 0);
    SECTION("a drive that doesn't answer"); fs_keys = "{F8}Od{DOWN}{RET}d{STOP}"; fs_waits = 0; app_loop(); STR(dbf_name, "A.DBF");
    SECTION("a name with capitals on the screen"); { char o[17]; name_to_ascii(o, "\xC1\xDA" "AZ\x61\x7A.64X"); STR(o, "AZazAZ.64x"); }
}
int main() { picking(); return finish(HANGS); }
