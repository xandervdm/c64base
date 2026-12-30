// START HERE if you are new to the source: this file shows how the program is divided,
// where everything is in memory, and what the parts share. docs/ARCHITECTURE.md tells
// the same story at more length.
// app.h - shared declarations for C64 BASE (resident part + overlays).
//
// Memory map
//   $0400-$07FF  CBCMD's buffers, or the file picker's list (the C64 text
//                screen, unused by the 80 columns)
//   $0801-$087F  startup
//   $0880-$68FF  resident program (code, data, bss, stack)
//   $6900-$ABFF  overlay slot: one overlay at a time is loaded here from disk
//   $AC00-$CBFF  big buffers (search spec + pool shared by index and table work buffer)
//   $CC00-$CFFF  Soft80 colour matrix
//   $D000-$D7FF  RAM under the I/O chips: search result list
//   $D800-$DBFF  RAM under the I/O chips: the table's form layout (from its .FMT)
//   $DC00-$DFFF  RAM under the I/O chips: Soft80 font (from the CBFONT file)
//   $E000-$FF3F  Soft80 bitmap (RAM under the KERNAL)
//
// Overlays: code placed in an overlay section is written by the linker to its
// own file (e.g. CBFILE) and loaded into the overlay slot on demand with
// use_overlay(). Rules:
//   * only resident code may call use_overlay();
//   * overlay code may call resident code, but never code of another overlay;
//   * pointers to overlay data (e.g. string constants) must not be kept
//     after the overlay may have been replaced.

#ifndef APP_H
#define APP_H

// The font is kept under the I/O chips. The library is compiled by
// soft80_build.cpp with the same options (keep them in step).
#define SOFT80_CUSTOM_BUILD
#define SOFT80_FONT_ADDR 0xDC00
#include <soft80/soft80.h>
#pragma compile("soft80_build.cpp")
#include <dbf/dbf.h>

// REGIONS AND SECTIONS (Oscar64). A "section" is a named pile of code or data; a
// "region" is a piece of memory that sections are put into. The #pragma code(name) and
// #pragma data(name) lines in the .cpp files choose the pile for what follows. This
// region is the part of the program that is always in memory. There is no heap: nothing
// is allocated while the program runs.
// WHY THESE ADDRESSES. BASIC is switched off, so RAM goes on from $0801 to $CFFF without a break.
// The program that is always there takes the first part, overlays the middle, and tables what is
// left. Making one part bigger makes another smaller; the numbers here are the result of moving
// the borders until everything fitted.
#pragma region(main, 0x0880, 0x6900, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
// The stack is for local variables of functions that call themselves, and for saved registers.
// Other locals get a fixed place ("static stack"), which is faster on a 6502: it has no quick way
// to reach something at an offset from a stack pointer.
#pragma stacksize(656)

// All overlays are made to run at the same address, so only one can be in memory.
// "overlay(cbfile, 1)" gives the file name CBFILE and the bank number 1 (just a label;
// there are no real memory banks). Each has a section for its stamp, which must come
// first, one for code and one for constant data.
// (name of the .prg file, bank number; region: from, to, flags, bank, the sections in it)
// Overlay 1: file handling (open, index build/load/save, save, pack, menu)
#pragma overlay(cbfile, 1)
#pragma section(ostamp1, 0)
#pragma section(ocode1, 0)
#pragma section(odata1, 0)
#pragma region(ovl1, 0x6900, 0xac00, , 1, {ostamp1, ocode1, odata1, dbf_fcode, dbf_fdata})

// Overlay 2: search (Q&A style retrieve spec)
#pragma overlay(cbsearch, 2)
#pragma section(ostamp2, 0)
#pragma section(ocode2, 0)
#pragma section(odata2, 0)
#pragma region(ovl2, 0x6900, 0xa400, , 2, {ostamp2, ocode2, odata2})
// $A400-$ABFF: CBSEARCH's list of matches (not in its file)
#define SEARCH_BUFFERS 0xa400

