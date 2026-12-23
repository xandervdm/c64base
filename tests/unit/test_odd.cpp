// run.py: -dFD_ARENA=9000
// The library: the status text, an index that no longer fits its table, values that can't be kept.
#include "dbftest.h"
#include "makedbf.h"
Table t;
static char work[1500];
static IndexEntry store[DBF_INDEX_WINDOW + 40];
Index ix(store, 0);
static bool nothing(byte, word, word) { return false; }
static void change(word r, const char* name) { EQ(t.read_record(r), OK); EQ(t.set_field_text(1, name), OK); EQ(t.write_record(), OK); }
static void silent(word, word) {}

__noinline static void odd_ones(void) {
    SECTION("the status with its text"); fd_reset(); std_table("A.DBF", 80); t.open("A.DBF"); char m[12]; EQ(t.dos_command("R0:X=Y"), 62); EQ(t.drive_status(m, 12), 0); STR(m, "00, OK,00,0"); EQ(t.drive_status(nullptr, 0), 0);
    SECTION("a record that isn't in the index any more where its value says"); t.attach_work_buffer(work, 300); ix.set_storage(store, DBF_INDEX_WINDOW + 40, true); static char tmp[1200]; EQ(ix.build_big(t, 1, "A.64X", tmp, 1200, nothing), OK); EQ(ix.position_of(7), 7); change(7, "OTHER"); EQ(t.save(), OK); EQ(ix.position_of(7), ix.count());
    SECTION("text can't become a memo"); { FieldDesc d[2]; memset(d, 0, sizeof(d)); strcpy(d[0].name, "ID"); d[0].type = 'M'; d[0].length = 10; strcpy(d[1].name, "NAME"); d[1].type = 'C'; d[1].length = 10; static const byte from[2] = {1, 1}; word lost = 0; ix.release(); EQ(t.restructure(d, from, 2, work, &lost, silent), OK); EQ(lost, 80); }
}
int main() { odd_ones(); return finish(HANGS); }
