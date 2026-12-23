// ovl_file.cpp - overlay CBFILE: opening tables, index, saving, packing, menu.
// Runs in the overlay slot; see the rules in app.h.
//
// In here: sharing out the memory (setup_memory), opening a table with its index and
// form (open_table), saving (do_save), the settings file (save_config), reading .FMT
// forms (load_form), the file picker (cmd_pick) and the F8 menu (cmd_menu). The dbf
// library's code for opening, saving and building indexes is in this overlay too.
//
// It is the biggest overlay and nearly full (tools/memory.py). Menu commands that would
// not fit are in other overlays: they are only noted here in pend_cmd, and the main
// loop in main.cpp carries them out.
#include "app.h"
#include <string.h>
#include <stdlib.h>
#include <c64/memmap.h>
#include <c64/kernalio.h>

#pragma data(ostamp1)
// (the first thing in the file, see load_overlay() in main.cpp)
__export const char ovl1_stamp[] = BUILD_STAMP;

#pragma code(ocode1)
#pragma data(odata1)
#pragma optimize(size, outline)

static void save_config();
static bool unsaved();

// Append to buf
__noinline static void cat(const char* t) { strcat(buf, t); }
__noinline static void cat_num(word n) { utoa(n, buf + strlen(buf), 10); }

// THE POOL is one piece of memory (POOL_BYTES, about 7 KB) that the index and the
// table's work buffer share. The index comes first, the work buffer gets the rest.
//
//   small table   the whole index is in RAM: one entry per record, plus room for
//                 added ones
//   big table     the index stays in its file ("paged"): a window of it, and room
//                 to note changed records, about as many as the work buffer can
//                 hold
//
// This tells which it is: a table is big if its index would leave less than 1 KB for
// the work buffer. That is at about 470 records.
static bool paged_for(word records) {
    return records + INDEX_SPARE > (word)((POOL_BYTES - 1024) / sizeof(Dbf::IndexEntry));
}

// How many entries of the pool the index gets.
static word index_entries_for(word records) {
    if (!paged_for(records)) return records + INDEX_SPARE;
    // k: notes for the index. Each changed record needs a change slot (its bytes and 2 more) and a
    // note (one entry), so the pool is divided by both together.
    word k = (word)((POOL_BYTES - DBF_INDEX_WINDOW * sizeof(Dbf::IndexEntry)) /
                    (table.hdr.record_bytes + 2 + sizeof(Dbf::IndexEntry)));
    if (k > 6 * DBF_INDEX_WINDOW) k = 6 * DBF_INDEX_WINDOW;
    return DBF_INDEX_WINDOW + k;
}

// Give what the index leaves to the table.
static void attach_rest() {
    // idx_bytes: what the index has
    unsigned idx_bytes = index.max_entries() * sizeof(Dbf::IndexEntry);
    table.attach_work_buffer(pool + idx_bytes, POOL_BYTES - idx_bytes);
}

// Share out the pool for the table that is open now.
void setup_memory() {
    word recs = table.record_count();
    index.set_storage((Dbf::IndexEntry*)pool, index_entries_for(recs), paged_for(recs));
    attach_rest();
}

// The index field after 'f' ('up': before); wraps round. Not memos, and not very wide
// number fields: the key has 10 characters, and of a number it takes the last 10, so
// big values in a wide field would lose their first digits and be in the wrong place.
// Up to 14 wide is accepted, because amounts are seldom as big as their field allows.
static byte next_index_field(byte f, bool up) {
    byte n = table.field_count();
    for (byte i = 0; i < n; i++) {
        if (up) f = f ? f - 1 : n - 1;
        else    f = f + 1 < n ? f + 1 : 0;
        const Dbf::FieldDesc& fd = table.field(f);
        if (fd.type != 'M' && (fd.type == 'C' || fd.length <= 14)) break;
    }
    return f;
}

// The index field when there is no index yet: the first text field with NAME in its
// name, else the first field that can be used.
byte pick_index_field() {
    for (byte f = 0; f < table.field_count(); f++) {
        const Dbf::FieldDesc& fd = table.field(f);
        if (fd.type == 'C' && strstr(fd.name, "NAME")) return f;
    }
    return next_index_field(table.field_count() - 1, false);
}

// The table's name with .64X, into idx_name.
static void make_index_name() {
    byte i = 0;
    while (dbf_name[i] && dbf_name[i] != '.' && i < 12) {
        idx_name[i] = dbf_name[i];
        i++;
    }
    idx_name[i] = 0;
    // same case as the table's name (matters on SD cards and host folders)
    // (PETSCII has capitals at $C1-$DA: names on an SD card can be in either case)
    byte last = (byte)dbf_name[strlen(dbf_name) - 1];
    strcat(idx_name, last >= 0xC1 && last <= 0xDA ? ".64\xD8" : ".64X");
}

