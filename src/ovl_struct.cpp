// ovl_struct.cpp - overlay CBSTRUCT: design a new table, or change the fields
// of the open one (dBASE CREATE / MODIFY STRUCTURE).
//
// Both use the same list editor, design(). It works on a copy: dfield[] is the new list
// of fields, and dfrom[] says for each one which field of the old table it was made
// from (0xFF: a new one). With that the library's restructure() can carry the values
// over, even if fields were renamed or moved.
//
// This overlay writes the file but doesn't open it: opening is in CBFILE. It leaves the
// name in pend_name, and the main loop does the rest.
// READING GUIDE. design() is the list, edit_row() the questions for one field. Both are examples of
// a "state machine" without the name: a loop that knows which step it is at, and does the next one.
#include "app.h"
#include <string.h>
#include <stdlib.h>

#pragma code(ostamp3)
#pragma data(ostamp3)
__export const char ovl3_stamp[] = BUILD_STAMP;

#pragma code(ocode3)
#pragma data(odata3)
#pragma optimize(size, outline)

static const byte MAX_DESIGN = SPEC_FIELDS;  // the form shows this many fields
static const byte LIST_ROW   = ROW_TOP + 2;   // first field row
// screen columns of the list
static const byte COL_NUM = 3, COL_NAME = 8, COL_TYPE = 21, COL_WIDTH = 34, COL_DEC = 41, COL_FROM = 47;

// Working buffers in the top of the overlay slot, above this overlay's code
// (the ovl3 region ends at STRUCT_BUFFERS, so the linker keeps them apart).
// Kept out of the overlay file, which makes it quicker to load.
static Dbf::FieldDesc* const dfield = (Dbf::FieldDesc*)STRUCT_BUFFERS;
static byte* const dfrom  = (byte*)(STRUCT_BUFFERS + MAX_DESIGN * 32);   // 0xFF = new field
static char* const newrec = (char*)(OVL_END - DBF_MAX_RECORD);           // for restructure()
// The design: fields in the list, and whether anything was changed. (They have values so that they
// are in the overlay: without one they would take resident memory.)
static byte  dcount = 0;
static bool  dchanged = false;
static bool  dmodify = false;                  // changing the open table (else: new table)

// A field type in words.
static const char* type_name(char t) {
    switch (t) {
    case 'C': return "Character";
    case 'N': return "Numeric";
    case 'D': return "Date";
    case 'L': return "Logical";
    case 'M': return "Memo";
    }
    return "";
}

// One row of the list. Row dcount is the empty one below the last field. In a changed
// table the right side shows what the field was before.
static void draw_row(byte i, byte sel) {
    byte row = LIST_ROW + i;
    // on: this is the row with the highlight
    bool on = i == sel;
    C::set_attr(2, row, 76, on ? COL_SEL_FG : COL_FG, on ? COL_SEL_BG : COL_BG);
    C::fill_at(2, row, 76, ' ');
    if (i > dcount || i >= MAX_DESIGN) return;
    char num[6];
    utoa(i + 1, num, 10);
    C::print_at(i + 1 < 10 ? COL_NUM + 1 : COL_NUM, row, num);
    if (i == dcount) {                         // the empty row for adding a field
        C::print_at(COL_NAME, row, on ? "(RETURN adds a field)" : "");
        return;
    }
    const Dbf::FieldDesc& f = dfield[i];
    C::print_at(COL_NAME, row, f.name);
    C::print_at(COL_TYPE, row, type_name(f.type));
    utoa(f.length, num, 10);
    C::print_at(COL_WIDTH + 3 - (byte)strlen(num), row, num);
    if (f.type == 'N') {
        utoa(f.decimals, num, 10);
        C::print_at(COL_DEC + 1 - (byte)strlen(num) + 1, row, num);
    }
    if (dmodify) {
        if (dfrom[i] == 0xFF) {
            C::print_at(COL_FROM, row, "new");
        } else {
            // o: the field it was made from. What differs is shown as "was ..."
            const Dbf::FieldDesc& o = table.field(dfrom[i]);
            if (strcmp(o.name, f.name)) {
                strcpy(buf, "was ");
                strcat(buf, o.name);
                C::print_at(COL_FROM, row, buf);
            }
            if (o.type != f.type || o.length != f.length || o.decimals != f.decimals) {
                strcpy(buf, "was ");
                buf[4] = o.type;
                buf[5] = ' ';
                utoa(o.length, buf + 6, 10);
                if (o.type == 'N') {
                    strcat(buf, ",");
                    utoa(o.decimals, buf + strlen(buf), 10);
                }
                C::print_at(COL_FROM + 16, row, buf);
            }
        }
    }
}

