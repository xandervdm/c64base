// searchtest.h - a table to search in, for test_search and test_searchorder
#define IMG_SIZE 600
#include "apptest.h"
#include "makedbf.h"
#pragma compile("ovl_search_ui.cpp")
bool startup_open() { return false; } bool confirm_discard() { return true; } void cmd_save() {} void cmd_menu() { pend_cmd = PEND_EXPORT; }
bool open_named(const char*, byte) { return false; } void dot_prompt() {} bool design_new() { return false; } bool design_modify() { return false; } void design_form() {}

static const MF f[] = {{"NAME", 'C', 12, 0}, {"AMT", 'N', 7, 2}, {"DAY", 'D', 8, 0}, {"OK", 'L', 1, 0}, {"MEMO", 'M', 10, 0}, {"LONGTEXT", 'C', 6, 0}};
// deleted?, name, amount (right aligned), date, yes/no, text
static const char* const recs[][6] = {
    {" ", "Smith", "10.00", "20200101", "T", "abc"},        {" ", "Smythe", "-10.00", "20200215", "F", "a.b"},
    {" ", "smith", ".50", "19991231", "T", "A?C"},          {" ", "O'Brien", "", "", "?", ""},
    {"*", "Deleted", "999.99", "20200229", "Y", "x;y"},     {" ", "M\x81ller", "1234.56", "20210101", "N", "a..b"},
    {" ", "a \"quote\"", "0.00", "19000101", "F", " lead"}, {" ", "Smithsonian", "10.01", "20200102", "T", "="},
};
static void padded(const char* v, byte n, bool right) {
    byte k = strlen(v);
    if (!right) m_text(v);
    for (byte i = k; i < n; i++) m_text(" ");
    if (right) m_text(v);
}
static const byte RN = 8;
static void setup(void) {
    fd_reset();
    m_begin(f, 6, RN);
    for (byte i = 0; i < RN; i++) {
        const char* const* r = recs[i];
        m_text(r[0]); padded(r[1], 12, false); padded(r[2], 7, true); padded(r[3], 8, false); m_text(r[4]);
        padded("", 10, false); padded(r[5], 6, false);
    }
    m_end("T.DBF");
    strcpy(dbf_name, "T.DBF"); strcpy(idx_name, "T.64X");
    EQ(table.open("T.DBF"), Dbf::OK);
    index.set_storage((Dbf::IndexEntry*)pool, 60);
    table.attach_work_buffer(pool + 720, 1500);
    ovl_there = 1 << OVL_SEARCH | 1 << OVL_FILE;
    use_index = have_index = false;
    redraw_all();
}
// Search for 'c' in field f; the matching records as digits
static char found[20];
static const char* s(byte fld, const char* c) {
    for (byte i = 0; i < SPEC_FIELDS; i++) spec[i][0] = 0;
    strcpy(spec[fld], c);
    run_search();
    byte n = 0;
    for (; n < result_count; n++) found[n] = '0' + (byte)result_get(n);
    found[n] = 0;
    clear_search();
    return found;
}
