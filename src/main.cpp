// C64 BASE - a dBASE III / Q&A style database for the C64 in 80x25 text.
//
// Resident part: screen, navigation, record editing, overlay loader.
// Rarely used functions live in overlays loaded from disk (see app.h):
//   ovl_file.cpp    CBFILE    open, index, save, pack, menu
//   ovl_search.cpp  CBSEARCH  Q&A style retrieve spec (search), CSV export
//   ovl_struct.cpp  CBSTRUCT  new table, modify structure
//   ovl_cmd.cpp     CBCMD     dot prompt (LIST, REPLACE ...)
//   ovl_font.cpp    CBFONT    font, start screen, settings (once, at the start)
//   ovl_form.cpp    CBFORM    form designer
//
// Keys
//   CRSR down/right, +   next record          (BROWSE: down = next, right = page)
//   CRSR up/left, -      previous record      (BROWSE: up = prev,  left = page)
//   HOME / CLR           first / last record
//   RETURN   edit record (RETURN/CRSR between fields, SHIFT+RETURN keep, STOP cancel)
//   F1 find  F2 add  F3 FORM/BROWSE  F4 delete/recall  F5 index order
//   F6 save  F7 search  F8 menu (open, pack, ...)
//   RUN/STOP leave search results (show all records), or quit

//
// HOW IT RUNS. main() sets up the memory, loads the font and opens a table. Then it
// waits for a key, does what the key asks for, and calls refresh() to bring the screen
// up to date, for ever. Whatever a key does, it only has to leave the shared variables
// right (pos, use_index, ...); refresh() takes care of showing them.
//
// This file must stay small. It shares $0880-$68FF with parts of the libraries, all
// variables and the stack, and that is nearly full (tools/memory.py shows how much is
// left). New features belong in an overlay.
#include "app.h"
#include <c64/memmap.h>
#include <c64/kernalio.h>
#include <c64/vic.h>
#include <string.h>
#include <stdlib.h>

// Oscar64 has no linker command line: these lines add the other source files.
#pragma compile("ovl_file.cpp")
#pragma compile("ovl_search.cpp")
#pragma compile("ovl_struct.cpp")
#pragma compile("ovl_cmd.cpp")
#pragma compile("ovl_font.cpp")
#pragma compile("ovl_form.cpp")
#pragma optimize(size, outline)

// ---- State ---------------------------------------------------------------

// In the region at $AC00, not in the program file.
#pragma bss(buffers)
char spec[SPEC_FIELDS][SPEC_LEN + 1];
char pool[POOL_BYTES];
#pragma bss(bss)

// The variables that app.h describes. Those without a value are 0 at the start.
Dbf::Table table;
Dbf::Index index((Dbf::IndexEntry*)pool, 0);

char dbf_name[17] = "CUSTOMER.DBF";
char idx_name[17];
byte dbf_device = DEVICE;
bool have_index;
bool use_index;
bool browse_mode;
byte form_n;
bool form_lossy;
word pos;               // position in the current order
word drawn_top;         // browse page currently on screen (0xFFFF = none)
char buf[256];
bool filtered;
word result_count;
char last_msg[80];
byte last_msg_fg;
char cfg_name[17];
byte cfg_order;
byte pend_cmd;
char pend_name[17];
byte pend_dev;
byte cfg_dev;

// The list view: the position shown in its first row, and the one that is highlighted
// on the screen now.
static word browse_top;
static word drawn_sel;

static const byte BROWSE_HDR = 2;
static const byte BROWSE_ROW = 4;   // first data row
static const byte BROWSE_N   = 18;  // data rows on screen

// The columns of the list view, worked out by browse_layout(): which field, where, and
// how wide. Fields that don't fit on the line aren't shown.
enum { MAX_COLS = 16 };
static byte col_field[MAX_COLS];
static byte col_x[MAX_COLS];
static byte col_w[MAX_COLS];
static byte num_cols;

// ---- Search results in the RAM under the I/O chips ($D000-$D7FF) ----------

static word* const results = (word*)0xD000;   // MAX_RESULTS entries

// The I/O chips cover $D000-$DFFF. To reach the RAM below them they are switched off
// for a moment, and with them the ROMs. Interrupts that come in meanwhile go through a
// "trampoline" that switches the ROM back on (mmap_trampoline in main).
word result_get(word i) {
    char m = mmap_set(MMAP_RAM);
    word r = results[i];
    mmap_set(m);
    return r;
}

// Copy n bytes from the RAM under the I/O chips.
void ioram_get(void* dst, const void* src, byte n) {
    char m = mmap_set(MMAP_RAM);
    memcpy(dst, src, n);
    mmap_set(m);
}