// The usual message: how long the records are, and how many fields.
static void show_length() {
    strcpy(buf, "Record length ");
    utoa(Dbf::record_length(dfield, dcount), buf + strlen(buf), 10);
    strcat(buf, " bytes, ");
    utoa(dcount, buf + strlen(buf), 10);
    strcat(buf, dcount == 1 ? " field" : " fields");
    strcat(buf, " (at most ");
    utoa(MAX_DESIGN, buf + strlen(buf), 10);
    strcat(buf, ")");
    message(buf, COL_DIM);
}

// The whole editor: frame, headings, list, keys.
static void draw_all(const char* title, byte sel) {
    C::clear_rect(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1);
    C::fill_attr(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1, COL_FG, COL_BG);
    C::set_attr(0, ROW_TOP, 80, COL_DIM, COL_BG);
    C::set_attr(0, ROW_BOTTOM, 80, COL_DIM, COL_BG);
    C::draw_box(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1, true);
    C::set_attr(2, ROW_TOP, 76, YELLOW, COL_BG);
    C::print_at(3, ROW_TOP, title);
    C::set_attr(2, ROW_TOP + 1, 76, COL_DIM, COL_BG);
    C::print_at(COL_NUM, ROW_TOP + 1, "No.  Field name   Type         Width  Dec");
    for (byte i = 0; i < MAX_DESIGN; i++) draw_row(i, sel);
    C::set_attr(0, ROW_HELP, 80, COL_BAR_FG, COL_BAR_BG);
    C::print_field(0, ROW_HELP,
        " RETURN-Edit  F1-Insert  F4-Remove  F6-Save structure  RUN/STOP-Cancel", 80);
    show_length();
}

// One cell: type into a white box. Returns the key that ended it.
static byte cell(byte col, byte row, byte width, char* text, byte maxlen) {
    C::set_attr(col, row, width, COL_FIELD_FG, COL_EDIT_BG);
    byte k = C::input(col, row, width, text, maxlen);
    C::set_attr(col, row, width, COL_SEL_FG, COL_SEL_BG);
    return k;
}

// Capital letters, in place.
static void upcase(char* s) {
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z') *s -= 32;
}

// Make room for a new field at i (shifting the rest down).
static void insert_at(byte i) {
    for (byte j = dcount; j > i; j--) { dfield[j] = dfield[j - 1]; dfrom[j] = dfrom[j - 1]; }
    memset(&dfield[i], 0, sizeof(Dbf::FieldDesc));
    dfrom[i] = 0xFF;
    dcount++;
}

// Take field i out of the list.
static void remove_at(byte i) {
    for (byte j = i; j + 1 < dcount; j++) { dfield[j] = dfield[j + 1]; dfrom[j] = dfrom[j + 1]; }
    dcount--;
}