// Build the index over field f and save it. 'quiet' keeps the message line. For a big
// table that takes minutes and is done in CBSTRUCT, which has the room for it: see
// big_index() there. The main loop calls it.
void build_index(byte f, bool quiet) {
    have_index = false;
    first_field = f;
    if (index.paged()) {
        pend_cmd = PEND_INDEX;
        return;
    }
    if (!quiet) message2("Building index on ", table.field(f).name, COL_DIM);
    // be, and later e, ie: how it went ("build error", "index error")
    Dbf::Error be = index.build_file(table, f, idx_name);
    // (it works even if it couldn't be written)
    have_index = be == Dbf::OK || index.count() == table.record_count();
    if (!have_index)
        message("No index: a record can't be read. Natural order only", COL_ERR);
    else if (be != Dbf::OK)
        message("Index built, but not saved (disk full or protected?)", COL_DIM);
    else if (!quiet) {
        char* shown = buf + 100;                 // (message2() makes its text in buf)
        name_to_ascii(shown, idx_name);
        message2("Index saved as ", shown, COL_DIM);
    }
}

// Index order jumps around the table file. A drive without the P command can
// only get there by reading from the start, so for a table not held in RAM
// begin in natural order there (F5 still switches).
static void start_order() {
    use_index = have_index && (table.cached() || table.fast_seek());
    if (have_index && !use_index)
        message("Natural order: index order (F5) is slow for big tables on this drive", COL_DIM);
}

// Open dbf_name on dbf_device: the table, its index (built if there is none or if it is
// out of date) and its form. False if the table can't be opened; the message says why.
bool open_table() {
    have_index = false;
    use_index = false;
    pend_cmd = PEND_NONE;
    pos = 0;
    drawn_top = 0xFFFF;
    clear_search();

    message("Opening...", COL_DIM);
    Dbf::Error e = table.open(dbf_name, dbf_device);
    if (e != Dbf::OK) {
        switch (e) {
        case Dbf::ERR_FORMAT:  message("Not a dBASE III file", COL_ERR); break;
        case Dbf::ERR_TOO_BIG: message("Record too long or too many fields", COL_ERR); break;
        default:               message2("Cannot open: ", table.last_status(), COL_ERR); break;
        }
        return false;
    }
    setup_memory();

    make_index_name();
    Dbf::Error ie = index.load(table, idx_name);
    if (ie == Dbf::OK) {
        have_index = true;
        message("Index loaded", COL_DIM);
    } else {
        // (a stale index still says which field was chosen)
        first_field = ie == Dbf::ERR_STALE ? index.field() : pick_index_field();
        // For a big table that takes minutes: only when it is asked for
        if (index.paged()) message("Not indexed yet - F5 puts it in order (that can take minutes)", COL_DIM);
        else build_index(first_field, false);
    }
    start_order();
    load_form();
    return true;
}

// Delete the index file ("scratch" is the drive's word for it).
static void scratch_index() {
    strcpy(buf, "S0:");
    cat(idx_name);
    table.dos_command(buf);
}

