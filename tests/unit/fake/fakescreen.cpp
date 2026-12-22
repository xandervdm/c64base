// fakescreen.cpp - see soft80.h in this folder.
#include "soft80.h"
#include <string.h>
char fs_screen[25][81];
const char* fs_keys = "";
unsigned fs_waits;
void (*fs_main_hook)(void);                        // called before every key of the main loop
void (*fs_hook)(void);                             // called before every other key
namespace Soft80 {
void Console::put_at(byte col, byte row, char ch) { if (col < 80 && row < 25) fs_screen[row][col] = ch; }
void Console::print_at(byte col, byte row, const char* s) { while (*s && col < 80) put_at(col++, row, *s++); }
void Console::print_field(byte col, byte row, const char* s, byte w) {
    while (w-- && col < 80) { put_at(col++, row, *s ? *s : ' '); if (*s) s++; }
}
void Console::fill_at(byte col, byte row, byte n, char ch) { while (n-- && col < 80) put_at(col++, row, ch); }
void Console::clear_rect(byte col, byte row, byte w, byte h) { for (; h; h--) fill_at(col, row++, w, ' '); }
static const char parts[13] = "+++++|######";         // single and double lines
char Console::box_char(byte p, bool d) { return d ? '#' : p == BOX_H ? '-' : p == BOX_V ? '|' : '+'; }
void Console::draw_hline(byte col, byte row, byte w, bool d) { fill_at(col, row, w, d ? '#' : '-'); }
void Console::draw_box(byte x, byte y, byte w, byte h, bool d) {
    for (byte r = y; r < y + h; r++) for (byte c = x; c < x + w; c++) {
        bool top = r == y || r == y + h - 1, side = c == x || c == x + w - 1;
        if (h == 1) put_at(c, r, box_char(BOX_H, d));
        else if (w == 1) put_at(c, r, box_char(BOX_V, d));
        else if (top && side) put_at(c, r, box_char(BOX_TL, d));
        else if (top) put_at(c, r, box_char(BOX_H, d));
        else if (side) put_at(c, r, box_char(BOX_V, d));
    }
}
void Console::scroll_up(byte t, byte b) {
    for (byte r = t; r < b; r++) memcpy(fs_screen[r], fs_screen[r + 1], 80);
    fill_at(0, b, 80, ' ');
}

// Keys as text: letters as they are, others as {F1} {RET} {SRET} {UP} ...
static const char* const names[] = {"RET", "SRET", "UP", "DOWN", "LEFT", "RIGHT", "HOME", "CLR", "DEL", "INST", "STOP",
                                    "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8"};
static const byte codes[] = {KEY_ENTER, KEY_SHIFT_ENTER, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_HOME, KEY_CLR,
                             KEY_BACKSPACE, KEY_INSERT, KEY_STOP, KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6, KEY_F7, KEY_F8};
static byte next_key(void) {
    char c = *fs_keys;
    if (!c) return KEY_NONE;
    fs_keys++;
    if (c != '{') return c;
    for (byte i = 0; i < 19; i++) {
        byte n = strlen(names[i]);
        if (!memcmp(fs_keys, names[i], n) && fs_keys[n] == '}') { fs_keys += n + 1; return codes[i]; }
    }
    return '{';
}
byte Console::main_key() {
    if (fs_main_hook) fs_main_hook();
    return next_key();
}
byte Console::get_key() {
    if (fs_hook) fs_hook();
    byte k = next_key();
    if (k == KEY_NONE) { fs_waits++; byte w = fs_waits % 11; return w == 6 ? 'y' : w == 8 ? 'n' : KEY_STOP; }   // out of everything, whatever it asks
    return k;
}
#include "input.inc"
}