// Edit field i; 'adding': it was just inserted (empty). Returns false if cancelled.
// Four steps: name, type, width, decimals; width and decimals only where the type has
// them. A step is repeated until its answer is valid ("continue" without a new 'step').
// The field is only stored at the end.
static bool edit_row(byte i, bool adding) {
    byte row = LIST_ROW + i;
    // f: a copy to work on, so cancelling just means not storing it
    Dbf::FieldDesc f;
    if (!adding) {
        f = dfield[i];
    } else {
        memset(&f, 0, sizeof(f));
        f.type = 'C';
        f.length = 10;
    }
    // text: what is typed in the step; k: the key that ended the typing
    char text[12];
    byte step = 0;
    C::print_field(COL_NAME, row, "", 30);
    while (step < 4) {
        byte k;
        if (step == 0) {
            message("Field name: up to 10 letters, digits or _ (starting with a letter)", COL_MSG);
            strcpy(text, f.name);
            k = cell(COL_NAME, row, 12, text, 10);
            if (k == KEY_STOP) return false;
            upcase(text);
            if (!text[0] && adding) return false;        // empty: stop adding
            memset(f.name, 0, sizeof(f.name));
            strcpy(f.name, text);
            C::print_field(COL_NAME, row, f.name, 12);
            // (t: the same name with a type that is always valid, so only the name is checked)
            // valid characters, and no other field of that name
            Dbf::FieldDesc t = f;
            t.type = 'L'; t.length = 1; t.decimals = 0;
            if (Dbf::check_field(t) != Dbf::OK) {
                message("Use 1-10 letters, digits or _, starting with a letter", COL_ERR);
                continue;
            }
            bool dup = false;
            for (byte j = 0; j < dcount; j++)
                if (j != i && strcmp(dfield[j].name, f.name) == 0) dup = true;
            if (dup) {
                message("There is already a field with that name", COL_ERR);
                continue;
            }
            step = 1;
        } else if (step == 1) {
            strcpy(buf, "Type (now ");
            buf[10] = f.type;
            buf[11] = 0;
            strcat(buf, "): C Character, N Numeric, D Date, L Logical - RETURN keeps it");
            message(buf, COL_MSG);
            C::print_field(COL_TYPE, row, "", 12);
            text[0] = 0;
            k = cell(COL_TYPE, row, 2, text, 1);
            if (k == KEY_STOP) return false;
            // (& 0xDF makes a capital letter)
            char t = text[0] ? text[0] & 0xDF : f.type;
            if (t == 'M' && dfrom[i] != 0xFF && table.field(dfrom[i]).type == 'M') {
                f.type = 'M'; f.length = 10; f.decimals = 0;
            } else if (t == 'C' || t == 'N' || t == 'D' || t == 'L') {
                // A sensible width for the new type, unless the old one can stay
                if (t != f.type) {
                    if (t == 'D') f.length = 8;
                    else if (t == 'L') f.length = 1;
                    else if (t == 'N' && (f.length > 19 || f.type != 'N')) f.length = 8;
                    else if (t == 'C' && f.type != 'C') f.length = 10;
                    f.decimals = 0;
                }
                f.type = t;
            } else {
                message("Type C, N, D or L", COL_ERR);
                continue;
            }
            C::print_field(COL_TYPE, row, type_name(f.type), 12);
            step = (f.type == 'C' || f.type == 'N') ? 2 : 4;
            if (step == 4) {
                utoa(f.length, text, 10);
                C::print_field(COL_WIDTH, row, "", 12);
                C::print_at(COL_WIDTH + 3 - (byte)strlen(text), row, text);
            }
        } else if (step == 2) {
            strcpy(buf, "Width (now ");
            utoa(f.length, buf + strlen(buf), 10);
            strcat(buf, f.type == 'C' ? "): 1-254 characters - RETURN keeps it"
                                      : "): 1-19, with sign and decimal point - RETURN keeps it");
            message(buf, COL_MSG);
            C::print_field(COL_WIDTH, row, "", 12);
            text[0] = 0;
            k = cell(COL_WIDTH, row, 4, text, 3);
            if (k == KEY_STOP) return false;
            int w = text[0] ? to_word(text) : f.length;
            // w: the new width
            int most = f.type == 'C' ? 254 : 19;
            if (w < 1 || w > most) {
                message(f.type == 'C' ? "The width must be 1-254" : "The width must be 1-19", COL_ERR);
                continue;
            }
            f.length = (byte)w;
            utoa(f.length, text, 10);
            C::print_field(COL_WIDTH, row, "", 6);
            C::print_at(COL_WIDTH + 3 - (byte)strlen(text), row, text);
            step = f.type == 'N' ? 3 : 4;
        } else {
            strcpy(buf, "Decimals (now ");
            utoa(f.decimals, buf + strlen(buf), 10);
            strcat(buf, "): 0, or up to the width minus 2 - RETURN keeps it");
            message(buf, COL_MSG);
            C::print_field(COL_DEC, row, "", 6);
            text[0] = 0;
            k = cell(COL_DEC, row, 4, text, 2);
            if (k == KEY_STOP) return false;
            int d = text[0] ? to_word(text) : f.decimals;
            if (d < 0 || d > 15 || (d && d + 2 > f.length)) {
                message("Too many decimals for that width", COL_ERR);
                continue;
            }
            f.decimals = (byte)d;
            step = 4;
        }
    }
    dfield[i] = f;
    dchanged = true;
    return true;
}