// Copy n bytes into the RAM under the I/O chips.
void ioram_put(void* dst, const void* src, byte n) {
    char m = mmap_set(MMAP_RAM);
    memcpy(dst, src, n);
    mmap_set(m);
}

// Note record 'rec' as match number i of a search.
void result_set(word i, word rec) {
    ioram_put(results + i, &rec, 2);
}

// Forget the search result: all records are shown again.
void clear_search() {
    filtered = false;
    result_count = 0;
}

// ---- Overlays ------------------------------------------------------------------

// Which overlay is in memory (0 = none), and the drive it came from.
static byte ovl_current;
static byte ovl_device;
static const char build_stamp[] = BUILD_STAMP;

// By overlay number: the file's name, and what to call it while it is loading.
static const char* const ovl_names[] = {
    "", "CBFILE", "CBSEARCH", "CBSTRUCT", "CBCMD", "CBFONT", "CBFORM"
};
static const char* const ovl_titles[] = {
    "", "file functions", "search", "table design", "command prompt", "font", "form designer"
};
static const char* overlay_name(byte id)  { return ovl_names[id]; }
static const char* overlay_title(byte id) { return ovl_titles[id]; }

static const byte LFN_OVERLAY = 5;

// Load overlay 'id' from drive 'dev' into the overlay slot, showing progress. The file
// is called e.g. CBFILE on a disk image, or CBFILE.PRG when the .prg files are copied
// to an SD card or a host folder: both are tried.
//
// Every overlay begins with the date and time of the build, and so does the resident
// program. If they differ, the files are from different builds: the addresses in one
// don't fit the other, and running it would crash.
//
// Returns 0 = not found, 1 = loaded, 2 = found but from another build.
static byte load_overlay(byte id, byte dev) {
    char name[16];
    for (byte attempt = 0; attempt < 2; attempt++) {
        strcpy(name, overlay_name(id));
        if (attempt) strcat(name, ".PRG");
        krnio_setnam(name);
        if (!krnio_open(LFN_OVERLAY, dev, 0)) continue;

        // a program file starts with its load address: must be the slot
        word addr = 0;
        bool ok = krnio_read(LFN_OVERLAY, (char*)&addr, 2) == 2 && addr == OVL_START;
        if (ok && krnio_chkin(LFN_OVERLAY)) {
            // One read loop on an open channel: re-selecting the channel per
            // block would cost serial bus commands. Progress every 512 bytes.
            char* dst = (char*)OVL_START;
            word got = 0;
            const word room = OVL_END - OVL_START;
            // "Loading search from drive 9...  0.0 KB": text once, then the number
            strcpy(last_msg, "Loading ");
            strcat(last_msg, overlay_title(id));
            strcat(last_msg, " from drive ");
            utoa(dev, last_msg + strlen(last_msg), 10);
            strcat(last_msg, "...");
            C::print_field(1, ROW_MSG, last_msg, 78);
            byte num_x = (byte)strlen(last_msg) + 2;
            char num[8];
            for (;;) {
                char c = krnio_chrin();
                byte st = *(volatile byte*)0x90;     // KERNAL I/O status
                if (st & 0xBF) break;                // error other than end of file
                if (got < room) dst[got++] = c;
                if (st & 0x40) break;                // end of file
                if ((got & 511) == 0) {
                    utoa(got / 1024, num, 10);
                    strcat(num, got & 512 ? ".5 KB" : ".0 KB");
                    C::print_at(num_x, ROW_MSG, num);
                }
            }
            krnio_clrchn();
            krnio_close(LFN_OVERLAY);
            if (got < sizeof(build_stamp)) return 0;
            return memcmp((const char*)OVL_START, build_stamp, sizeof(build_stamp)) == 0 ? 1 : 2;
        }
        krnio_close(LFN_OVERLAY);
    }
    return 0;
}

// File names for the screen: PETSCII to our character set (see app.h).
void name_to_ascii(char* dst, const char* src) {
    while (*src) {
        byte c = *src++;
        if (c >= 0x41 && c <= 0x5A) c += 0x20;            // unshifted -> a-z
        else if (c >= 0xC1 && c <= 0xDA) c -= 0x80;       // shifted   -> A-Z
        else if (c >= 0x61 && c <= 0x7A) c -= 0x20;       // (same as shifted)
        *dst++ = c;
    }
    *dst = 0;
}

// The other way round, in place.
void name_to_petscii(char* s) {
    for (; *s; s++) {
        byte c = *s;
        if (c >= 'a' && c <= 'z') *s = c - 0x20;
        else if (c >= 'A' && c <= 'Z') *s = c + 0x80;
    }
}

// The drive the overlays come from.
byte program_device() {
    return ovl_device;
}

