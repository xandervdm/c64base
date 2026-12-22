// run.py: -dFD_ARENA=5900 -dPOOL_BYTES_OVERRIDE=2600
// The command line: LIST, COUNT, SUM and GO, and which records they take.
#include "cmdtest.h"

__noinline static void lists(void) {
    SECTION("LIST, COUNT, SUM");
    static const char* const t1[] = {
        "count", "6 records", "COUN FOR AMT > 5", "2 records", "count for ok", "3 records", "count for .not. ok", "3 records",
        "count for name='smith'", "2 records", "count for name=='smith'", "1 record", "count for 'I' $ name", "2 records",
        "count for day=ctod('')", "1 record", "count for num=0", "1 record", "count for year(day)=2020 .and. amt<100", "3 records",
    };
    COMMANDS(t1);
    pos = 2; STR(c("count next 2"), "2 records"); STR(c("count rest"), "3 records"); EQ(pos, 5); pos = 2; static const char* const t2[] = {
        "count next 99", "4 records", "count record 3", "1 record", "count all", "6 records", "count next 0", "0 records", "sum amt", "AMT = 1010.88",
    };
    COMMANDS(t2);
    STR(c("sum amt", 1), "6 records summed"); STR(c("sum amt, num for ok"), "NUM = 11"); STR(c("sum amt, num for ok", 1), "AMT = 1013.33"); STR(c("sum amt*2 for amt<0"), "AMT*2 = -5.00"); STR(c("sum amt for .f."), "AMT = 0");
    pos = 0; STR(c("list name, amt for amt>5"), "4  Brown     1000.00"); STR(c("list name, amt for amt>5", 1), "1  Smith       10.00"); STR(c("list name, amt for amt>5", 2), "Record#  NAME     AMT");
    static const char* const t3[] = {
        "list off name for num=6", "Adams", "list trim(name)+'!' off for num=6", "Adams!", "list off day,ok,num for num=6", "29/02/2020 .T.   6",
    };
    COMMANDS(t3);
    pos = 3; static const char* const t4[] = {
        "display name", "4  Brown", "disp", "4  Brown     1000.00 01/01/2021 .T.   4", "? name, amt*2", "Brown     2000.00",
        "disp name for num=2", "2  Jones",
    };
    COMMANDS(t4);
    SECTION("GO"); c("go top"); EQ(pos, 0); c("go bottom"); EQ(pos, 5); c("goto 3"); EQ(pos, 2); c("2"); EQ(pos, 1); c("GO BOTT"); EQ(pos, 5);
    SECTION("in index order"); use_index = true; pos = 0; STR(c("? recno()"), "5"); STR(c("list off name", 0), "smithy"); c("3"); EQ(rec_at(pos), 2); pos = 0; STR(c("count next 3 for name>' '"), "2 records"); use_index = false;
    SECTION("in a search result"); filtered = true; result_count = 2; result_set(0, 3); result_set(1, 1); pos = 0; static const char* const t5[] = {
        "count", "2 records", "sum num", "NUM = 6", "go 1", "*** Not in the search result",
    };
    COMMANDS(t5);
    c("go 2"); EQ(pos, 1); clear_search(); pos = 0;
}
int main() { setup(); lists(); return finish(HANGS); }
