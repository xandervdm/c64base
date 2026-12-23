// ovl_form.cpp - overlay CBFORM: the form designer (F8, F).
//
// The form is painted the way it will look: type labels anywhere, place the
// table's fields, draw boxes. F6 writes it as a dBASE III format file
// (TABLE.FMT, readable by dBASE, Clipper and FoxPro) and uses it at once.
// Fields are edited in the order they are in the file: the order they were
// put on the form (a moved field keeps its place). Without a .FMT the
// automatic layout is used.
//
//   cursor keys        move            typing / DEL      labels
//   RETURN on a field  pick it up: cursor keys move it, + / - width, RETURN drops
//   RETURN on a label  pick it up and move it
//   RETURN on a box    move it; on a corner: change its size
//   F1 add a field     F3 box or line  F4 remove what is at the cursor
//   F6 save            F7 start from the automatic layout
//   F8 delete the form (back to automatic)          RUN/STOP leave
//
// The screen is not painted in layers: compose() works out what each cell
// shows (label over box, field over both, as the form view has it) and only
// the cells that changed are printed. So nothing flickers, and moving one
// thing can't damage another.
//
// THE DESIGN has three parts: 'canvas', the text on the form, one character per cell;
// 'flds', the fields; and 'boxes'. A label isn't stored as such: it is any run of text
// on the canvas, up to two blanks in a row (runs_next).
//
//   from_layout    the form in use -> the design
//   to_layout      the design -> the form in use
//   write_fmt      the design -> the .FMT file
//
// design_form() at the end is the main loop: a key, a change to the design, and show()
// for the cells that it touches.
// READING GUIDE. compose() is the idea behind it all: never ask "what did I damage by moving
// this?", but work out afresh what a cell should show, and print only the cells that can have
// changed. write_fmt() shows how to replace a file without ever risking the old one.
#include "app.h"
#include <string.h>
#include <stdlib.h>
#include <c64/kernalio.h>
#include <c64/memmap.h>

#pragma code(ostamp6)
#pragma data(ostamp6)
__export const char ovl6_stamp[] = BUILD_STAMP;

#pragma code(ocode6)
#pragma data(odata6)
#pragma optimize(size, outline)

// ---- The design, in memory after the overlay's code ($A400-$ABFF) -------------

static const byte TOP = ROW_TOP;                    // canvas rows 1-22
static const byte ROWS = ROW_BOTTOM - ROW_TOP + 1;
static const byte MAX_BOXES = FORM_MAX_BOXES;
// r1, c1: top left corner; r2, c2: bottom right; dbl: 1 = double line
struct Box { byte r1, c1, r2, c2, dbl; };

static char* const canvas = (char*)FORM_BUFFERS;                       // ROWS x 80
static FormSlot* const flds = (FormSlot*)(FORM_BUFFERS + ROWS * 80);   // FORM_MAX_SLOTS
static Box* const boxes = (Box*)(FORM_BUFFERS + ROWS * 80 + FORM_MAX_SLOTS * sizeof(FormSlot));

// (All of these have a value, so that they are in the overlay's file and not in resident memory.)
static byte nf = 0, nb = 0;            // fields, boxes
static byte cx = 0, cy = 0;            // cursor (cy: screen row)
static bool changed = false;
static bool keep = false;              // leave the message line alone once
static char line[96] = "";             // a message or file line (locals would be resident)
static char comp[82] = "";             // a screen row being composed
static char lab[81] = "";              // the label being moved ("" = none) ...
static byte lab_row = 0, lab_col = 0;  // ... and where it is now
// name of the .FMT file
static char fname[17] = "";

// The canvas cell for a place on the screen.
static char* cell(byte row, byte col) {
    return canvas + (row - TOP) * 80 + col;
}

// The width a field is shown with when nothing else is said
static byte full_width(byte f) {
    const Dbf::FieldDesc& fd = table.field(f);
    return fd.type == 'D' ? 10 : fd.length;
}