// Tries the drive that worked last time first, then drives 8 to 11, so the program disk
// may be in another drive.
bool use_overlay(byte id) {
    // a big index's file channel: the overlay (or loading it) may need the
    // drive's channels; it is re-opened when needed
    index.release();
    if (ovl_current == id) return true;
    ovl_current = 0;
    // The KERNAL aborts disk reads while RUN/STOP is held down ($91 = $7F):
    // wait until it is released (e.g. when quitting with RUN/STOP).
    while (*(volatile byte*)0x91 == 0x7F) ;
    C::clear_rect(0, ROW_MSG, 80, 1);
    C::set_attr(0, ROW_MSG, 80, COL_DIM, COL_BG);
    byte wrong_dev = 0;
    // the drive that worked last time (or the program's drive) first, then 8-11
    for (byte i = 0; i < 5; i++) {
        byte dev = i == 0 ? ovl_device : 7 + i;
        if (i > 0 && dev == ovl_device) continue;
        byte r = load_overlay(id, dev);
        if (r == 1) {
            ovl_device = dev;
            ovl_current = id;
            return true;
        }
        if (r == 2 && !wrong_dev) wrong_dev = dev;
    }
    strcpy(buf, overlay_name(id));
    if (wrong_dev) {
        strcat(buf, " on drive ");
        utoa(wrong_dev, buf + strlen(buf), 10);
        strcat(buf, " is from a different build - copy all files again");
    } else {
        strcat(buf, " not found on drives 8-11");
    }
    message(buf, COL_ERR);
    return false;
}

// ---- Helpers -------------------------------------------------------------

// Text to a number.
word to_word(const char* s) {
    while (*s == ' ') s++;
    word v = 0;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return v;
}

// The index name with FMT instead of 64X (made in make_index_name()).
void form_name(char* out) {
    strcpy(out, idx_name);
    char* e = out + strlen(out) - 3;
    bool shifted = (byte)e[2] >= 0xC1;     // same case as the index name
    e[0] = shifted ? '\xC6' : 'F';
    e[1] = shifted ? '\xCD' : 'M';
    e[2] = shifted ? '\xD4' : 'T';
}

// How many records are shown now.
word total() {
    if (filtered) return result_count;
    return use_index ? index.count() : table.record_count();
}

// The record at position p of the order shown now.
word rec_at(word p) {
    if (filtered) return result_get(p);
    return use_index ? index.rec_no(p) : p;
}

// The position of a record; 0 if it isn't shown.
word pos_of(word rec) {
    if (filtered) {
        for (word i = 0; i < result_count; i++)
            if (result_get(i) == rec) return i;
        return 0;
    }
    if (!use_index) return rec;
    word p = index.position_of(rec);
    return p < index.count() ? p : 0;
}

static void page_indicator();
static const byte PAGE_X = 62;

// Show a text on the message line, and remember it.
void message(const char* text, byte fg) {
    strncpy(last_msg, text, 79);
    last_msg[79] = 0;
    last_msg_fg = fg;
    C::set_attr(0, ROW_MSG, 80, fg, COL_BG);
    C::put_at(0, ROW_MSG, ' ');
    // (in list view the right end shows the page)
    bool list = browse_mode && table.is_open();
    C::print_field(1, ROW_MSG, last_msg, list ? PAGE_X - 1 : 79);
    if (list) page_indicator();
}

// Two texts as one message, cut to fit the line.
void message2(const char* a, const char* b, byte fg) {
    strcpy(buf, a);
    strncat(buf, b, 78 - strlen(a));
    message(buf, fg);
}

// The line at the bottom with the keys. \x18 and \x19 are arrows in the font.
void help_bar(byte mode) {
    C::set_attr(0, ROW_HELP, 80, COL_BAR_FG, mode == 2 ? COL_SPEC_BG : COL_BAR_BG);
    C::print_field(0, ROW_HELP,
        mode == 1 ? " RETURN/\x18\x19 Next/previous field   SHIFT+RETURN Keep record   RUN/STOP Cancel" :
        mode == 2 ? " SEARCH: type conditions   SHIFT+RETURN Search   F7 Clear all   RUN/STOP Cancel" :
                    filtered ? "RET Edit F1 Find F2 Add F3 View F4 Del F5 Order F7 Search  STOP Show all"
                             : "RET Edit F1 Find F2 Add F3 View F4 Del F5 Order F6 Save F7 Search F8 Menu . Cmd",
        80);
}

// Ask a yes/no question on the message line. Returns 'y', 'n' or 0 (RUN/STOP).
char ask(const char* question) {
    message(question);
    for (;;) {
        byte k = C::get_key();
        if (k == 'y' || k == 'Y') return 'y';
        if (k == 'n' || k == 'N') return 'n';
        if (k == KEY_STOP) return 0;
    }
}

