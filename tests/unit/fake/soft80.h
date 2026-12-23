// soft80.h (fake) - an 80 column screen that is just text in memory, and a keyboard whose keys
// come from the test. The same functions as lib/soft80; the line editor input() is the real one
// (tests/run.py copies it from lib/soft80/soft80.cpp).
#ifndef SOFT80_H
#define SOFT80_H
#include <c64/types.h>
extern unsigned fs_colours;                   // a sum of all colours that were set (they aren't kept)
namespace Soft80 {
static const byte COLS = 80;
static const byte ROWS = 25;
enum { BOX_TL, BOX_TR, BOX_BL, BOX_BR, BOX_H, BOX_V };
enum Color { BLACK, WHITE, RED, CYAN, PURPLE, GREEN, BLUE, YELLOW, ORANGE, BROWN, LIGHT_RED, DARK_GREY,
             GREY, LIGHT_GREEN, LIGHT_BLUE, LIGHT_GREY };
enum Key {
    KEY_NONE = 0, KEY_STOP = 3, KEY_BACKSPACE = 8, KEY_ENTER = 13, KEY_UP = 0x80, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
    KEY_HOME, KEY_CLR, KEY_INSERT, KEY_SHIFT_ENTER, KEY_F1 = 0x90, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8
};
class Console {
public:
    static void init(byte fg = LIGHT_BLUE, byte bg = BLUE, byte border = BLUE) {}
    static void shutdown() {}
    static void load_font(const char* src) {}
    static void clear(byte fg, byte bg) {}
    static void set_color(byte fg, byte bg) {}
    static void put_at(byte col, byte row, char ch);
    static void print_at(byte col, byte row, const char* str);
    static void print_field(byte col, byte row, const char* str, byte width);
    static void fill_at(byte col, byte row, byte count, char ch);
    static void clear_rect(byte col, byte row, byte w, byte h);
    static void invert_at(byte col, byte row, byte count = 1) {}
    static void set_attr(byte col, byte row, byte count, byte fg, byte bg) { fs_colours += fg * 3 + bg; }
    static void fill_attr(byte col, byte row, byte w, byte h, byte fg, byte bg) { fs_colours += fg * 3 + bg; }
    static void draw_box(byte col, byte row, byte w, byte h, bool double_line = false);
    static void draw_hline(byte col, byte row, byte w, bool double_line = false);
    static char box_char(byte part, bool double_line);
    static void scroll_up(byte top_row = 0, byte bottom_row = 24);
    static byte poll_key();                   // nothing, or RUN/STOP: see fs_stop_at
    static bool key_waiting();                // see fs_ahead_at
    static byte get_key();                    // the next key of the test
    static byte main_key();                   // the same for the main loop: KEY_NONE at the end
    static byte input(byte col, byte row, byte width, char* buf, byte maxlen);
};
}
// ---- For the tests ----
extern char fs_screen[25][81];
extern const char* fs_keys;                   // what is still to be typed
extern unsigned fs_waits;
extern unsigned fs_stop_at;                   // RUN/STOP is pressed when the program looks this often (0: never)
extern unsigned fs_ahead_at;                  // the same for "is another key waiting?"
extern void (*fs_hook)(void);
extern void (*fs_main_hook)(void);                     // the program waited for a key that nobody typed
#pragma compile("fakescreen.cpp")
#endif