// Not beyond the right edge.
static byte clip_width(byte col, byte w) {
    return w > 80 - col ? 80 - col : w;
}

// ---- From and to the layout used by the form view ------------------------------

// Take over the form in use, or the automatic layout if the table has none.
static void from_layout() {
    memset(canvas, ' ', ROWS * 80);
    nf = nb = 0;
    if (form_n) {
        for (byte k = 0; k < form_n; k++) ioram_get(&flds[k], (const FormSlot*)FORM_SLOTS + k, sizeof(FormSlot));
        nf = form_n;
        const byte* p = (const byte*)FORM_DRAW;
        byte e[6];
        for (;;) {
            ioram_get(e, p, 6);
            if (e[0] == FD_SAY) {
                ioram_get(cell(e[1], e[2]), p + 4, e[3]);
                p += 4 + e[3];
            } else if (e[0] == FD_BOX) {
                memcpy(&boxes[nb++], e + 1, sizeof(Box));     // (at most MAX_BOXES)
                p += 6;
            } else {
                break;
            }
        }
    } else {
        // the automatic layout: labels on the left, one field per row
        byte n = form_rows();
        for (byte f = 0; f < n; f++) {
            byte row = TOP + 2 + f;
            const char* name = table.field(f).name;
            byte len = (byte)strlen(name);
            memcpy(cell(row, 14 - len), name, len);
            *cell(row, 14) = ':';
            FormSlot s = { f, row, FORM_COL, clip_width(FORM_COL, full_width(f)) };
            flds[nf++] = s;
        }
    }
}

// The labels: runs of text on a row, split at two or more spaces
static byte run_row, run_col, run_len;
// where to go on looking
static byte run_x = 0;

// Start looking for labels in a row; runs_next() then finds them one by one and leaves
// them in run_col and run_len.
// (Such a pair of functions is called an iterator: the caller can write "while (runs_next())"
// and needn't know how labels are found.)
static void runs_start(byte row) {
    run_row = row;
    run_x = 0;
}

// The next label in the row; false if there are no more.
static bool runs_next() {
    const char* r = cell(run_row, 0);
    while (run_x < 80 && r[run_x] == ' ') run_x++;
    if (run_x >= 80) return false;
    run_col = run_x;
    byte end = run_x;
    while (run_x < 80 && !(r[run_x] == ' ' && (run_x + 1 >= 80 || r[run_x + 1] == ' '))) {
        run_x++;
        end = run_x;
    }
    run_len = end - run_col;
    return true;
}

// Room the texts and boxes take in the draw list
static word layout_bytes() {
    // (6 bytes for a box, 4 and its characters for a text, 1 for the end)
    word n = nb * 6 + 1;
    for (byte row = TOP; row < TOP + ROWS; row++) {
        runs_start(row);
        while (runs_next()) n += 4 + run_len;
    }
    return n;
}

// Into the RAM under the I/O chips, as load_form() would have made it
static void to_layout() {
    for (byte k = 0; k < nf; k++) ioram_put((FormSlot*)FORM_SLOTS + k, &flds[k], sizeof(FormSlot));
    // p: where the next piece goes; h: the bytes in front of a text
    byte* p = (byte*)FORM_DRAW;
    for (byte i = 0; i < nb; i++) {
        byte h = FD_BOX;
        ioram_put(p, &h, 1);
        ioram_put(p + 1, &boxes[i], 5);
        p += 6;
    }
    for (byte row = TOP; row < TOP + ROWS; row++) {
        runs_start(row);
        while (runs_next()) {
            byte h[4] = { FD_SAY, row, run_col, run_len };
            ioram_put(p, h, 4);
            ioram_put(p + 4, cell(row, run_col), run_len);
            p += 4 + run_len;
        }
    }
    byte end = FD_END;
    ioram_put(p, &end, 1);
    form_n = nf;
}

// ---- Writing the .FMT ----------------------------------------------------------