// Put text into the title line being made in buf
static void bar_text(byte col, const char* s, byte w) {
    while (*s && w--) buf[col++] = *s++;
}

// The right end of the title bar: the view, or the state of the record
static void badge(const char* s, byte fg, byte bg) {
    C::set_attr(70, ROW_TITLE, 10, fg, bg);
    C::print_field(71, ROW_TITLE, s, 9);
}

// Name, position, order, and how the records are read: RAM (all in memory), SEEK (the
// drive can jump to a record) or DISK (it can't).
void title_bar() {
    // the whole line is made in buf and printed once, so it doesn't flicker
    memset(buf, ' ', 80);
    buf[80] = 0;
    buf[10] = buf[26] = buf[44] = buf[62] = buf[69] = 0xB3;
    char* t = buf + 100;

    bar_text(1, "C64 BASE", 8);
    t[0] = 0;
    if (dbf_device != DEVICE) {
        utoa(dbf_device, t, 10);
        strcat(t, ":");
    }
    name_to_ascii(t + strlen(t), dbf_name);
    if (table.modified()) strcat(t, "*");
    bar_text(12, t, 14);

    word n = total(), of = table.record_count();
    strcpy(t, "Rec ");
    if (filtered) { strcpy(t, "Found "); of = result_count; }
    if (n) utoa((filtered ? pos : rec_at(pos)) + 1, t + strlen(t), 10);
    else strcat(t, "-");
    strcat(t, "/");
    utoa(of, t + strlen(t), 10);
    bar_text(28, t, 16);                         // "Rec 10001/10001"

    bar_text(46, use_index ? "Order" : "Order natural", 16);
    if (use_index) bar_text(52, table.field(index.field()).name, 10);
    bar_text(64, table.cached() ? "RAM" : table.fast_seek() ? "SEEK" : "DISK", 4);

    C::set_attr(0, ROW_TITLE, 80, COL_BAR_FG, filtered ? COL_SPEC_BG : COL_BAR_BG);
    C::print_field(0, ROW_TITLE, buf, 70);
    C::print_field(70, ROW_TITLE, browse_mode ? " BROWSE" : " FORM", 10);
}

// Everything between the title and the message line.
static void clear_work_area() {
    C::clear_rect(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1);
    C::fill_attr(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1, COL_FG, COL_BG);
}

// ---- FORM view (Q&A style) -------------------------------------------------

// The automatic form has room for 19 fields; tables may have up to 32.
byte form_rows() {
    byte n = table.field_count();
    return n > SPEC_FIELDS ? SPEC_FIELDS : n;
}

// The width on screen, at most what fits beside the label. Longer fields scroll while
// they are edited.
byte form_width(byte f) {
    const Dbf::FieldDesc& fd = table.field(f);
    byte w = fd.length;
    if (fd.type == 'D') w = 10;
    if (w > 59) w = 59;
    return (w + 2) & 0xFE;            // room for the cursor, even -> no colour clash
}

// Longest text the user may type into a field
static byte edit_length(byte f) {
    const Dbf::FieldDesc& fd = table.field(f);
    if (fd.type == 'D') return 10;
    if (fd.type == 'L') return 1;
    return fd.length;
}

// Where field slot k of the form is: a custom form's, or the automatic layout
// (one field per row, labels on the left)
static byte form_count() {
    return form_n ? form_n : form_rows();
}

// Where field number k of the form is, on either kind of form.
static void form_slot(byte k, FormSlot& s) {
    if (form_n) {
        ioram_get(&s, (const FormSlot*)FORM_SLOTS + k, sizeof(FormSlot));
    } else {
        s.field = k;
        s.row = ROW_TOP + 2 + k;
        s.col = FORM_COL;
        s.width = form_width(k);
    }
}

// A custom form: its texts, boxes and lines
static void form_draw() {
    const byte* p = (const byte*)FORM_DRAW;
    byte e[5];
    for (;;) {
        ioram_get(e, p, 5);
        if (e[0] == FD_SAY) {
            ioram_get(buf, p + 4, e[3]);
            buf[e[3]] = 0;
            C::print_at(e[2], e[1], buf);
            p += 4 + e[3];
        } else if (e[0] == FD_BOX) {
            ioram_get(e, p + 1, 5);
            C::draw_box(e[1], e[0], e[3] - e[1] + 1, e[2] - e[0] + 1, e[4]);
            p += 6;
        } else {
            break;
        }
    }
}

