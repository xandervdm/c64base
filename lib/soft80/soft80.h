// soft80 - 80x25 text console for the C64 using a 320x200 hires bitmap.
//
// Reusable library for Oscar64 (C or C++). Characters are 4x8 pixels from a
// 256-glyph CP437 font, so plain ASCII / PC text (e.g. dBASE files) displays
// directly without PETSCII conversion.
//
// Colours come from the VIC screen matrix, which has one fg/bg pair per 8x8
// cell. One colour cell therefore covers TWO text columns (an even column and
// the odd column to its right). Start coloured areas on an even column and give
// them an even width to avoid "attribute clash".
//
// Memory used (all outside the normal Oscar64 program region if you end your
// main region at 0xcc00):
//   $CC00-$CFE7  screen matrix (colour attributes)   SOFT80_SCREEN
//   $E000-$FF3F  bitmap, in the RAM under the KERNAL  SOFT80_BITMAP
// The VIC is switched to bank 3 ($C000-$FFFF). Because the bitmap sits under
// the KERNAL ROM, the library briefly banks the ROM out while it draws, and
// installs Oscar64's IRQ/NMI trampoline (memmap.h) so interrupts stay safe.
// KERNAL calls (disk I/O, GETIN) keep working normally.
//
// Add  #pragma region(main, 0x0a00, 0xcc00, , , {code, data, bss, heap, stack})
// to the program that uses this library.

#ifndef SOFT80_H
#define SOFT80_H

#include <c64/types.h>

#ifndef SOFT80_SCREEN
#define SOFT80_SCREEN 0xCC00
#endif
#ifndef SOFT80_BITMAP
#define SOFT80_BITMAP 0xE000
#endif
// Define SOFT80_FONT_ADDR (e.g. 0xDC00, RAM under the I/O chips) to keep the
// 1 KB font there instead of in the program: the program then copies it in
// with Console::load_font() (from soft80_font.h, e.g. in an overlay) before
// printing anything. Define SOFT80_INIT_SECTION as well to put init() and
// load_font() in section soft80_icode, for such an overlay.
// See SOFT80_CUSTOM_BUILD below.

namespace Soft80 {

static const byte COLS = 80;
static const byte ROWS = 25;

// Parts of a box, for box_char()
enum { BOX_TL, BOX_TR, BOX_BL, BOX_BR, BOX_H, BOX_V };

// VIC-II colours
enum Color {
    BLACK = 0, WHITE = 1, RED = 2, CYAN = 3,
    PURPLE = 4, GREEN = 5, BLUE = 6, YELLOW = 7,
    ORANGE = 8, BROWN = 9, LIGHT_RED = 10, DARK_GREY = 11,
    GREY = 12, LIGHT_GREEN = 13, LIGHT_BLUE = 14, LIGHT_GREY = 15
};

// Keys returned by get_key()/poll_key(). Printable keys come back as ASCII
// (with the C64's letter case fixed: unshifted = lower case).
enum Key {
    KEY_NONE      = 0,
    KEY_STOP      = 3,     // RUN/STOP
    KEY_BACKSPACE = 8,     // INST/DEL
    KEY_ENTER     = 13,    // RETURN
    KEY_UP        = 0x80,
    KEY_DOWN      = 0x81,
    KEY_LEFT      = 0x82,
    KEY_RIGHT     = 0x83,
    KEY_HOME      = 0x84,
    KEY_CLR       = 0x85,  // SHIFT+HOME
    KEY_INSERT    = 0x86,  // SHIFT+INST/DEL
    KEY_SHIFT_ENTER = 0x87,
    KEY_F1 = 0x90, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8
};

class Console {
public:
    // Switch the VIC to the 80 column bitmap and clear it.
    static void init(byte fg = LIGHT_BLUE, byte bg = BLUE, byte border = BLUE);
    // Return to the normal C64 text screen.
    static void shutdown();
    // With SOFT80_FONT_ADDR: copy the font (1 KB, from soft80_font.h) into
    // place; null fills it with blanks.
    static void load_font(const char* src);

    // Clear the whole screen to the given colours (also becomes current colour).
    static void clear(byte fg, byte bg);
    // Colour used by clear_rect/scroll_up/putc for new cells.
    static void set_color(byte fg, byte bg);

    // ---- Direct placement (no cursor movement) ----
    static void put_at(byte col, byte row, char ch);
    static void print_at(byte col, byte row, const char* str);
    // Print at most 'width' chars and pad the rest of 'width' with spaces.
    static void print_field(byte col, byte row, const char* str, byte width);
    static void fill_at(byte col, byte row, byte count, char ch);
    static void clear_rect(byte col, byte row, byte w, byte h);

    // Invert the pixels of characters (used for the cursor / highlighting).
    static void invert_at(byte col, byte row, byte count = 1);

    // Set colour of the 8x8 cells covering columns [col .. col+count-1].
    static void set_attr(byte col, byte row, byte count, byte fg, byte bg);
    static void fill_attr(byte col, byte row, byte w, byte h, byte fg, byte bg);

    // CP437 box drawing (single or double line). A box one row high is a
    // horizontal line, one column wide a vertical one.
    static void draw_box(byte col, byte row, byte w, byte h, bool double_line = false);
    static void draw_hline(byte col, byte row, byte w, bool double_line = false);
    static char box_char(byte part, bool double_line);    // BOX_TL ... BOX_V

    // ---- TTY style output ----
    static void gotoxy(byte col, byte row);
    static byte wherex();
    static byte wherey();
    static void putc(char ch);
    static void puts(const char* str);
    static void scroll_up(byte top_row = 0, byte bottom_row = 24);

    // ---- Keyboard ----
    static byte poll_key();          // KEY_NONE if no key waiting
    static bool key_waiting() { return *(volatile byte*)0xC6 != 0; }   // a key was typed ahead
    static byte get_key();           // waits for a key

    // Single line editor at (col,row), 'width' chars wide on screen.
    // 'buf' holds the initial text and receives the result (max 'maxlen' chars
    // plus terminating 0). Returns the key that ended editing: KEY_ENTER,
    // KEY_STOP, KEY_UP, KEY_DOWN, or a function key.
    static byte input(byte col, byte row, byte width, char* buf, byte maxlen);
};

} // namespace Soft80

// (A program that sets options such as SOFT80_FONT_ADDR defines
// SOFT80_CUSTOM_BUILD and compiles soft80.cpp itself, from a file of its own
// that defines the same options first: Oscar64 compiles each source file
// with only its own #defines.)
#ifndef SOFT80_CUSTOM_BUILD
#pragma compile("soft80.cpp")
#endif

#endif