// logical file number and secondary address of the .FMT
static const byte LFN_FMT = 6;

// These build up a line of the file (or of a message) in 'line'.
static void put(const char* s) {
    strcat(line, s);
}

// A number at the end of 'line'.
static void put_num(byte v) {
    utoa(v, line + strlen(line), 10);
}

// "@ row,col", the start of nearly every command.
static void put_at(byte row, byte col) {
    strcpy(line, "@ ");
    put_num(row);
    put(",");
    put_num(col);
}

// Write the line. False if the drive didn't take it all.
static bool emit() {
    put("\r\n");
    byte n = (byte)strlen(line);
    return Dbf::serial_write(LFN_FMT, line, n) == n;
}

static const char TEMP[] = "CBFORM.TMP";

// Send a drive command that ends in a file name.
static byte dos(const char* cmd, const char* name) {
    strcpy(line, cmd);
    put(name);
    return table.dos_command(line);
}

// Into a temporary file first: a full disk must not cost the old form
static bool write_fmt() {
    dos("S0:", TEMP);
    krnio_setnam("0:CBFORM.TMP,S,W");
    if (!krnio_open(LFN_FMT, table.device(), LFN_FMT)) return false;
    if (table.drive_status(nullptr, 0)) {
        krnio_close(LFN_FMT);
        return false;
    }
    strcpy(line, "* Form for ");
    char shown[17];
    name_to_ascii(shown, dbf_name);
    put(shown);
    put(" (C64 BASE)");
    bool ok = emit();
    for (byte i = 0; i < nb; i++) {
        put_at(boxes[i].r1, boxes[i].c1);
        put(" TO ");
        put_num(boxes[i].r2);
        put(",");
        put_num(boxes[i].c2);
        if (boxes[i].dbl) put(" DOUBLE");
        ok &= emit();
    }
    for (byte row = TOP; row < TOP + ROWS; row++) {
        runs_start(row);
        while (runs_next()) {
            put_at(row, run_col);
            // a quote that doesn't appear in the text
            const char* r = cell(row, run_col);
            // dq, sq: there is a double or a single quote in it. dBASE allows " ' and [ ].
            bool dq = false, sq = false;
            for (byte i = 0; i < run_len; i++) {
                if (r[i] == '"') dq = true;
                if (r[i] == '\'') sq = true;
            }
            char q = dq ? (sq ? '[' : '\'') : '"';
            char qs[2] = { q, 0 };
            put(" SAY ");
            put(qs);
            byte n = (byte)strlen(line);
            memcpy(line + n, r, run_len);
            line[n + run_len] = 0;
            qs[0] = q == '[' ? ']' : q;
            put(qs);
            ok &= emit();
        }
    }
    for (byte k = 0; k < nf; k++) {
        put_at(flds[k].row, flds[k].col);
        put(" GET ");
        put(table.field(flds[k].field).name);
        if (flds[k].width < full_width(flds[k].field)) {
            put(" PICTURE \"@S");
            put_num(flds[k].width);
            put("\"");
        }
        ok &= emit();
    }
    krnio_close(LFN_FMT);
    if (table.drive_status(nullptr, 0) || !ok) {
        dos("S0:", TEMP);
        return false;
    }
    // The new file is complete: only now does the old one go
    dos("S0:", fname);
    strcpy(line, "R0:");
    put(fname);
    put("=");
    put(TEMP);
    return table.dos_command(line) == 0;
}

// ---- Screen -----------------------------------------------------------------------

// Which field, or which box, is at this place? 0xFF if none. The last one wins, because
// it is drawn on top.
static byte field_at(byte row, byte col) {
    // (from nf - 1 down to 0)
    for (byte k = nf; k-- > 0;)
        if (flds[k].row == row && col >= flds[k].col && col < flds[k].col + flds[k].width) return k;
    return 0xFF;
}