// The list editor. Returns true when F6 was pressed with a valid structure.
static bool design(const char* title) {
    byte sel = 0;
    draw_all(title, sel);
    for (;;) {
        byte k = C::get_key();
        byte old = sel;
        // last: the lowest row the highlight can be on, the empty one if there is one
        byte last = dcount < MAX_DESIGN ? dcount : MAX_DESIGN - 1;
        if (k == KEY_DOWN && sel < last) sel++;
        else if (k == KEY_UP && sel > 0) sel--;
        else if (k == KEY_HOME) sel = 0;
        else if (k == KEY_CLR) sel = last;
        else if (k == KEY_ENTER || k == KEY_F1) {
            // RETURN on the empty row, or F1: a new field at 'sel'. On the empty
            // row it keeps going with the next one until an empty name.
            bool adding = k == KEY_F1 || sel == dcount;
            for (;;) {
                if (adding) {
                    if (dcount >= MAX_DESIGN) { message("No room for more fields", COL_ERR); break; }
                    insert_at(sel);
                    for (byte i = sel; i < MAX_DESIGN; i++) draw_row(i, sel);
                }
                if (!edit_row(sel, adding)) {
                    if (adding) remove_at(sel);
                    break;
                }
                if (!(adding && k == KEY_ENTER && sel + 1 == dcount && dcount < MAX_DESIGN)) break;
                draw_row(sel, 0xFF);
                sel++;
            }
            for (byte i = 0; i < MAX_DESIGN; i++) draw_row(i, sel);
            show_length();
            continue;
        } else if (k == KEY_F4) {
            if (sel >= dcount) continue;
            remove_at(sel);
            dchanged = true;
            for (byte i = 0; i < MAX_DESIGN; i++) draw_row(i, sel);
            show_length();
            continue;
        } else if (k == KEY_F6) {
            if (!dcount) { message("Add at least one field", COL_ERR); continue; }
            if (Dbf::record_length(dfield, dcount) > DBF_MAX_RECORD) {
                message("Records would be too long (at most 1024 bytes)", COL_ERR);
                continue;
            }
            return true;
        } else if (k == KEY_STOP) {
            if (!dchanged) return false;
            char a = ask("Throw away this structure? Y/N");
            if (a == 'y') return false;
            show_length();
            continue;
        } else {
            continue;
        }
        if (old != sel) {
            draw_row(old, sel);
            draw_row(sel, sel);
        }
    }
}

// Called by restructure() now and then.
static void progress(word done, word total) {
    strcpy(buf, "Copying records... ");
    utoa(done, buf + strlen(buf), 10);
    strcat(buf, " of ");
    utoa(total, buf + strlen(buf), 10);
    message(buf, COL_DIM);
}

// ---- New table -----------------------------------------------------------------

// Ask for the new table's name: pend_name/pend_dev. False if cancelled.
static bool ask_name(const char* prompt) {
    C::clear_rect(0, ROW_MSG, 80, 1);
    C::set_attr(0, ROW_MSG, 80, COL_MSG, COL_BG);
    C::print_at(1, ROW_MSG, prompt);
    byte x = (byte)strlen(prompt) + 2;
    if (x & 1) x++;
    C::set_attr(x, ROW_MSG, 18, COL_FIELD_FG, COL_EDIT_BG);
    C::print_at(x + 20, ROW_MSG, "e.g. games, or 9:games for drive 9");
    char in[20];
    in[0] = 0;
    if (C::input(x, ROW_MSG, 18, in, 16) != KEY_ENTER || !in[0]) {
        message("");
        return false;
    }
    // in: what was typed; nm: the name in it, after "9:"
    char* nm = in;
    pend_dev = dbf_device;
    char* colon = strchr(in, ':');
    if (colon && colon != in && colon - in <= 2) {
        *colon = 0;
        int d = to_word(in);
        if (d >= 8 && d <= 30) pend_dev = (byte)d;
        nm = colon + 1;
    }
    if (!*nm) return false;
    if (!strchr(nm, '.')) {
        // ".dbf" in the same case as the last letter typed
        bool upper = false;
        for (char* p = nm; *p; p++) {
            if (*p >= 'A' && *p <= 'Z') upper = true;
            else if (*p >= 'a' && *p <= 'z') upper = false;
        }
        if (strlen(nm) > 12) nm[12] = 0;
        strcat(nm, upper ? ".DBF" : ".dbf");
    }
    nm[16] = 0;
    strcpy(pend_name, nm);
    name_to_petscii(pend_name);
    return true;
}