// Save all changes (optionally packing) to 'dev'. Returns true on success.
bool do_save(byte dev, bool pack) {
    // rec: where the user is, to go back there; fld: the field of the index
    word rec = total() ? rec_at(pos) : 0;
    byte fld = have_index ? index.field() : pick_index_field();
    bool same_drive = (dev == dbf_device);
    // A big (paged) index is kept and brought up to date afterwards (unless
    // packing, which renumbers the records). It is read from its file, so that
    // must stay until the table is saved. A small one: the saved table keeps
    // its date, so an old index would look valid: remove it first and write a
    // fresh one afterwards.
    bool paged = have_index && index.paged();
    bool merge = paged && same_drive && !pack;

    message(pack ? "Packing and saving..." : "Saving...", COL_DIM);
    index.release();
    // (too many changes to note: the index is built again after saving)
    if (merge && index.prepare_save(table) != Dbf::OK) merge = false;
    if (same_drive && !paged) scratch_index();

    Dbf::Error e = table.save(same_drive ? 0 : dev, pack);
    if (e != Dbf::OK) {
        message2("Save failed: ", table.last_status(), COL_ERR);
        if (!table.is_open()) {
            // only if the final rename failed; the data is in the temp file
            have_index = use_index = false;
        } else if (have_index && same_drive && !paged) {
            index.save(table, idx_name);         // put the index back
        }
        return false;
    }
    dbf_device = table.device();
    if (paged && !merge) scratch_index();        // (built again below)
    // Updated in place: record numbers are unchanged, so search results and
    // the index kept up to date while editing are still right.
    bool in_place = table.saved_in_place();
    // The memory is only split again (which reads the whole table) when the
    // room for more records is getting used up.
    word recs = table.record_count();
    // resize: the table has grown so much that the pool must be shared out in another way
    bool resize = paged_for(recs) != index.paged() ||
                  (!index.paged() && (index.max_entries() < recs + INDEX_SPARE / 4 ||
                                      (table.cached() && table.changes_left() < DBF_CACHE_SPARE)));
    if (!in_place) clear_search();
    bool was_ordered = use_index;

    // Three ways to get a good index file again: merge the changes into the old one, write the
    // one in memory, or build it anew. The first two are much quicker.
    if (have_index && !resize && (merge || (in_place && !index.paged()))) {
        if (merge) message("Saved - updating the index...", COL_DIM);
        if (index.save(table, idx_name) != Dbf::OK) build_index(fld, true);
    } else {
        if (resize) setup_memory();
        // (a big table without an index stays so, until F5)
        if (have_index || !index.paged()) build_index(fld, true);
    }
    use_index = have_index && was_ordered;
    if (pack) pos = 0;
    else      pos = pos_of(rec < table.record_count() ? rec : 0);
    drawn_top = 0xFFFF;

    save_config();                            // the table may now be on another drive

    strcpy(buf, pack ? "Packed and saved, " : "Saved, ");
    cat_num(table.record_count());
    cat(" records");
    if (in_place) cat(" (changes written in place)");
    message(buf, COL_DIM);
    return true;
}

// Prompt for the drive to save to (RETURN = current). Returns 0 if cancelled.
static byte ask_save_drive(const char* what) {
    C::clear_rect(0, ROW_MSG, 80, 1);
    C::set_attr(0, ROW_MSG, 80, COL_MSG, COL_BG);
    strcpy(buf, what);
    cat(" to drive:");
    C::print_at(1, ROW_MSG, buf);
    byte x = (byte)strlen(buf) + 2;
    if (x & 1) x++;
    C::set_attr(x, ROW_MSG, 4, COL_FIELD_FG, COL_EDIT_BG);
    C::print_at(x + 6, ROW_MSG, "RETURN = save, RUN/STOP = cancel");
    // d: the drive number as text
    char d[4];
    utoa(dbf_device, d, 10);
    if (C::input(x, ROW_MSG, 4, d, 2) != KEY_ENTER) {
        message("");
        return 0;
    }
    int dev = to_word(d);
    if (dev < 8 || dev > 30) {
        message("Drive must be 8 to 30", COL_ERR);
        return 0;
    }
    return (byte)dev;
}

// If there are unsaved changes, offer to save them. Returns false to cancel.
bool confirm_discard() {
    if (!table.is_open() || !table.modified()) return true;
    char a = ask("Save changes first? Y/N (RUN/STOP = cancel)");
    if (a == 0) { message(""); return false; }
    if (a == 'n') return true;
    return do_save(dbf_device, false);
}

// F6, and F8 S.
void cmd_save() {
    byte dev = ask_save_drive("Save");
    if (dev) do_save(dev, false);
    redraw_all();
}

// ---- Remembering the last table: C64BASE.CFG on the program's drive -------
// Two lines of text: "<drive>:<file name>", e.g. "8:CUSTOMER.DBF", and the
// date order. Read at start-up by CBFONT (see there).

// Logical file numbers: the KERNAL's names for open files. CLAUDE.md lists who uses
// which.
static const byte LFN_FILE = 6;          // directory / config file
static const byte LFN_CMD_OTHER = 13;    // command channel of another drive
// secondary addresses 2-4 belong to the dbf library (data, index, save)
static const byte SA_CFG = 5;