// (see field_at)
static byte box_at(byte row, byte col) {
    for (byte i = nb; i-- > 0;) {
        const Box& b = boxes[i];
        bool on_row = (row == b.r1 || row == b.r2) && col >= b.c1 && col <= b.c2;
        bool on_col = (col == b.c1 || col == b.c2) && row >= b.r1 && row <= b.r2;
        if (on_row || on_col) return i;
    }
    return 0xFF;
}

// The label run at the cursor (run_row, run_col, run_len)?
static bool label_at(byte row, byte col) {
    runs_start(row);
    while (runs_next())
        if (col >= run_col && col < run_col + run_len) return true;
    return false;
}

// Is the cursor on a corner of the box?
static bool on_corner(const Box& b) {
    return (cy == b.r1 || cy == b.r2) && (cx == b.c1 || cx == b.c2);
}

// Work out what screen row 'row' shows in columns a to b, into comp. This is the only
// place that decides what is on top: first the text, then boxes where there is no text,
// then the fields, which cover both.
static void compose(byte row, byte a, byte b) {
    const char* r = cell(row, 0);
    memcpy(comp + a, r + a, b - a + 1);
    if (lab[0] && row == lab_row)
        for (byte i = 0, c = lab_col; lab[i] && c <= b; i++, c++)
            if (c >= a) comp[c] = lab[i];
    // boxes, where there is no text (a single space inside a label is text)
    for (byte i = 0; i < nb; i++) {
        const Box& x = boxes[i];
        if (row < x.r1 || row > x.r2 || a > x.c2 || b < x.c1) continue;
        // across: this row is the top or bottom of the box (and not just a piece of a vertical
        // line)
        bool across = x.r1 != x.r2 && x.c1 == x.c2 ? false : row == x.r1 || row == x.r2;
        for (byte c = a > x.c1 ? a : x.c1; c <= b && c <= x.c2; c++) {
            bool left = c == x.c1, right = c == x.c2;
            if (!across && !left && !right) {
                if (b < x.c2) break;
                c = x.c2 - 1;                      // on to the right side
                continue;
            }
            if (lab[0] && row == lab_row && c >= lab_col && c < lab_col + (byte)strlen(lab)) continue;
            if (r[c] != ' ' || (c && c < 79 && r[c - 1] != ' ' && r[c + 1] != ' ')) continue;
            // part: which piece of the frame belongs in this cell
            byte part = !across ? BOX_V : x.r1 == x.r2 || (!left && !right) ? BOX_H :
                        row == x.r1 ? (left ? BOX_TL : BOX_TR) : (left ? BOX_BL : BOX_BR);
            comp[c] = C::box_char(part, x.dbl);
        }
    }
    for (byte k = 0; k < nf; k++) {
        const FormSlot& s = flds[k];
        if (s.row != row) continue;
        const char* name = table.field(s.field).name;
        for (byte i = 0; i < s.width; i++) {
            byte c = s.col + i;
            char ch = *name ? *name++ : '.';
            if (c >= a && c <= b) comp[c] = ch;
        }
    }
    comp[b + 1] = 0;
}

// Print those cells.
static void show(byte row, byte a, byte b) {
    if (b > 79) b = 79;
    compose(row, a, b);
    // (blanks at the end are printed as such, which is faster)
    // e: after the last character that isn't blank
    byte e = b + 1;
    while (e > a && comp[e - 1] == ' ') e--;
    comp[e] = 0;
    C::print_field(a, row, comp + a, b - a + 1);
}

// The colours of a row: its fields stand out
static void colour_row(byte row) {
    C::set_attr(0, row, 80, COL_FG, COL_BG);
    for (byte k = 0; k < nf; k++)
        if (flds[k].row == row) C::set_attr(flds[k].col, row, flds[k].width, COL_FIELD_FG, COL_FIELD_BG);
}

// The whole form.
static void draw_all() {
    for (byte row = TOP; row < TOP + ROWS; row++) {
        colour_row(row);
        show(row, 0, 79);
    }
}

