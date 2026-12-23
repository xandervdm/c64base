// find.h - F1. Included by ovl_file.cpp and by ovl_search.cpp, with a different name for the
// function: it is needed too often to wait for an overlay, and one of these two is usually in
// memory.

// F1: jump to a value in the index field.
// (The file that includes this defines FIND_NAME first, so there are two functions with the same
// code and different names, one in each overlay. That costs 500 bytes on the disk, but no time.)
void FIND_NAME() {
    if (!total()) return;
    if (!use_index) {
        message("Find needs the index order (F5)");
        return;
    }
    C::clear_rect(0, ROW_MSG, 80, 1);
    C::set_attr(0, ROW_MSG, 80, COL_MSG, COL_BG);
    strcpy(buf, "Find ");
    strcat(buf, table.field(index.field()).name);
    strcat(buf, ":");
    C::print_at(1, ROW_MSG, buf);
    // x: where the typing starts; an even column, because two columns share their colours
    byte x = (byte)strlen(buf) + 2;
    if (x & 1) x++;
    C::set_attr(x, ROW_MSG, 24, COL_FIELD_FG, COL_FIELD_BG);

    char key[DBF_KEY_LEN + 1];
    key[0] = 0;
    byte k = C::input(x, ROW_MSG, 24, key, DBF_KEY_LEN);
    if (k != KEY_ENTER || !key[0]) {
        message("");
        return;
    }
    // Text: by its first characters (a date too, by its year). Other values
    // are put into the record buffer, to look for what the field would hold.
    // exact: there is such a value; p: its position, or where it would be
    bool exact = false;
    word p = 0;
    char type = table.field(index.field()).type;
    if (type == 'C' || (type == 'D' && strlen(key) == 4)) {
        p = index.find(key, exact);
    } else {
        table.new_record();
        bool ok = table.set_field_text(index.field(), key) == Dbf::OK;
        if (ok) p = index.find_value(table, exact);
        table.invalidate();
        if (!ok) {
            message("Not a value for this field", COL_ERR);
            return;
        }
    }
    if (p >= index.count()) p = index.count() - 1;
    if (filtered) {
        // the first search result at or after that index position (the
        // results are in index order)
        word lo = 0, hi = result_count;
        while (lo < hi) {
            word mid = (lo + hi) >> 1;
            if (index.position_of(result_get(mid)) < p) lo = mid + 1; else hi = mid;
        }
        pos = lo < result_count ? lo : result_count - 1;
    } else {
        pos = p;
    }
    message(exact ? "Found" : "Not found - showing nearest");
}