// The form without the values: labels, boxes, and the grey fields.
void form_frame() {
    clear_work_area();
    if (form_n && table.is_open()) {
        form_draw();
    } else {
        C::set_attr(0, ROW_TOP, 80, COL_DIM, COL_BG);
        C::set_attr(0, ROW_BOTTOM, 80, COL_DIM, COL_BG);
        C::fill_attr(0, ROW_TOP, 2, ROW_BOTTOM - ROW_TOP + 1, COL_DIM, COL_BG);
        C::fill_attr(78, ROW_TOP, 2, ROW_BOTTOM - ROW_TOP + 1, COL_DIM, COL_BG);
        C::draw_box(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1, true);
    }
    if (!table.is_open()) return;

    for (byte k = 0; k < form_count(); k++) {
        FormSlot s;
        form_slot(k, s);
        C::set_attr(s.col, s.row, s.width, COL_FIELD_FG, COL_FIELD_BG);
        if (form_n) continue;

        const Dbf::FieldDesc& fd = table.field(k);
        byte len = (byte)strlen(fd.name);
        C::print_at(14 - len, s.row, fd.name);
        C::put_at(14, s.row, ':');
        // type and size on the right, dBASE style
        buf[0] = fd.type; buf[1] = ' ';
        utoa(fd.length, buf + 2, 10);
        if (fd.decimals) {
            strcat(buf, ".");
            utoa(fd.decimals, buf + strlen(buf), 10);
        }
        C::set_attr(70, s.row, 8, COL_DIM, COL_BG);
        C::print_at(71, s.row, buf);
    }
}

// Show the record that is in table.rec_buf
static void form_show() {
    for (byte k = 0; k < form_count(); k++) {
        FormSlot s;
        form_slot(k, s);
        table.format_field(s.field, buf);
        C::print_field(s.col, s.row, buf, s.width);
    }
    // (in the title bar, where no form can be in the way)
    if (table.current_record() == Dbf::NEW_RECORD) badge("NEW", BLACK, LIGHT_GREEN);
    else if (table.is_deleted()) badge("DELETED", WHITE, RED);
}

// Get the current record into rec_buf. False, with a message, if the drive can't read
// it: it must not be edited then, or blanks would replace it.
static bool load_current() {
    if (table.read_record(rec_at(pos)) == Dbf::OK) return true;
    message2("Can't read this record  ", table.last_status(), COL_ERR);
    return false;
}

// The current record on the form. If the table is empty, the fields are cleared.
static void form_values() {
    if (!total()) {                              // empty fields
        for (byte k = 0; k < form_count(); k++) {
            FormSlot s;
            form_slot(k, s);
            C::print_field(s.col, s.row, "", s.width);
        }
        if (last_msg_fg != COL_ERR) message("No records - F2 adds one");
        return;
    }
    load_current();                              // (blank if it can't be read)
    form_show();
}

// ---- BROWSE view (dBASE style) ---------------------------------------------

// Give each field a column as wide as its contents or its name, until the line is full.
static void browse_layout() {
    num_cols = 0;
    byte x = 1;
    for (byte f = 0; f < table.field_count() && num_cols < MAX_COLS; f++) {
        const Dbf::FieldDesc& fd = table.field(f);
        byte w = fd.length;
        if (fd.type == 'D') w = 10;
        byte nl = (byte)strlen(fd.name);
        if (w < nl) w = nl;
        if (w > 24) w = 24;
        if (x + w > 79) {
            if (79 - x < 4) break;
            w = 79 - x;           // last column gets what is left
        }
        col_field[num_cols] = f;
        col_x[num_cols] = x;
        col_w[num_cols] = w;
        num_cols++;
        x += w + 1;
        if (x >= 79) break;
    }
}

// The headings and lines of the list view.
static void browse_frame() {
    clear_work_area();
    if (!table.is_open()) return;
    browse_layout();
    C::set_attr(0, BROWSE_HDR, 80, YELLOW, COL_BG);
    C::set_attr(0, BROWSE_HDR + 1, 80, COL_DIM, COL_BG);
    C::draw_hline(0, BROWSE_HDR + 1, 80);
    for (byte c = 0; c < num_cols; c++) {
        C::print_at(col_x[c], BROWSE_HDR, table.field(col_field[c]).name);
        if (c) {
            byte sx = col_x[c] - 1;
            C::put_at(sx, BROWSE_HDR, 0xB3);
            C::put_at(sx, BROWSE_HDR + 1, 0xC5);
        }
    }
    drawn_top = 0xFFFF;
}

// Show the record at position p in screen row 'row'; past the end the row is cleared.
static void browse_row(word p, byte row) {
    if (p >= total()) {
        C::clear_rect(0, row, 80, 1);
        return;
    }
    table.read_record(rec_at(p));
    C::put_at(0, row, table.is_deleted() ? '*' : ' ');
    for (byte c = 0; c < num_cols; c++) {
        table.format_field(col_field[c], buf);
        C::print_field(col_x[c], row, buf, col_w[c]);
        if (c) C::put_at(col_x[c] - 1, row, 0xB3);
    }
}