// Show the place of a field again (after it came or went)
static void show_slot(const FormSlot& s) {
    colour_row(s.row);
    show(s.row, s.col, s.col + s.width - 1);
}

// Show the cells of a box's outline again
static void show_outline(const Box& b) {
    for (byte row = b.r1; row <= b.r2; row++) {
        if (row == b.r1 || row == b.r2) {
            show(row, b.c1, b.c2);
        } else {
            show(row, b.c1, b.c1);
            show(row, b.c2, b.c2);
        }
    }
}

// Box o became n: show the cells of either outline again, but not the parts
// of the sides that both have
static void show_change(const Box& o, const Box& n) {
    if (o.dbl != n.dbl) {                      // (RUN/STOP can change the place as well)
        show_outline(o);
        show_outline(n);
        return;
    }
    // First the old outline without what the new one has, then the other way round
    for (byte pass = 0; pass < 2; pass++) {
        const Box& x = pass ? n : o;
        const Box& y = pass ? o : n;
        for (byte row = x.r1; row <= x.r2; row++) {
            if (row == x.r1 || row == x.r2) {
                show(row, x.c1, x.c2);
                continue;
            }
            bool side = row > y.r1 && row < y.r2;      // y has only its sides here
            if (!side || (x.c1 != y.c1 && x.c1 != y.c2)) show(row, x.c1, x.c1);
            if (!side || (x.c2 != y.c1 && x.c2 != y.c2)) show(row, x.c2, x.c2);
        }
    }
}

// The cursor (an inverted cell): shown while waiting for a key
static byte cursor_key() {
    C::invert_at(cx, cy);
    byte k = C::get_key();
    C::invert_at(cx, cy);
    return k;
}

// "row 5 col 12"
static void put_place(byte row, byte col) {
    put("row ");
    put_num(row);
    put(" col ");
    put_num(col);
}

// The message line while nothing else is going on: where the cursor is, and what is
// there.
static void status() {
    line[0] = 0;
    put_place(cy, cx);
    line[0] = 'R';
    byte k = field_at(cy, cx);
    byte i = box_at(cy, cx);
    if (k != 0xFF) {
        const Dbf::FieldDesc& fd = table.field(flds[k].field);
        put("   ");
        put(fd.name);
        put(" (");
        char t[2] = { fd.type, 0 };
        put(t);
        put_num(fd.length);
        put(") shown ");
        put_num(flds[k].width);
        put(" wide - RETURN moves it");
    } else if (label_at(cy, cx)) {
        put("   label - RETURN moves it");
    } else if (i != 0xFF) {
        put(on_corner(boxes[i]) ? "   box corner - RETURN changes the size" : "   box - RETURN moves it");
    }
    message(line, COL_DIM);
}

// The line with the keys.
static void help(const char* text) {
    C::set_attr(0, ROW_HELP, 80, COL_BAR_FG, COL_SPEC_BG);
    C::print_field(0, ROW_HELP, text, 80);
}

static const char* const HELP_MAIN =
    "Type text RET-Move F1-Field F3-Box F4-Remove F6-Save F7-Auto F8-Delete STOP-Back";

// Follow a cursor key, but stay on the form.
static void move_cursor(byte k) {
    if (k == KEY_LEFT && cx) cx--;
    else if (k == KEY_RIGHT && cx < 79) cx++;
    else if (k == KEY_UP && cy > TOP) cy--;
    else if (k == KEY_DOWN && cy < TOP + ROWS - 1) cy++;
    else if (k == KEY_HOME) { cx = 0; cy = TOP; }
}

// Is it one of the cursor keys?
static bool is_move(byte k) {
    return k == KEY_LEFT || k == KEY_RIGHT || k == KEY_UP || k == KEY_DOWN || k == KEY_HOME;
}

// ---- Commands ----------------------------------------------------------------------

// A command that can't be done, or how it ended: stays until the next key
static void say(const char* text) {
    message(text, COL_ERR);
    keep = true;
}

