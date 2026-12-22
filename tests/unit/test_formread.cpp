// run.py: -dFD_ARENA=4500 -dPOOL_BYTES_OVERRIDE=1000
// Reading .FMT files, good and strange ones, and drawing them.
#include "formtest.h"
void design_form() {}

__noinline static void reading(void) {
    SECTION("reading forms"); setup();
    load_form(); EQ(form_n, 0); CHECK(!form_lossy);                        // no .FMT
    fmt("* a comment\r\n@ 2,5 SAY \"Name\"\r\n@ 2,12 GET NAME\r\n@ 4,5 SAY 'Amount' GET amt\r\nREAD\r\n@ 1,3 TO 6,40\r\n@ 8,3 TO 8,20 DOUBLE\r\n@ 9,60 TO 12,60\r\n");
    EQ(form_n, 2); CHECK(!form_lossy); CHECK(slot(0, 0, 2, 12, 10)); CHECK(slot(1, 2, 4, 12, 7));
    CHECK(at(2, 5, "Name   Name39")); CHECK(at(4, 5, "Amount -0.50")); CHECK(at(1, 3, "+---")); CHECK(at(6, 40, "+")); CHECK(at(8, 3, "##################")); CHECK(at(8, 21, " ")); CHECK(at(9, 60, "|")); CHECK(at(12, 60, "|")); CHECK(at(3, 3, "| "));
    SECTION("line ends, spaces, capitals");
    fmt("@2,5say\"X\"get name\n\n\n   @  3 , 7   get   DAY   \r@ 4,1 GET ok"); EQ(form_n, 3); CHECK(slot(0, 0, 2, 7, 10)); CHECK(slot(1, 3, 3, 7, 10)); CHECK(slot(2, 4, 4, 1, 1));
    SECTION("PICTURE"); fmt("@ 2,5 GET NAME PICTURE \"@S4\"\r\n@ 3,5 GET NAME PICTURE '@!S6'\r\n@ 4,5 GET NAME FUNCTION \"S5\"\r\n@ 5,5 GET AMT PICTURE \"9999.99\"\r\n"); CHECK(slot(0, 0, 2, 5, 4)); CHECK(slot(2, 0, 4, 5, 5)); CHECK(slot(3, 2, 5, 5, 7)); CHECK(form_lossy); CHECK(at(2, 5, "Name ")); CHECK(at(3, 5, "Name39"));
    SECTION("texts"); fmt("@ 2,5 SAY [a \"b\" 'c']\r\n@ 3,5 SAY \"it's\"\r\n@ 4,5 SAY 'open\r\n@ 5,76 SAY \"too long\"\r\n@ 6,5 SAY \"\"\r\n@ 7,1 GET NAME\r\n"); CHECK(at(2, 5, "a \"b\" 'c'")); CHECK(at(3, 5, "it's")); CHECK(at(5, 76, "too ")); EQ(form_n, 1);
    SECTION("outside the screen, unknown things");
    fmt("@ 0,5 SAY \"top\"\r\n@ 23,5 SAY \"bottom\"\r\n@ 5,80 SAY \"right\"\r\n@ 300,300 SAY \"far\"\r\n@ 5,5 GET NOFIELD\r\n@ 5,5 GET M->X\r\n@ 5,5 SAY NAME\r\n@ 5 SAY \"x\"\r\n@ x,y\r\nSET COLOR TO W\r\n@ 6,1 CLEAR\r\n@ 7,2 GET NAME\r\n@ 5,75 GET NAME\r\n"); EQ(form_n, 2); CHECK(form_lossy); CHECK(!on_screen("bottom")); CHECK(!on_screen("far")); CHECK(slot(0, 0, 7, 2, 10)); CHECK(slot(1, 0, 5, 75, 5));
    fmt("@ 2,3 SAY \"no fields\"\r\n"); EQ(form_n, 0); CHECK(!strcmp(last_msg, "No fields on the form a.fmt")); fmt(""); EQ(form_n, 0); fmt("\x01\xFF\x80 rubbish @@@ \r\n@@@\r\n@"); EQ(form_n, 0);
    SECTION("too much"); static char big[1700]; big[0] = 0; for (byte i = 0; i < 40; i++) strcat(big, "@ 2,2 GET NAME\r\n"); fmt(big); EQ(form_n, 32); CHECK(form_lossy); big[0] = 0; for (byte i = 0; i < 20; i++) strcat(big, "@ 3,1 SAY \"12345678901234567890123456789012345678901234567890123456789\"\r\n"); strcat(big, "@ 2,2 GET NAME\r\n"); fmt(big); EQ(form_n, 1); CHECK(form_lossy); CHECK(!memcmp(last_msg, "Form too big", 12));
}
int main() { reading(); return finish(HANGS); }