// Overlay 3: table design (new table, modify structure)
#pragma overlay(cbstruct, 3)
#pragma section(ostamp3, 0)
#pragma section(ocode3, 0)
#pragma section(odata3, 0)
#pragma region(ovl3, 0x6900, 0xa580, , 3, {ostamp3, ocode3, odata3, dbf_scode, dbf_sdata})
// $A580-$ABFF: CBSTRUCT's field list and record buffer (not in its file)
#define STRUCT_BUFFERS 0xa580

// Overlay 4: dBASE style command prompt (LIST, REPLACE ...)
#pragma overlay(cbcmd, 4)
#pragma section(ostamp4, 0)
#pragma section(ocode4, 0)
#pragma section(odata4, 0)
#pragma region(ovl4, 0x6900, 0xa740, , 4, {ostamp4, ocode4, odata4})
// $A740-$ABFF: CBCMD's own stack: expressions inside each other need much more than the
// rest of the program
#define CMD_STACK_TOP 0xac00
// CBCMD's buffers (command line, history, value stack ...): $0400-$07FF, the
// C64's text screen, which the 80 column display leaves unused. The file
// picker (CBFILE) uses the same memory for its list.
#define CMD_BUFFERS 0x0400

// Overlay 5: the font, copied under the I/O chips at start-up
#pragma overlay(cbfont, 5)
#pragma section(ostamp5, 0)
#pragma section(ocode5, 0)
#pragma section(odata5, 0)
#pragma section(soft80_icode, 0)
#pragma region(ovl5, 0x6900, 0xac00, , 5, {ostamp5, ocode5, odata5, soft80_icode})

// Overlay 6: the form designer
#pragma overlay(cbform, 6)
#pragma section(ostamp6, 0)
#pragma section(ocode6, 0)
#pragma section(odata6, 0)
#pragma region(ovl6, 0x6900, 0xa400, , 6, {ostamp6, ocode6, odata6})
// $A400-$ABFF: CBFORM's design (not in its file)
#define FORM_BUFFERS 0xa400

// (The preprocessor can't read them from the #pragma lines.)
// These must agree with the regions above.
#define OVL_START   0x6900
#define OVL_END     0xac00
#define OVL_FILE    1
#define OVL_SEARCH  2
#define OVL_STRUCT  3
#define OVL_CMD     4
#define OVL_FONT    5
#define OVL_FORM    6

// (the dbf library's rarely used sections go into overlays: dbf_fcode/dbf_fdata
// into 1, dbf_scode/dbf_sdata into 3)

// Big buffers: not part of the program file
#pragma section(buffers, 0, , , bss)
#pragma region(buffers, 0xac00, 0xcc00, , , {buffers})

// Every overlay starts with this stamp; a stale overlay file from an older
// build is detected and refused instead of crashing.
// (__DATE__ and __TIME__ are the moment of compiling. All parts are compiled in one go, so they
// get the same.)
#define BUILD_STAMP "C64BASE " __DATE__ " " __TIME__

// Shown on the start screen and at the dot prompt
#define APP_VERSION "0.9.1"

using namespace Soft80;
// C::print_at(...) is shorter to write than Console::print_at(...).
typedef Console C;

// ---- Configuration -----------------------------------------------------

// the drive for the very first start
static const byte     DEVICE      = 8;
static const word     INDEX_SPARE = 64;     // room for added records in a RAM index before the next save
// The pool is shared by the index (as many entries as the table needs) and the
// table work buffer (the whole table if it fits, otherwise changed records).
#ifndef POOL_BYTES_OVERRIDE
// (8 KB at $AC00, less the search conditions: 19 fields of 40 characters and a 0)
static const unsigned POOL_BYTES  = 0x2000 - 19 * 41;
#else
static const unsigned POOL_BYTES  = POOL_BYTES_OVERRIDE;
#endif
static const word     MAX_RESULTS = 1024;   // in RAM under I/O ($D000-$D7FF), 2 bytes each
static const byte     SPEC_FIELDS = 19;     // fields shown on the automatic form