// RETURN on a field: carry it with the cursor keys, + / - width, RETURN drops. 'grip'
// is the place in the field where the cursor took hold of it.
static void carry(byte k) {
    FormSlot& s = flds[k];
    // old: as it was, for RUN/STOP; was: where it is on the screen now
    FormSlot old = s;
    byte grip = cx - old.col;
    help("MOVE FIELD: cursor keys move  + / - width  RETURN-put down  STOP-put back");
    for (;;) {
        strcpy(line, table.field(s.field).name);
        put(": ");
        put_place(s.row, s.col);
        put(", ");
        put_num(s.width);
        put(" wide");
        message(line, COL_DIM);
        byte key = cursor_key();
        FormSlot was = s;
        if (is_move(key)) {
            move_cursor(key);
            if (cx < grip) cx = grip;              // (the field stays whole on the left)
            s.row = cy;
            s.col = cx - grip;
            s.width = clip_width(s.col, old.width);
        } else if (key == '+' && s.width < full_width(s.field)) {
            old.width = s.width = clip_width(s.col, s.width + 1);
        } else if (key == '-' && s.width > 1) {
            old.width = --s.width;
            if (grip >= s.width) { grip = s.width - 1; cx = s.col + grip; }
        } else if (key == KEY_ENTER) {
            changed = true;
            break;
        } else if (key == KEY_STOP) {
            s = old;
            cx = old.col + grip;
            cy = old.row;
        }
        show_slot(was);
        show_slot(s);
        if (key == KEY_STOP) break;
    }
    help(HELP_MAIN);
}

// RETURN on a label: the same for its text. Meanwhile the text is taken off the canvas
// and kept in 'lab'; compose() shows it where it is now.
static void carry_label() {
    // where it came from (run_... will be used by others meanwhile)
    byte r0 = run_row, c0 = run_col, len = run_len;
    byte grip = cx - c0;
    char* from = cell(r0, c0);
    memcpy(lab, from, len);
    lab[len] = 0;
    memset(from, ' ', len);
    lab_row = r0;
    lab_col = c0;
    help("MOVE LABEL: cursor keys move  RETURN-put down  STOP-put back");
    message("Moving the label", COL_DIM);
    for (;;) {
        byte key = cursor_key();
        byte wr = lab_row, wc = lab_col;
        if (is_move(key)) {
            move_cursor(key);
            if (cx < grip) cx = grip;
            if (cx - grip + len > 80) cx = 80 - len + grip;
            lab_row = cy;
            lab_col = cx - grip;
        } else if (key == KEY_STOP) {
            lab_row = cy = r0;
            lab_col = c0;
            cx = c0 + grip;
        }
        if (key == KEY_STOP || key == KEY_ENTER) {
            memcpy(cell(lab_row, lab_col), lab, len);
            lab[0] = 0;
            if (key == KEY_ENTER) changed = true;
        }
        // (one cell more on each side: a space there may have become text)
        show(wr, wc ? wc - 1 : 0, wc + len);
        show(lab_row, lab_col ? lab_col - 1 : 0, lab_col + len);
        if (!lab[0]) break;
    }
    help(HELP_MAIN);
}

// Is field f on the form already?
static bool on_form(byte f) {
    for (byte k = 0; k < nf; k++) if (flds[k].field == f) return true;
    return false;
}

// F1: choose a field (first those that are not on the form yet) and place it.
static void add_field() {
    if (nf == FORM_MAX_SLOTS) { say("A form holds at most 32 fields"); return; }
    // f: the field offered; n: how many the table has
    byte f = 0, n = table.field_count();
    while (f < n && on_form(f)) f++;
    if (f == n) f = 0;
    help("ADD FIELD: F1/cursor keys-choose  RETURN-place it at the cursor  STOP-cancel");
    for (;;) {
        strcpy(line, "Add which field: ");
        put(table.field(f).name);
        if (on_form(f)) put("  (already on the form)");
        message(line, COL_MSG);
        byte key = cursor_key();
        if (key == KEY_F1 || key == KEY_DOWN || key == KEY_RIGHT) f = f + 1 < n ? f + 1 : 0;
        else if (key == KEY_UP || key == KEY_LEFT) f = f ? f - 1 : n - 1;
        else if (key == KEY_STOP) break;
        else if (key == KEY_ENTER) {
            FormSlot s = { f, cy, cx, clip_width(cx, full_width(f)) };
            flds[nf++] = s;
            changed = true;
            show_slot(s);
            break;
        }
    }
    help(HELP_MAIN);
}