// Write C64BASE.CFG if the open table differs from what it says. Errors
// (e.g. a write protected disk) only mean the table isn't remembered.
static void save_config() {
    if (!table.is_open()) return;
    if (cfg_dev == dbf_device && strcmp(cfg_name, dbf_name) == 0 &&
        cfg_order == Dbf::date_order) return;
    byte dev = program_device();
    char cmd[24];
    strcpy(cmd, "S0:");
    strcat(cmd, CFG_NAME);
    if (dev == table.device()) {
        table.dos_command(cmd);
    } else {
        // nothing else is open on that drive, so its command channel may be closed again
        krnio_setnam("");
        if (!krnio_open(LFN_CMD_OTHER, dev, 15)) return;
        Dbf::serial_write(LFN_CMD_OTHER, cmd, (int)strlen(cmd));
        krnio_close(LFN_CMD_OTHER);
    }
    strcpy(cmd, "0:");
    strcat(cmd, CFG_NAME);
    strcat(cmd, ",S,W");
    krnio_setnam(cmd);
    if (!krnio_open(LFN_FILE, dev, SA_CFG)) return;
    char line[32];
    utoa(dbf_device, line, 10);
    strcat(line, ":");
    strcat(line, dbf_name);
    strcat(line, Dbf::date_order == Dbf::DATE_MDY ? "\rMDY\r" :
                 Dbf::date_order == Dbf::DATE_YMD ? "\rYMD\r" : "\rDMY\r");
    Dbf::serial_write(LFN_FILE, line, (int)strlen(line));
    krnio_close(LFN_FILE);
    cfg_dev = dbf_device;
    cfg_order = Dbf::date_order;
    strcpy(cfg_name, dbf_name);
}

// ---- Custom forms: reading the table's .FMT ----------------------------------
// (here because it is needed right after opening; CBFORM, the designer, writes them)
//
// The dBASE III format file subset that is understood, one command per line:
//   @ row,col SAY "text"                  (or 'text' or [text])
//   @ row,col GET field [PICTURE "@S20"]  (@S n: show n characters, scrolling)
//   @ row,col SAY "text" GET field        (the field follows the text)
//   @ row1,col1 TO row2,col2 [DOUBLE]     (a box; one row or column: a line)
// Anything else (comments, READ, CLEAR, SET, VALID, colours, expressions,
// other work areas) is skipped, so forms written on a PC still open. Rows
// 1-22 and columns 0-79 are used; the rest of the screen belongs to the app.

// The reader's state, in variables of its own because all the little functions below
// need it. Names start with f_ or f.
static char* const fl = buf;               // the current line
static byte fp_ = 0;                       // position in it
static byte* f_draw = nullptr;             // next free byte of the draw list
static bool f_full = false;

// Capital letter.
static char upc(char c) {
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

// Skip blanks.
static void f_skip() {
    while (fl[fp_] == ' ' || fl[fp_] == '\t') fp_++;
}

// A number, at most 255. False if there is none.
static bool f_num(byte& v) {
    f_skip();
    if (fl[fp_] < '0' || fl[fp_] > '9') return false;
    word n = 0;
    while (fl[fp_] >= '0' && fl[fp_] <= '9') n = n * 10 + (fl[fp_++] - '0');
    v = n > 255 ? 255 : (byte)n;
    return true;
}

// The next word, upper case, into w (max 10 characters)
static void f_word(char* w) {
    f_skip();
    byte n = 0;
    for (;;) {
        char c = upc(fl[fp_]);
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '>')) break;
        if (n < 10) w[n++] = c;
        fp_++;
    }
    w[n] = 0;
}

// Is there room for n more bytes in the draw list (and its end mark)?
static bool f_room(byte n) {
    if (f_draw + n + 1 > (byte*)FORM_DRAW_END) {
        f_full = true;
        return false;
    }
    return true;
}

// "row,col"
static bool f_coord(byte& row, byte& col) {
    if (!f_num(row)) return false;
    f_skip();
    if (fl[fp_] != ',') return false;
    fp_++;
    return f_num(col);
}

// Field number of a name, -1 if none
static int field_no(const char* name) {
    for (byte i = 0; i < table.field_count(); i++)
        if (!strcmp(table.field(i).name, name)) return i;
    return -1;
}

// The rest of a GET: PICTURE "@S20" (or FUNCTION "S20") shows the field
// narrower. Returns the width, 0 if not given; 'extra': there is more.
static byte get_options(bool& extra) {
    f_skip();
    char* s = fl + fp_;
    extra = *s != 0;
    for (; *s; s++) {
        if (upc(*s) != 'S' || s[1] < '0' || s[1] > '9') continue;
        if (s[-1] != '@' && s[-1] != '"' && s[-1] != '\'') continue;
        byte w = (byte)to_word(++s);
        while (*s >= '0' && *s <= '9') s++;
        extra = *s && s[1] != 0;           // (after the closing quote)
        return w;
    }
    return 0;
}