// Highlight a row, or take the highlight off. Only the colours change.
static void browse_select(word p, bool on) {
    if (p < browse_top || p >= browse_top + BROWSE_N) return;
    byte row = BROWSE_ROW + (byte)(p - browse_top);
    if (on) C::set_attr(0, row, 80, COL_SEL_FG, COL_SEL_BG);
    else    C::set_attr(0, row, 80, COL_FG, COL_BG);
}

// "Page x of y" at the right end of the status row (list view only)

// "Page x of y" at the right end of the message line.
static void page_indicator() {
    if (!browse_mode || !table.is_open()) return;
    word t = total();
    word pages = t ? (t + BROWSE_N - 1) / BROWSE_N : 1;
    char s[20];
    strcpy(s, "Page ");
    utoa(pos / BROWSE_N + 1, s + 5, 10);
    strcat(s, " of ");
    utoa(pages, s + strlen(s), 10);
    byte n = (byte)strlen(s);
    C::clear_rect(PAGE_X, ROW_MSG, 80 - PAGE_X, 1);
    C::set_attr(PAGE_X, ROW_MSG, 80 - PAGE_X, YELLOW, COL_BG);
    C::print_at(79 - n, ROW_MSG, s);
}

// Bring the list up to date with 'pos'. If the cursor stays on the page, only the
// highlight moves; that is quick. Setting drawn_top to 0xFFFF anywhere in the program
// forces the page to be drawn again.
static void browse_update() {
    // paging: the cursor's page is shown, not a scrolling window
    browse_top = pos - pos % BROWSE_N;

    if (browse_top != drawn_top) {
        for (byte i = 0; i < BROWSE_N; i++) {
            C::set_attr(0, BROWSE_ROW + i, 80, COL_FG, COL_BG);
            browse_row(browse_top + i, BROWSE_ROW + i);
        }
        drawn_top = browse_top;
    } else {
        browse_select(drawn_sel, false);
    }
    if (total()) browse_select(pos, true);
    drawn_sel = pos;
    page_indicator();
}

// ---- Screen management -----------------------------------------------------

// Draw the frame of the current view again; refresh() fills it.
void redraw_all() {
    if (browse_mode) browse_frame();
    else             form_frame();
}

// Show the state after a key was handled.
static void refresh() {
    // the help line differs while search results are shown
    static byte help_state;                 // 0 = not drawn yet, else filtered + 1
    if (help_state != (byte)filtered + 1) {
        help_state = (byte)filtered + 1;
        help_bar();
    }
    title_bar();
    if (!table.is_open()) return;
    if (browse_mode) browse_update();
    else             form_values();
}

static const char no_room[] = "No room for more changes - save (F6) first";

// ---- Editing -----------------------------------------------------------------

// The little triangle in front of the field being edited (automatic form only).
static void edit_marker(byte row, bool on) {
    if (!form_n) C::put_at(1, row, on ? (char)0x10 : ' ');
}

// The next slot (or the one before) that can be edited: not a memo field.
// Wraps round; back at n if there is no other.
static byte next_slot(byte n, bool up) {
    byte nf = form_count(), k = n;
    do {
        if (up) k = k ? k - 1 : nf - 1;
        else    k = k + 1 < nf ? k + 1 : 0;
        FormSlot s;
        form_slot(k, s);
        if (table.field(s.field).type != 'M') break;
    } while (k != n);
    return k;
}

