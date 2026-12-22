// run.py: -dFD_ARENA=5900 -dPOOL_BYTES_OVERRIDE=2600
// The command line: REPLACE, DELETE, RECALL.
#include "cmdtest.h"

static const char* val(unsigned r, byte fld) { static char o[20]; table.read_record(r); table.format_field(fld, o); return o; }
__noinline static void changes(void) {
    SECTION("REPLACE");
    pos = 1; STR(c("replace amt with amt*2, name with upper(name)"), "1 record replaced"); STR(val(1, 1), "-5.00"); STR(val(1, 0), "JONES"); STR(val(0, 1), "10.00");
    STR(c("replace all num with recno()*10"), "6 records replaced"); STR(val(4, 4), "50"); STR(val(5, 4), "60");
    STR(c("replace num with 7, ok with .f., day with ctod('3/4/2005') for amt>5"), "2 records replaced"); STR(val(3, 2), "03/04/2005"); STR(val(3, 3), "N"); STR(val(3, 4), "7"); STR(val(1, 4), "20");
    STR(c("replace name with 'a very long name' for num=7"), "2 records replaced"); STR(val(0, 0), "a very l"); STR(c("replace day with ctod('') record 1"), "1 record replaced"); STR(val(0, 2), "");
    STR(c("replace amt with amt/3 record 4"), "1 record replaced"); STR(val(3, 1), "333.33"); STR(c("replace num with 1.5 record 2"), "1 record replaced"); STR(val(1, 4), "2");
    STR(c("replace all num with num*100"), "*** Numeric overflow: NUM");
    SECTION("REPLACE in index order reaches every record once"); setup(); use_index = true; pos = 0;
    STR(c("replace all name with 'x'+name"), "6 records replaced"); for (byte i = 0; i < 6; i++) CHECK(val(i, 0)[0] == 'x' && val(i, 0)[1] != 'x');
    pos = 0; STR(c("replace rest name with 'Z'+name"), "6 records replaced"); for (byte i = 0; i < 6; i++) CHECK(val(i, 0)[0] == 'Z' && val(i, 0)[1] == 'x');
    for (byte i = 1; i < 6; i++) { char a[20]; strcpy(a, val(index.rec_no(i - 1), 0)); for (byte k = 0; a[k]; k++) a[k] = up(a[k]); char b[20]; strcpy(b, val(index.rec_no(i), 0)); for (byte k = 0; b[k]; k++) b[k] = up(b[k]); CHECK(strcmp(a, b) <= 0); }
    SECTION("DELETE, RECALL"); setup(); static const char* const t6[] = {
        "delete for num<3", "3 records deleted", "count for deleted()", "3 records", "recall record 1", "1 record recalled",
        "count for deleted()", "2 records",
    };
    COMMANDS(t6);
    STR(c("list off name for deleted()"), "Jones"); STR(c("recall all"), "6 records recalled"); STR(c("count for deleted()"), "0 records"); pos = 3; STR(c("delete"), "1 record deleted"); STR(c("list name record 4"), "4 *Brown");
}
int main() { setup(); changes(); return finish(HANGS); }