// Read the table's .FMT file, if it has one, into the form layout (FormSlot and draw
// list, see app.h). Goes through the file line by line and through each line command by
// command. 'kept' says whether all of a line was understood; if not, form_lossy is set,
// so that the designer can warn before it writes the file without that line.
void load_form() {
    char nm[17];
    form_name(nm);
    form_n = 0;
    form_lossy = false;
    f_draw = (byte*)FORM_DRAW;
    f_full = false;
    krnio_setnam(nm);
    if (!krnio_open(LFN_FILE, table.device(), LFN_FILE)) return;
    if (table.drive_status(nullptr, 0) != 0 || !krnio_chkin(LFN_FILE)) {
        krnio_close(LFN_FILE);
        return;
    }
    // slots: fields found so far; nboxes: boxes and lines
    bool eof = false;
    byte slots = 0, nboxes = 0;
    while (!eof) {
        // n: characters of it so far
        // one line (CR, LF or CR LF)
        byte n = 0;
        for (;;) {
            char c = krnio_chrin();
            eof = krnio_status() != 0;
            if (c == 13 || c == 10) { if (n) break; }
            else if (n < 250) fl[n++] = c;
            if (eof) break;
        }
        fl[n] = 0;
        fp_ = 0;
        char w[11];
        f_skip();
        if (fl[fp_] != '@') {
            // comments and READ don't matter, other commands would be lost
            // when the designer saves the form
            if (!fl[fp_] || fl[fp_] == '*') continue;
            f_word(w);
            if (strcmp(w, "READ")) form_lossy = true;
            continue;
        }
        fp_++;
        byte row, col;
        bool kept = false;                         // is all of the line understood?
        // One turn for each command: SAY and GET can follow each other after one "@ row,col"
        if (f_coord(row, col)) for (;;) {
            bool in_screen = row >= ROW_TOP && row <= ROW_BOTTOM && col < 80;
            f_word(w);
            if (!w[0]) {                           // the end of the line
                kept = kept && !fl[fp_];
                break;
            }
            kept = false;
            if (!strcmp(w, "SAY")) {
                f_skip();
                // q: the quote that must end the text
                char q = fl[fp_];
                if (q == '[') q = ']';
                else if (q != '"' && q != '\'') break;     // an expression
                byte start = ++fp_;
                while (fl[fp_] && fl[fp_] != q) fp_++;
                byte len = fp_ - start;
                if (fl[fp_]) fp_++;
                if (!in_screen) break;
                if (len > 80 - col) len = 80 - col;
                if (len) {
                    // h: the start of a record in the draw list, see app.h
                    byte h[4] = { FD_SAY, row, col, len };
                    if (!f_room(4 + len)) break;
                    ioram_put(f_draw, h, 4);
                    ioram_put(f_draw + 4, fl + start, len);
                    f_draw += 4 + len;
                }
                col += len + 1;                    // where a GET would follow
                kept = true;
            } else if (!strcmp(w, "GET")) {
                f_word(w);
                int f = field_no(w);               // (not: other work areas, variables)
                if (f < 0 || !in_screen) break;
                const Dbf::FieldDesc& fd = table.field((byte)f);
                bool extra;
                byte width = get_options(extra);
                if (!width) width = fd.type == 'D' ? 10 : fd.length;
                if (width > 80 - col) width = 80 - col;
                if (slots == FORM_MAX_SLOTS) { f_full = true; break; }
                FormSlot sl = { (byte)f, row, col, width };
                ioram_put((FormSlot*)FORM_SLOTS + slots, &sl, sizeof(sl));
                slots++;
                kept = !extra;
                break;
            } else if (!strcmp(w, "TO")) {
                byte r2, c2;
                if (!f_coord(r2, c2) || !in_screen) break;
                f_word(w);
                if (r2 > ROW_BOTTOM) r2 = ROW_BOTTOM;
                if (c2 > 79) c2 = 79;
                if (r2 < row || c2 < col || (r2 == row && c2 == col)) break;
                if (nboxes++ == FORM_MAX_BOXES || !f_room(6)) { f_full = true; break; }
                byte b[6] = { FD_BOX, row, col, r2, c2, (byte)(w[0] == 'D') };
                ioram_put(f_draw, b, 6);
                f_draw += 6;
                kept = true;
                break;
            } else {
                break;                             // CLEAR, COLOR ... : not shown
            }
        }
        if (!kept) form_lossy = true;
    }
    krnio_clrchn();
    krnio_close(LFN_FILE);
    byte end = FD_END;
    ioram_put(f_draw, &end, 1);
    form_n = slots;
    if (f_full) form_lossy = true;
    char shown[17];
    name_to_ascii(shown, nm);
    if (!slots) message2("No fields on the form ", shown, COL_ERR);
    else if (f_full) message2("Form too big - shown in part: ", shown, COL_ERR);
}

// ---- File picker -----------------------------------------------------------------

struct DirEntry {
    char name[17];       // as stored on the disk (PETSCII), 0-terminated
    word blocks;
};

// (in CBCMD's buffers at $0400: the dot prompt starts afresh after picking)
static DirEntry* const dir_list = (DirEntry*)CMD_BUFFERS;
// (53 files)
static const byte MAX_DIR = 1024 / sizeof(DirEntry);