// Draw or change box i with the cursor keys. 'move': the box moves with the
// cursor; else the cursor is a corner and (r0, c0) the opposite one. True if
// it was kept (RETURN); RUN/STOP puts the old box back.
static bool shape_box(byte i, bool move, byte r0, byte c0) {
    Box& b = boxes[i];
    // first, x0, y0: box and cursor before, for RUN/STOP
    Box first = b;
    byte x0 = cx, y0 = cy;
    help(move ? "MOVE BOX: cursor keys move  F3-single/double  RETURN-put down  STOP-put back"
              : "BOX: cursor keys to the other corner  F3-single/double  RETURN-done  STOP-cancel");
    for (;;) {
        strcpy(line, b.r1 == b.r2 || b.c1 == b.c2 ? "Line: " : "Box: ");
        put_place(b.r1, b.c1);
        put(" to ");
        put_place(b.r2, b.c2);
        message(line, COL_DIM);
        byte key = cursor_key();
        Box was = b;
        if (is_move(key)) {
            byte ox = cx, oy = cy;
            move_cursor(key);
            if (move) {
                // dr, dc: how far the cursor went
                int dr = (int)cy - oy, dc = (int)cx - ox;
                if (b.r1 + dr < TOP || b.r2 + dr >= TOP + ROWS || b.c1 + dc < 0 || b.c2 + dc > 79) {
                    cx = ox;                       // the whole box stays on the form
                    cy = oy;
                } else {
                    b.r1 += dr; b.r2 += dr;
                    b.c1 += dc; b.c2 += dc;
                }
            } else {
                b.r1 = r0 < cy ? r0 : cy;  b.r2 = r0 < cy ? cy : r0;
                b.c1 = c0 < cx ? c0 : cx;  b.c2 = c0 < cx ? cx : c0;
            }
        } else if (key == KEY_F3) {
            // (0 becomes 1, and 1 becomes 0)
            b.dbl ^= 1;
        } else if (key == KEY_ENTER) {
            help(HELP_MAIN);
            if (b.r1 == b.r2 && b.c1 == b.c2) return false;
            changed = true;
            return true;
        } else if (key == KEY_STOP) {
            b = first;
            cx = x0;
            cy = y0;
        } else {
            continue;
        }
        show_change(was, b);
        if (key == KEY_STOP) {
            help(HELP_MAIN);
            return false;
        }
    }
}

// Take box i out of the list and off the screen.
static void drop_box(byte i) {
    Box b = boxes[i];
    nb--;
    memmove(&boxes[i], &boxes[i + 1], (nb - i) * sizeof(Box));
    show_outline(b);
}

// F3: a new box (or line) from the cursor to the opposite corner
static void add_box() {
    if (nb == MAX_BOXES) { say("A form holds at most 32 boxes"); return; }
    Box b = { cy, cx, cy, cx, 0 };
    boxes[nb++] = b;
    show(cy, cx, cx);
    if (!shape_box(nb - 1, false, cy, cx)) drop_box(nb - 1);
}