// Edit the record in rec_buf (an existing one, or one from new_record()). Returns true
// if it was kept.
//
// Each turn of the loop edits one field: format it, let the user type, check and store
// it, and go to the next field, or stay if the text isn't valid. Nothing is kept until
// write_record() at the end, so RUN/STOP only has to forget rec_buf.
static bool edit_record() {
    bool adding = table.current_record() == Dbf::NEW_RECORD;
    if (browse_mode) {
        browse_mode = false;
        form_frame();
    }
    form_show();
    help_bar(1);
    message(adding ? "New record" : "Editing record", COL_DIM);

    byte n = next_slot(form_count() - 1, false);     // slot being edited: the first
    bool retry = false;               // keep the rejected text for correcting
    for (;;) {
        FormSlot s;
        form_slot(n, s);
        byte f = s.field;
        if (table.field(f).type == 'M') {           // nothing but memo fields
            table.invalidate();
            help_bar();
            message("Memo fields can't be edited here", COL_ERR);
            return false;
        }
        byte row = s.row;
        byte w = s.width;
        edit_marker(row, true);
        C::set_attr(s.col, row, w, COL_FIELD_FG, COL_EDIT_BG);

        if (!retry) table.format_field(f, buf);
        retry = false;
        byte k = C::input(s.col, row, w, buf, edit_length(f));

        C::set_attr(s.col, row, w, COL_FIELD_FG, COL_FIELD_BG);
        edit_marker(row, false);

        if (k == KEY_STOP) {
            table.invalidate();                  // throw the edits away
            help_bar();
            message(adding ? "Record not added" : "Changes discarded", COL_DIM);
            return false;
        }

        Dbf::Error e = table.set_field_text(f, buf);
        if (e != Dbf::OK) {
            const Dbf::FieldDesc& fd = table.field(f);
            const char* hint = fd.type == 'D' ? " - use " :
                               fd.type == 'L' ? " - use Y or N" :
                               (fd.type == 'N' || fd.type == 'F') ? " - number too long or not a number" :
                               " - too long";
            // (made behind the typed text, which stays in buf for correcting;
            // it is short, or it could only be a text, and those always fit)
            buf[63] = 0;
            char* m = buf + 64;
            strcpy(m, "Invalid ");
            strcat(m, fd.name);
            strcat(m, hint);
            if (fd.type == 'D') strcat(m, Dbf::date_pattern());
            message(m, COL_ERR);
            retry = true;
            continue;                            // stay on this field
        }
        table.format_field(f, buf);              // show it the way it is stored
        C::print_field(s.col, row, buf, w);
        message("", COL_DIM);

        if (k == KEY_SHIFT_ENTER) break;
        byte to = next_slot(n, k == KEY_UP);             // up from the first: the last
        if ((k == KEY_ENTER || k == KEY_DOWN) && to <= n) break;   // done
        if (k == KEY_UP || to > n) n = to;
    }

    help_bar();
    // Kept. Now the index must follow, and the user must be warned when the room for
    // changes runs out.
    Dbf::Error e = table.write_record();
    if (e == Dbf::ERR_FULL) {
        table.invalidate();
        message(no_room, COL_ERR);
        return false;
    }
    word rec = table.current_record();
    if (have_index && index.update(table, rec) != Dbf::OK) {
        have_index = use_index = false;
        message("Index full - switched to natural order", COL_ERR);
    } else {
        word left = table.changes_left();
        if (left < 5) {
            strcpy(buf, "Kept. Room for ");
            utoa(left, buf + strlen(buf), 10);
            strcat(buf, " more changes - save soon (F6)");
            message(buf, COL_MSG);
        } else {
            message(adding ? "Record added (F6 saves to disk)" : "Record changed (F6 saves to disk)", COL_DIM);
        }
    }
    // a new record joins the current search results
    if (adding && filtered && result_count < MAX_RESULTS)
        result_set(result_count++, rec);
    pos = pos_of(rec);
    return true;
}

// F4. dBASE only marks deleted records; F8 P removes them.
static void cmd_delete() {
    if (!total()) return;
    if (!load_current()) return;
    bool del = !table.is_deleted();
    table.set_deleted(del);
    if (table.write_record() == Dbf::ERR_FULL) {
        table.invalidate();
        message(no_room, COL_ERR);
        return;
    }
    drawn_top = 0xFFFF;
    message(del ? "Marked as deleted (F8 Menu > Pack removes it, F4 again recalls it)"
                : "Recalled", COL_DIM);
}