// Does the name end in .DBF, in capitals or not?
static bool is_dbf_name(const char* s) {
    byte n = (byte)strlen(s);
    if (n < 5) return false;
    // x: the last four characters
    const char* x = s + n - 4;
    // ".DBF" in upper case, or shifted (lower case on screen)
    return x[0] == '.' && (x[1] & 0x7F) == 'D' && (x[2] & 0x7F) == 'B' && (x[3] & 0x7F) == 'F';
}

// Read the directory of 'dev' into dir_list. Returns the number of .DBF files found, or
// -1 if the drive doesn't answer.
//
// A Commodore drive gives its directory as if it were a BASIC program: opening "$" and
// reading gives lines, each with a link (2 bytes), a line number (2 bytes, here the
// size in blocks), a text and a 0. The first line has the disk's name, the last one
// says BLOCKS FREE and has no name in quotes.
static int read_dir(byte dev, char* disk_name, word& blocks_free, bool& more) {
    disk_name[0] = 0;
    blocks_free = 0;
    more = false;
    krnio_setnam("$");
    if (!krnio_open(LFN_FILE, dev, 0)) return -1;
    if (!krnio_chkin(LFN_FILE)) { krnio_close(LFN_FILE); return -1; }

    // count: .DBF files found; header: the first line, with the disk's name, is still to come
    int count = 0;
    // ($90 is the KERNAL's status byte: bit 6 = end of the file, bit 7 = no such drive)
    krnio_chrin(); krnio_chrin();                       // load address
    if (*(volatile byte*)0x90 & 0x83) {                  // no device / timeout
        krnio_clrchn();
        krnio_close(LFN_FILE);
        return -1;
    }
    bool header = true;
    for (;;) {
        byte l1 = krnio_chrin(), l2 = krnio_chrin();     // line link
        if ((*(volatile byte*)0x90 & 0x40) || (l1 == 0 && l2 == 0)) break;
        word blocks = krnio_chrin();
        blocks |= (word)krnio_chrin() << 8;
        char line[40];
        byte n = 0;
        for (;;) {
            char c = krnio_chrin();
            if (c == 0 || (*(volatile byte*)0x90 & 0x40)) break;
            if (n < sizeof(line) - 1) line[n++] = c;
        }
        line[n] = 0;
        // q1, q2: the quotes around the name
        char* q1 = strchr(line, '"');
        char* q2 = q1 ? strchr(q1 + 1, '"') : nullptr;
        if (!q1 || !q2) {                                // "BLOCKS FREE."
            blocks_free = blocks;
            continue;
        }
        *q2 = 0;
        if (header) {
            strncpy(disk_name, q1 + 1, 16);
            disk_name[16] = 0;
            header = false;
            continue;
        }
        if (!is_dbf_name(q1 + 1)) continue;
        if (count == MAX_DIR) { more = true; continue; }
        DirEntry e;
        strncpy(e.name, q1 + 1, 16);
        e.name[16] = 0;
        e.blocks = blocks;
        dir_list[(byte)count++] = e;
    }
    krnio_clrchn();
    krnio_close(LFN_FILE);
    return count;
}

static const byte PICK_ROW = ROW_TOP + 3;   // first list row
static const byte PICK_N   = 17;            // list rows on screen

// One row of the list: file number top + i, or nothing.
static void pick_row(byte i, int count, byte top, byte sel) {
    byte row = PICK_ROW + i;
    // idx: number of the file; it can be past the end of the list
    word idx = top + i;
    C::set_attr(4, row, 72, idx == sel && idx < (word)count ? COL_SEL_FG : COL_FG,
                idx == sel && idx < (word)count ? COL_SEL_BG : COL_BG);
    if (idx >= (word)count) {
        C::fill_at(4, row, 72, ' ');
        return;
    }
    const DirEntry& e = dir_list[(byte)idx];
    char line[40];
    name_to_ascii(line, e.name);
    C::print_field(6, row, line, 18);
    utoa(e.blocks, line, 10);
    strcat(line, e.blocks == 1 ? " block" : " blocks");
    C::print_field(26, row, line, 50);
}