// RETURN: pick up what is at the cursor (as it is seen: field, label, box),
// else go to the start of the next row
static void pick_up() {
    byte k = field_at(cy, cx);
    if (k != 0xFF) { carry(k); return; }
    if (label_at(cy, cx)) { carry_label(); return; }
    byte i = box_at(cy, cx);
    if (i != 0xFF) {
        const Box& b = boxes[i];
        shape_box(i, !on_corner(b), cy == b.r1 ? b.r2 : b.r1, cx == b.c1 ? b.c2 : b.c1);
        if (b.r1 == b.r2 && b.c1 == b.c2) drop_box(i);      // pulled together to nothing
    } else if (cy < TOP + ROWS - 1) {
        cy++;
        cx = 0;
    }
}

// F4: remove what is at the cursor
static void remove_at() {
    byte k = field_at(cy, cx);
    if (k != 0xFF) {
        FormSlot s = flds[k];
        nf--;
        memmove(&flds[k], &flds[k + 1], (nf - k) * sizeof(FormSlot));
        show_slot(s);
    } else if (label_at(cy, cx)) {
        memset(cell(cy, run_col), ' ', run_len);
        show(cy, run_col, run_col + run_len - 1);
    } else {
        byte i = box_at(cy, cx);
        if (i == 0xFF) { say("Nothing to remove at the cursor"); return; }
        drop_box(i);
    }
    changed = true;
}

// Typed text (its neighbours too: a space between letters hides a box line)
static void put_char(byte col, char c) {
    *cell(cy, col) = c;
    changed = true;
    show(cy, col ? col - 1 : 0, col + 1);
}

// F6. False if it wasn't saved; the message says why.
static bool save() {
    if (!nf) {
        message("Put at least one field on the form (F1)", COL_ERR);
        return false;
    }
    if (layout_bytes() > FORM_DRAW_END - FORM_DRAW) {
        message("Too much text for one form - shorten or remove some labels", COL_ERR);
        return false;
    }
    if (form_lossy && ask("This .FMT has lines only dBASE uses; saving drops them. Save? Y/N") != 'y') {
        message("Not saved", COL_ERR);
        return false;
    }
    message("Saving the form...", COL_DIM);
    if (!write_fmt()) {
        message("Couldn't write the form - disk full or write protected?", COL_ERR);
        return false;
    }
    to_layout();
    form_lossy = false;
    changed = false;
    char shown[17];
    name_to_ascii(shown, fname);
    message2("Form saved as ", shown, COL_DIM);
    return true;
}

// F8 F: the designer. Returns when the user leaves it.
void design_form() {
    form_name(fname);
    from_layout();
    changed = false;
    cx = 0;
    cy = TOP;
    help(HELP_MAIN);
    draw_all();
    for (;;) {
        if (!keep) status();
        keep = false;
        byte k = cursor_key();
        if (is_move(k)) {
            move_cursor(k);
        } else if (k == KEY_ENTER) {
            pick_up();
        } else if (k == KEY_F1) {
            add_field();
        } else if (k == KEY_F3) {
            add_box();
        } else if (k == KEY_F4) {
            remove_at();
        } else if (k == KEY_F6) {
            save();
            keep = true;
        } else if (k == KEY_F7) {
            if (ask("Start again from the automatic layout? Y/N") == 'y') {
                byte n = form_n;
                form_n = 0;
                from_layout();
                form_n = n;
                changed = true;
                draw_all();
            }
        } else if (k == KEY_F8) {
            if (ask("Delete the form and use the automatic layout? Y/N") == 'y') {
                dos("S0:", fname);
                form_n = 0;
                form_lossy = false;
                message("Form deleted - the automatic layout is used", COL_DIM);
                return;
            }
        } else if (k == KEY_STOP) {
            if (changed) {
                char a = ask("Save the form first? Y/N (RUN/STOP: stay)");
                if (!a) continue;
                if (a == 'y' && !save()) { keep = true; continue; }
            }
            if (!changed) message("");
            return;
        } else if (k == KEY_BACKSPACE) {
            if (cx) cx--;
            put_char(cx, ' ');
        } else if (k >= 0x20 && k < 0x7F) {
            put_char(cx, (char)k);
            if (cx < 79) cx++;
        }
    }
}