// F1: jump to a value in the index field.
static void cmd_find() {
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

// Leave the program: back to BASIC, as after switching on.
static void quit() {
    // only unsaved changes need the file overlay (to offer saving them)
    if (table.is_open() && table.modified())
        if (!use_overlay(OVL_FILE) || !confirm_discard()) return;
    table.close();
    C::shutdown();
    // Reset the machine through a stub in low RAM: our code may sit above
    // $A000, where BASIC ROM reappears once it is banked back in.
    static const char stub[] = { 0xA9, 0x37, 0x85, 0x01, 0x6C, 0xFC, 0xFF };
    memcpy((void*)0x0334, stub, sizeof(stub));
    __asm { jmp $0334 }
}

// ---- Main --------------------------------------------------------------------

// Text through the KERNAL, on the C64's own screen
static void kernal_text(const char* s) {
    for (; *s; s++) {
        char c = *s;
        __asm {
            lda c
            jsr $ffd2
        }
    }
}

// Set up, open a table, then the loop: wait for a key, do it, show the result.
int main() {
    // BASIC ROM off: the RAM at $A000-$BFFF holds part of the pool
    mmap_set(MMAP_NO_BASIC);

    // overlays are first looked for on the drive the program was loaded from
    byte last = *(volatile byte*)0xBA;
    ovl_device = (last >= 8 && last < 31) ? last : 8;

    // The font comes from its own file: until then the C64's text screen shows
    // what goes on (the loader's messages go to the hidden bitmap)
    vic.color_border = vic.color_back = COL_BG;
    kernal_text("\x93\x05\x11" " C64 BASE " APP_VERSION "\r\r LOADING...\r");
    mmap_trampoline();
    if (!use_overlay(OVL_FONT)) {
        kernal_text("\r CBFONT IS MISSING - COPY ALL FILES\r");
        for (;;) ;
    }
    start_screen();
    browse_mode = false;
    for (byte f = 0; f < SPEC_FIELDS; f++) spec[f][0] = 0;

    bool ok = use_overlay(OVL_FILE) && startup_open();
    // (start_screen() set the clock to 0: on a fast drive keep it for 2 seconds)
    while (*(volatile byte*)0xA1 == 0 && *(volatile byte*)0xA2 < 120 && C::poll_key() == KEY_NONE) ;
    form_frame();
    if (ok) refresh();
    else  { title_bar(); help_bar(); }

    for (;;) {
        byte k = C::get_key();
        bool open = table.is_open();
        word t = total();
        bool down  = browse_mode ? (k == KEY_DOWN) : (k == KEY_DOWN || k == KEY_RIGHT);
        bool up    = browse_mode ? (k == KEY_UP)   : (k == KEY_UP || k == KEY_LEFT);

        if (k == '+' || down) {
            if (pos + 1 < t) pos++;
        } else if (k == '-' || up) {
            if (pos > 0) pos--;
        } else if (browse_mode && k == KEY_RIGHT) {
            // next page, same row (or the last record)
            if (pos - pos % BROWSE_N + BROWSE_N < t) {
                pos += BROWSE_N;
                if (pos >= t) pos = t - 1;
            }
        } else if (browse_mode && k == KEY_LEFT) {
            if (pos >= BROWSE_N) pos -= BROWSE_N;
        } else if (k == KEY_HOME) {
            pos = 0;
        } else if (k == KEY_CLR) {
            pos = t ? t - 1 : 0;
        } else if (k == KEY_ENTER) {
            if (open && t) {
                if (load_current()) edit_record();
                drawn_top = 0xFFFF;
            }
        } else if (k == KEY_F2) {
            if (open) {
                table.new_record();
                edit_record();
                drawn_top = 0xFFFF;
            }
        } else if (k == KEY_F4) {
            if (open) cmd_delete();
        } else if (k == KEY_F1) {
            if (open) cmd_find();
        } else if (k == KEY_F3) {
            browse_mode = !browse_mode;
            redraw_all();
            if (!browse_mode) message(last_msg, last_msg_fg);   // without "Page x of y"
        } else if (k == KEY_F5) {
            if (have_index) {
                word rec = total() ? rec_at(pos) : 0;
                use_index = !use_index;
                if (filtered && use_overlay(OVL_SEARCH)) run_search();   // re-sort the results
                pos = pos_of(rec);
                if (pos >= total()) pos = 0;
                drawn_top = 0xFFFF;
                message(use_index ? "Index order" : "Natural (record number) order", COL_DIM);
            } else {
                message("No index");
            }
        } else if (k == KEY_F6) {
            if (open && use_overlay(OVL_FILE)) cmd_save();
        } else if (k == KEY_F7) {
            if (open && use_overlay(OVL_SEARCH)) cmd_search();
        } else if (k == KEY_F8) {
            if (use_overlay(OVL_FILE)) cmd_menu();
            byte c = pend_cmd;
            pend_cmd = PEND_NONE;
            if (c == PEND_EXPORT) {               // X: in the search overlay
                if (use_overlay(OVL_SEARCH)) cmd_export();
            } else if (c == PEND_FORM) {          // F: the form designer
                if (use_overlay(OVL_FORM)) {
                    design_form();
                    help_bar();
                    browse_mode = false;
                    redraw_all();
                }
            } else if (c) {                       // N / M: needs the design overlay
                if (use_overlay(OVL_STRUCT) &&
                    (c == PEND_NEW ? design_new() : design_modify()) &&
                    use_overlay(OVL_FILE))
                    open_named(pend_name, pend_dev);
                redraw_all();
            }
        } else if (k == '.') {
            if (open && use_overlay(OVL_CMD)) dot_prompt();
            redraw_all();
        } else if (k == KEY_STOP) {
            if (filtered) {                       // leave the search first
                word rec = total() ? rec_at(pos) : 0;
                clear_search();
                pos = pos_of(rec);
                drawn_top = 0xFFFF;
                message("Search ended - showing all records", COL_DIM);
            } else {
                quit();
            }
        } else {
            continue;
        }
        refresh();
    }
    return 0;
}