// Type a file name (with optional "drive:"). Returns false if cancelled.
static bool type_name(char* name, byte& dev) {
    C::clear_rect(0, ROW_MSG, 80, 1);
    C::set_attr(0, ROW_MSG, 80, COL_MSG, COL_BG);
    C::print_at(1, ROW_MSG, "File name:");
    C::set_attr(12, ROW_MSG, 20, COL_FIELD_FG, COL_EDIT_BG);
    C::print_at(34, ROW_MSG, "e.g. games.dbf or 9:games.dbf");
    char in[20];
    name_to_ascii(in, name);
    if (C::input(12, ROW_MSG, 20, in, 19) != KEY_ENTER || !in[0]) return false;
    // in: what was typed; nm: the name in it, after "9:" if that is there
    char* nm = in;
    char* colon = strchr(in, ':');
    if (colon && colon - in <= 2 && colon != in) {
        *colon = 0;
        int d = to_word(in);
        if (d >= 8 && d <= 30) dev = (byte)d;
        nm = colon + 1;
    }
    name_to_petscii(nm);
    strncpy(name, nm, 16);
    name[16] = 0;
    return name[0] != 0;
}

// Open 'name' on 'dev'; on failure go back to the previous table (if any).
bool open_named(const char* name, byte dev) {
    // old, old_dev, had: the table that is open now, to go back to
    char old[17];
    byte old_dev = dbf_device;
    bool had = table.is_open();
    for (byte f = 0; f < SPEC_FIELDS; f++) spec[f][0] = 0;   // the search was for the old fields
    strcpy(old, dbf_name);
    strcpy(dbf_name, name);
    dbf_device = dev;
    if (open_table()) {
        save_config();
        return true;
    }
    // (opening the old table again shows messages of its own, so the reason is kept)
    char err[80];
    byte fg = last_msg_fg;
    strcpy(err, last_msg);
    strcpy(dbf_name, old);
    dbf_device = old_dev;
    if (had) open_table();
    message(err, fg);
    return false;
}

// Show the .DBF files of a drive and open the chosen one. Returns true if a
// table was opened.
static bool cmd_pick() {
    if (!confirm_discard()) return false;
    byte dev = dbf_device;
    bool opened = false;
    bool was_browse = browse_mode;
    browse_mode = false;                    // no "Page x of y" on the status row here
    for (;;) {
        // ---- read and show the directory of 'dev'
        C::clear_rect(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1);
        C::fill_attr(0, ROW_TOP, 80, ROW_BOTTOM - ROW_TOP + 1, COL_FG, COL_BG);
        C::set_attr(0, ROW_TOP, 80, COL_DIM, COL_BG);
        C::set_attr(0, ROW_BOTTOM, 80, COL_DIM, COL_BG);
        C::draw_box(2, ROW_TOP, 76, ROW_BOTTOM - ROW_TOP + 1, true);
        C::set_attr(0, ROW_HELP, 80, COL_BAR_FG, COL_BAR_BG);
        C::print_field(0, ROW_HELP,
            " \x18\x19-Choose   RETURN-Open   D-Next drive   T-Type a name   RUN/STOP-Cancel", 80);
        strcpy(buf, "Reading the directory of drive ");
        cat_num(dev);
        cat("...");
        message(buf, COL_DIM);

        // disk: its name; free: blocks free; more: not all files fitted in the list
        char disk[17];
        word free;
        bool more;
        int count = read_dir(dev, disk, free, more);
        int shown = count < 0 ? 0 : count;

        strcpy(buf, " Open a table - drive ");
        cat_num(dev);
        if (count >= 0) {
            char dn[20];
            name_to_ascii(dn, disk);
            cat(": ");
            cat(dn);
            cat("  (");
            cat_num(free);
            cat(" blocks free) ");
        } else {
            cat(" ");
        }
        C::set_attr(4, ROW_TOP, 72, YELLOW, COL_BG);
        C::print_at(5, ROW_TOP, buf);
        C::set_attr(4, ROW_TOP + 1, 72, COL_DIM, COL_BG);
        C::print_at(6, ROW_TOP + 1, "Name");
        C::print_at(26, ROW_TOP + 1, "Size");

        if (count < 0)       message("No drive answers - D for the next one", COL_ERR);
        else if (count == 0) message("No .DBF files here - D next drive, T type a name", COL_MSG);
        else if (more)       message("Only the first files are listed", COL_MSG);
        else                 message("", COL_DIM);

        // ---- choose
        // top: the file in the first row; sel: the highlighted one
        byte top = 0, sel = 0;
        for (byte i = 0; i < PICK_N; i++) pick_row(i, shown, top, sel);
        bool reread = false;
        while (!reread) {
            byte k = C::get_key();
            byte old_sel = sel, old_top = top;
            if (k == KEY_DOWN && count > 0 && sel + 1 < count) sel++;
            else if (k == KEY_UP && sel > 0) sel--;
            else if (k == KEY_HOME) sel = 0;
            else if (k == KEY_CLR && count > 0) sel = (byte)(count - 1);
            else if (k == 'd' || k == 'D') {
                dev = dev >= 11 ? 8 : dev + 1;
                reread = true;
                continue;
            } else if (k == 't' || k == 'T') {
                char name[17];
                byte d = dev;
                strcpy(name, dbf_name);
                if (type_name(name, d)) {
                    opened = open_named(name, d);
                    if (opened || table.is_open()) goto done;
                }
                reread = true;
                continue;
            } else if (k == KEY_ENTER && count > 0) {
                opened = open_named(dir_list[sel].name, dev);
                if (opened || table.is_open()) goto done;
                reread = true;
                continue;
            } else if (k == KEY_STOP) {
                if (table.is_open()) { message(""); goto done; }
                continue;     // nothing to go back to
            } else {
                continue;
            }
            if (sel < top) top = sel;
            if (sel >= top + PICK_N) top = sel - PICK_N + 1;
            if (top != old_top) {
                for (byte i = 0; i < PICK_N; i++) pick_row(i, shown, top, sel);
            } else {
                pick_row(old_sel - top, shown, top, sel);
                pick_row(sel - top, shown, top, sel);
            }
        }
    }
done:
    browse_mode = was_browse;
    help_bar();
    redraw_all();
    return opened;
}