// A custom form, read from the table's .FMT file into the RAM under the I/O chips (see
// load_form() in ovl_file.cpp). It has two parts: a FormSlot for each field to show and
// edit, in that order (field number, place, width on screen); and the "draw list",
// everything else on the form as a row of small records, ending with FD_END:
//
//   FD_SAY row col len text...     a text
//   FD_BOX r1 c1 r2 c2 double      a box; r1 = r2 or c1 = c2: a line
struct FormSlot { byte field, row, col, width; };
static const byte     FORM_MAX_SLOTS = 32;
#define FORM_SLOTS    0xD800                // FormSlot[FORM_MAX_SLOTS]
#define FORM_DRAW     0xD880                // draw list, up to $DBFF:
#define FORM_DRAW_END 0xDC00
static const byte     FORM_MAX_BOXES = 32;
enum { FD_END = 0, FD_SAY = 1, FD_BOX = 2 };  // SAY: row col len text; BOX: r1 c1 r2 c2 double (r1 = r2 or c1 = c2: a line)
static const byte     SPEC_LEN    = 40;     // longest search condition per field

// Which colour is used for what. The names say what is shown, so the look can be
// changed here in one place.
// FG is the ink, BG the paper. BAR: title and key lines. DIM: frames and quiet messages.
// FIELD: a field on the form, EDIT: the one being typed in. SEL: the highlighted row of the
// list. MSG and ERR: messages. SPEC: the bars while a search is on.
static const byte COL_FG       = WHITE;
static const byte COL_BG       = BLUE;
static const byte COL_DIM      = LIGHT_BLUE;
static const byte COL_BAR_FG   = BLACK;
static const byte COL_BAR_BG   = LIGHT_BLUE;
static const byte COL_FIELD_FG = BLACK;
static const byte COL_FIELD_BG = LIGHT_GREY;
static const byte COL_EDIT_BG  = WHITE;
static const byte COL_SEL_FG   = BLACK;
static const byte COL_SEL_BG   = CYAN;
static const byte COL_MSG      = YELLOW;
static const byte COL_ERR      = LIGHT_RED;
static const byte COL_SPEC_BG  = LIGHT_GREEN;

// Screen lines. The work area between title and message line is redrawn when the view
// changes; line 23 is for messages and questions, line 24 for the keys.
static const byte ROW_TITLE  = 0;
static const byte ROW_TOP    = 1;   // frame top
static const byte ROW_BOTTOM = 22;  // frame bottom
static const byte ROW_MSG    = 23;
static const byte ROW_HELP   = 24;
static const byte FORM_COL   = 16;  // where field values start (even column)

// ---- Shared state (resident) ---------------------------------------------

// The program works on one table at a time, so it and its state are plain global
// variables. They are defined in main.cpp.
extern Dbf::Table table;
extern Dbf::Index index;
// Names as the drive knows them (PETSCII), and the table's drive number.
extern char       dbf_name[17];
extern char       idx_name[17];
extern byte       dbf_device;
// have_index: there is a usable index. use_index: records are shown in its order (F5).
extern bool       have_index;
extern bool       use_index;
// List view (true) or form view (F3).
extern bool       browse_mode;
extern byte       form_n;         // fields on a custom form (.FMT), 0 = automatic layout
extern bool       form_lossy;     // its .FMT has lines the designer can't keep
// Where the user is: a position in the order that is shown now, not a record number.
// rec_at(pos) gives the record.
extern word       pos;
// The first position of the page of the list that is on the screen; 0xFFFF: draw it again.
extern word       drawn_top;
// A buffer for making up texts, used by everybody. Its contents don't survive a call to
// a function that shows something.
extern char       buf[256];
extern char       spec[SPEC_FIELDS][SPEC_LEN + 1];   // search conditions
extern bool       filtered;                           // a search is active
extern word       result_count;
// Shared by the index and the table's work buffer, see setup_memory() in ovl_file.cpp.
extern char       pool[];
// What is on the message line, to be able to show it again.
extern char       last_msg[80];
extern byte       last_msg_fg;
// A command chosen in one overlay that needs another (overlays can't call each
// other): set by CBFILE's menu, carried out by the resident main loop.
enum { PEND_NONE, PEND_NEW, PEND_MODIFY, PEND_EXPORT, PEND_FORM, PEND_INDEX };
extern byte       pend_cmd;
extern char       pend_name[17];  // table to open after CBSTRUCT made/changed it
extern byte       pend_dev;
extern char       cfg_name[17];   // table remembered in C64BASE.CFG (as last read/written)
extern byte       cfg_dev;
extern byte       cfg_order;      // date order in C64BASE.CFG
#define CFG_NAME  "C64BASE.CFG"

