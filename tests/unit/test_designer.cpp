// run.py: -dFD_ARENA=4500 -dPOOL_BYTES_OVERRIDE=1000
// The form designer (F8 F): what it writes must read back as the same form.
#define ROUND_TRIP
#include "formtest.h"
#pragma compile("ovl_form.cpp")

__noinline static void designing(void) {
    SECTION("designer: the automatic layout"); setup(); TYPE("{F8}{F6}{STOP}"); EQ(form_n, 5); CHECK(fd_find("A.FMT") != nullptr); TYPE("{HOME}"); CHECK(at(3, 9, " NAME: Name39")); round_trip();
    SECTION("texts and boxes"); TYPE("{F8}{RIGHT}{RIGHT}MY \"FORM\" it's{F6}{STOP}{HOME}"); CHECK(at(1, 2, "MY \"FORM\" it's")); round_trip();
    TYPE("{F8}{DOWN}{F3}{DOWN}{DOWN}{DOWN}{RIGHT}{RIGHT}{RIGHT}{F3}{RET}{F6}{STOP}{HOME}"); CHECK(at(2, 0, "####")); CHECK(at(5, 3, "#")); round_trip();
    SECTION("cancelling changes nothing"); TYPE("{F8}{DOWN}{RET}{RIGHT}{DOWN}{STOP}{F1}{STOP}{F3}{DOWN}{STOP}{F6}{STOP}{HOME}"); CHECK(at(2, 0, "####")); round_trip();
    SECTION("move a field, make it narrower"); TYPE("{F8}{DOWN}{DOWN}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RET}{RIGHT}{RIGHT}{UP}---++{RET}{F6}{STOP}{HOME}"); CHECK(slot(0, 0, 2, 18, 9)); CHECK(at(2, 18, "Name39")); round_trip();
    SECTION("remove and add"); TYPE("{F8}{DOWN}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{RIGHT}{F4}{UP}{F1}{RET}{F6}{STOP}{HOME}"); EQ(form_n, 5); CHECK(slot(4, 0, 1, 19, 10)); round_trip();
    SECTION("asks before losing changes"); TYPE("{F8}abc{STOP}{STOP}{STOP}n{HOME}"); CHECK(!on_screen("abc")); TYPE("{F8}{DEL}x{DEL}{STOP}n");
    SECTION("a form needs a field"); fmt("@ 2,2 GET NAME\r\n"); TYPE("{F8}{DOWN}{RIGHT}{RIGHT}{F4}{F6}{STOP}n"); CHECK(!memcmp(fd_find("A.FMT")->data, "@ 2,2", 5)); fs_keys = "{DOWN}{RIGHT}{RIGHT}{F4}{F6}"; design_form(); EQ(form_n, 1);
    SECTION("lines only dBASE knows"); fmt("SET COLOR TO W\r\n@ 2,2 GET NAME\r\n"); CHECK(form_lossy); TYPE("{F8}{F6}n{STOP}"); CHECK(form_lossy); CHECK(!memcmp(fd_find("A.FMT")->data, "SET", 3)); TYPE("{F8}{F6}y{STOP}"); CHECK(!form_lossy); CHECK(!memcmp(fd_find("A.FMT")->data, "* Form", 6));
    SECTION("a full or protected disk keeps the old form"); FakeFile* g = fd_find("A.FMT"); unsigned len = g->len; fd_quota = fd_find("A.DBF")->len + len + 30; TYPE("{F8}{DOWN}{DOWN}Some more text{F6}{STOP}n"); g = fd_find("A.FMT"); EQ(g->len, len); EQ(fd_count(), 2); fd_quota = 4500; fd_protected = true; TYPE("{F8}{DOWN}{DOWN}x{F6}{STOP}n"); fd_protected = false; EQ(fd_find("A.FMT")->len, len); EQ(fd_open_channels(), 2);
    SECTION("start again, delete"); TYPE("{F8}{F7}y{F6}{STOP}"); EQ(form_n, 5); round_trip(); TYPE("{F8}{F8}y"); EQ(form_n, 0); load_form(); EQ(form_n, 0); TYPE("{HOME}"); CHECK(at(3, 9, " NAME: Name39"));
}
int main() { designing(); return finish(HANGS); }