// F8 N. Returns true if a table should be opened now: the new one, or the previous one
// if it had to be closed.
bool design_new() {
    if (!ask_name("New table name:")) return false;
    dcount = 0;
    dchanged = false;
    dmodify = false;
    char title[32];
    strcpy(title, " New table ");
    name_to_ascii(title + strlen(title), pend_name);
    strcat(title, " ");
    if (!design(title)) { help_bar(); return false; }

    byte date[3] = { 126, 1, 1 };            // no clock: the open table's date if there is one
    if (table.is_open()) { date[0] = table.hdr.year; date[1] = table.hdr.month; date[2] = table.hdr.day; }
    for (;;) {
        message("Writing the new table...", COL_DIM);
        // create() closes the open table; it is opened again if we give up
        if (table.create(pend_name, pend_dev, dfield, dcount, date) == Dbf::OK) break;
        if (table.last_status()[0] == '6' && table.last_status()[1] == '3') {
            if (ask_name("That name is taken - another name:")) continue;
        } else {
            message2("Can't write the table: ", table.last_status(), COL_ERR);
            C::get_key();
        }
        strcpy(pend_name, dbf_name);           // back to the previous table
        pend_dev = dbf_device;
        break;
    }
    help_bar();
    return true;
}

// ---- Modify structure --------------------------------------------------------------

// F8 M. Returns true if the table should be opened again.
bool design_modify() {
    if (!table.is_open()) return false;
    byte n = table.field_count();
    if (n > MAX_DESIGN) {
        message("This table has more fields than the structure editor can show", COL_ERR);
        return false;
    }
    for (byte i = 0; i < n; i++) {
        dfield[i] = table.field(i);
        dfrom[i] = i;
    }
    dcount = n;
    dchanged = false;
    dmodify = true;
    char title[32];
    strcpy(title, " Structure of ");
    name_to_ascii(title + strlen(title), dbf_name);
    strcat(title, " ");

    while (design(title)) {
        if (!dchanged) { help_bar(); return false; }
        char a = ask("Rewrite the table with this structure? Removed fields lose their data. Y/N");
        if (a != 'y') { show_length(); continue; }

        // the old index refers to the old fields
        strcpy(buf, "S0:");
        strcat(buf, idx_name);
        table.dos_command(buf);
        strcpy(pend_name, dbf_name);
        pend_dev = dbf_device;

        // lost: values that were cut or cleared
        word lost = 0;
        Dbf::Error e = table.restructure(dfield, dfrom, dcount, newrec, &lost, progress);
        help_bar();
        if (e == Dbf::OK) {
            if (lost) {
                utoa(lost, buf, 10);
                strcat(buf, lost == 1 ? " value didn't fit its new field and was cut or cleared - press a key"
                                      : " values didn't fit their new fields and were cut or cleared - press a key");
                message(buf, COL_ERR);
                C::get_key();
            }
            return true;
        }
        message2("Not changed: ", table.last_status(), COL_ERR);
        C::get_key();
        return true;                           // open it again (its index is gone)
    }
    help_bar();
    return false;
}

// ---- The index of a big table ------------------------------------------------------

// Shown while it is being built. True: stop.
static byte stopped = 0;
static bool index_progress(byte pass, word done, word total) {
    strcpy(buf, pass ? "Building index: merging" : "Building index: reading records");
    if (total) {
        strcat(buf, " (");
        utoa(done, buf + strlen(buf), 10);
        strcat(buf, " of ");
        utoa(total, buf + strlen(buf), 10);
        strcat(buf, ")");
    }
    strcat(buf, "   RUN/STOP cancels");
    message(buf, COL_DIM);
    if (C::poll_key() == KEY_STOP) stopped = 1;
    return stopped;
}

// Build it over first_field, and show the table in its order. Everything in the pool can be
// used for it, as there are no unsaved changes then.
void big_index() {
    if (table.modified()) {
        message("Save the changes first (F6)", COL_ERR);
        return;
    }
    stopped = 0;
    // (The whole pool is lent for sorting: the more fits, the fewer pieces there are to merge.)
    have_index = index.build_big(table, first_field, idx_name, pool, POOL_BYTES, index_progress) == Dbf::OK;
    use_index = have_index;
    clear_search();
    pos = 0;
    drawn_top = 0xFFFF;
    if (have_index) message2("In the order of ", table.field(first_field).name, COL_DIM);
    else message(stopped ? "Cancelled - natural order" : "No index: disk full or damaged? Natural order only",
                 stopped ? COL_DIM : COL_ERR);
}