// ---- Resident helpers --------------------------------------------------------

// Order and position. The records can be shown in three orders: as found by a search,
// by the index, or by record number. These three hide the difference: how many records
// there are now, which record is at position p, and at which position a record is.
word total();
word rec_at(word p);
word pos_of(word rec);
// The message line: one text, or two joined together.
void message(const char* text, byte fg = COL_MSG);
void message2(const char* a, const char* b, byte fg = COL_MSG);
char ask(const char* question);
void help_bar(byte mode = 0);           // 0 normal, 1 editing, 2 search spec
void title_bar();
// The automatic form: how many fields it shows, and how wide field f is there.
byte form_rows();
byte form_width(byte f);
// Draw the form without values; draw the frame of the current view.
void form_frame();
void redraw_all();
byte pick_index_field();
// Make sure that overlay 'id' is in memory; loads it if needed. False if it can't be
// found (the user has been told): then don't call it.
bool use_overlay(byte id);
byte program_device();                  // drive the overlays were loaded from
// File names are PETSCII as the drive has them. Shown like a C64 in lower case
// mode: unshifted letters as a-z, shifted letters as A-Z (so names on SD cards
// and host folders appear as they do there). to_petscii() does the reverse.
void name_to_ascii(char* dst, const char* src);
void name_to_petscii(char* s);
// Leading decimal digits (after blanks) as a number; 0 if none
word to_word(const char* s);
// The table's form file name (like the index's: same name, .FMT, same case)
void form_name(char* out);

// Search results (stored in the RAM under the I/O area)
// Record number of match i, and noting it.
word result_get(word i);
// copy from / to the RAM under the I/O chips
void ioram_get(void* dst, const void* src, byte n);
void ioram_put(void* dst, const void* src, byte n);
void result_set(word i, word rec);
void clear_search();

// ---- Overlay entry points ----------------------------------------------------
// These functions may only be called after use_overlay() with their overlay's number.
// The tool tools/checkcalls.py checks for others.
// CBFILE
bool startup_open();                    // last table (C64BASE.CFG), else default, else picker
bool open_table();
void setup_memory();
extern byte first_field;    // the field the index is, or will be, built over
void big_index();
void find_in_file();          // F1, see find.h
void find_in_search();
// Before leaving a table: offers to save changes. False: the user doesn't want to
// leave.
bool confirm_discard();
bool do_save(byte dev, bool pack);
void build_index(byte f, bool quiet);
void cmd_save();
void cmd_menu();
void load_form();                       // the table's .FMT (if any) into the form layout
bool open_named(const char* name, byte dev);   // open, or go back to the previous table
// CBCMD
void dot_prompt();
// CBSTRUCT
bool design_new();                      // true: pend_name/pend_dev should be opened
bool design_modify();
// CBSEARCH
void cmd_search();
void run_search();
void cmd_export();                      // F8 X: CSV file
// CBFONT
void start_screen();                    // font, title screen, C64BASE.CFG
// CBFORM
void design_form();

#endif