// At startup: the table from C64BASE.CFG, else the default one, else the picker.
bool startup_open() {
    if (cfg_dev) {
        strcpy(dbf_name, cfg_name);
        dbf_device = cfg_dev;
        if (open_table()) return true;
        strcpy(dbf_name, "CUSTOMER.DBF");       // remembered table is gone
        dbf_device = DEVICE;
    }
    if (open_table()) {
        save_config();
        return true;
    }
    return cmd_pick();
}

// Unsaved changes would get into the index file, but not into the table
static bool unsaved() {
    if (!table.modified()) return false;
    message("Save the changes first (F6)", COL_ERR);
    return true;
}

// F8 I: choose the field that index order (F5) and Find (F1) use
static void cmd_index() {
    if (unsaved()) return;
    byte f = have_index ? index.field() : pick_index_field();
    for (;;) {
        strcpy(buf, "Index on: ");
        cat(table.field(f).name);
        cat("   (cursor keys choose, RETURN builds the index)");
        message(buf);
        byte k = C::get_key();
        if (k == KEY_STOP) { message(""); return; }
        if (k == KEY_ENTER) break;
        if (k == KEY_DOWN || k == KEY_RIGHT) f = next_index_field(f, false);
        else if (k == KEY_UP || k == KEY_LEFT) f = next_index_field(f, true);
    }
    word rec = total() ? rec_at(pos) : 0;
    clear_search();
    build_index(f, false);
    start_order();
    pos = pos_of(rec);
    drawn_top = 0xFFFF;
}

// F8 P: save without the records marked as deleted.
static void cmd_pack() {
    char a = ask("Pack: permanently remove records marked as deleted and save? Y/N");
    if (a != 'y') {
        message("");
        return;
    }
    do_save(dbf_device, true);
    redraw_all();
}

// F8: show the choices and wait for a letter.
void cmd_menu() {
    // (message() leaves room for the page number in list view, and this text needs all of it)
    // the whole line, also in list view (where "Page x of y" uses its end)
    bool list = browse_mode;
    browse_mode = false;
    message("O Open  N New  M Fields  F Form  I Index  P Pack  S Save to  X CSV  D Dates");
    browse_mode = list;
    for (;;) {
        byte k = C::get_key();
        if (k >= 'a' && k <= 'z') k -= 'a' - 'A';
        if (k == 'O') { cmd_pick(); return; }
        if (k == 'N') {
            if (confirm_discard()) pend_cmd = PEND_NEW;
            return;
        }
        if (k == 'D') {
            Dbf::date_order = Dbf::date_order == Dbf::DATE_DMY ? Dbf::DATE_MDY :
                              Dbf::date_order == Dbf::DATE_MDY ? Dbf::DATE_YMD : Dbf::DATE_DMY;
            save_config();
            redraw_all();
            message2("Dates are now shown and typed as ", Dbf::date_pattern(), COL_DIM);
            return;
        }
        if (k == KEY_STOP) { message(""); return; }
        // the others need a table
        if (!table.is_open()) continue;
        if (k == 'M') { if (!unsaved()) pend_cmd = PEND_MODIFY; return; }
        if (k == 'X') { pend_cmd = PEND_EXPORT; return; }
        if (k == 'F') { pend_cmd = PEND_FORM; return; }
        if (k == 'I') { cmd_index(); return; }
        if (k == 'P') { cmd_pack(); return; }
        if (k == 'S') { cmd_save(); return; }
    }
}

#define FIND_NAME find_in_file
#include "find.h"
