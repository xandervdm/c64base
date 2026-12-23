// The real soft80 library: every dot it draws is compared with a simple picture of the screen
// that the test keeps itself (a character, inverted or not, and a colour per place).
#include "check.h"
#define HANGS 0
#include <stdlib.h>
#include <c64/memmap.h>
#pragma region(main, 0x0a00, 0xcc00, , , {code, data, bss, heap, stack})
#pragma heapsize(0)
#include "soft80real.h"
#include "soft80_font.h"
using namespace Soft80;
typedef Console C;

static char model[25][80], inv[25][80], attr[25][40], cur;
static char seen(byte r, byte line, byte col) {         // the 4 dots of one line of a character
    char m = mmap_set(MMAP_NO_ROM);
    char v = *(char*)(SOFT80_BITMAP + r * 320 + (col >> 1) * 8 + line);
    mmap_set(m);
    return col & 1 ? v & 15 : v >> 4;
}
static char glyph(char c, byte line) {
    char v = soft80_font[line * 128 + (c & 127)];
    return c & 128 ? v & 15 : v >> 4;
}
__noinline static void compare(int at) {
    checks++;
    for (byte r = 0; r < 25; r++) {
        for (byte c = 0; c < 80; c++) for (byte l = 0; l < 8; l++) {
            char want = glyph(model[r][c], l); if (inv[r][c]) want ^= 15;
            if (seen(r, l, c) != want) { if (failed_at("dots", at)) { say("     row "); say_num(r); say(" column "); say_num(c); say(" should be "); say_num(model[r][c]); say("\n"); } return; }
        }
        for (byte c = 0; c < 40; c++) if (((char*)SOFT80_SCREEN)[r * 40 + c] != attr[r][c]) { if (failed_at("colours", at)) { say("     row "); say_num(r); say(" cell "); say_num(c); say("\n"); } return; }
    }
}
#define SAME() compare(__LINE__)
static void m_put(int c, int r, char ch) { if (c >= 0 && c < 80 && r >= 0 && r < 25) { model[r][c] = ch; inv[r][c] = 0; } }
static void m_clear(char a) { memset(model, ' ', 2000); memset(inv, 0, 2000); memset(attr, a, 1000); cur = a; }
static void m_attr(int c, int r, int n, char a) { if (n && c < 80) for (int i = c; i < c + n && i < 80; i++) if (r < 25) attr[r][i >> 1] = a; }

static unsigned seed = 1;
static byte rnd(byte n) { seed ^= seed << 7; seed ^= seed >> 9; seed ^= seed << 8; return (byte)((seed >> 4) % n); }

__noinline static void drawing(void) {
    SECTION("characters");
    C::clear(1, 6); m_clear(0x16); SAME();
    for (int i = 0; i < 256; i++) { byte c = i % 80, r = i / 80; C::put_at(c, r, (char)i); m_put(c, r, i); C::put_at(79 - c, r + 5, (char)i); m_put(79 - c, r + 5, i); } SAME();
    SECTION("outside the screen"); C::put_at(80, 0, 'x'); C::put_at(0, 25, 'x'); C::put_at(255, 255, 'x'); C::print_at(80, 3, "x"); C::print_at(3, 25, "x"); C::print_field(80, 1, "x", 3); C::print_field(1, 30, "x", 3); C::fill_at(90, 1, 5, 'x'); C::set_attr(80, 1, 1, 0, 0); C::set_attr(1, 25, 1, 0, 0); C::set_attr(1, 1, 0, 0, 0); C::invert_at(80, 1, 3); C::invert_at(1, 25, 3); C::clear_rect(80, 0, 2, 2); C::clear_rect(0, 25, 2, 2); SAME();
    SECTION("random texts, fields, lines, inverting, colours");
    static char t[101];
    for (byte k = 0; k < 150; k++) {
        check_info = k;
        byte c = rnd(84), r = rnd(26), n = rnd(90), what = rnd(7), len = rnd(100);
        for (byte i = 0; i < len; i++) t[i] = rnd(8) ? 33 + rnd(90) : 128 + rnd(120); t[len] = 0;
        if (what == 0) { C::print_at(c, r, t); for (int i = 0; i < len; i++) m_put(c + i, r, t[i]); }
        else if (what == 1) { C::print_field(c, r, t, n); for (int i = 0; i < n; i++) m_put(c + i, r, i < len ? t[i] : ' '); }
        else if (what == 2) { char ch = rnd(2) ? ' ' : 0xC4; C::fill_at(c, r, n, ch); for (int i = 0; i < n; i++) m_put(c + i, r, ch); }
        else if (what == 3) { C::invert_at(c, r, n); if (r < 25) for (int i = c; i < c + n && i < 80; i++) inv[r][i] ^= 1; }
        else if (what == 4) { byte a = rnd(255); C::set_attr(c, r, n, a >> 4, a & 15); m_attr(c, r, n, a); }
        else if (what == 5) { byte h = rnd(6), a = rnd(255); C::fill_attr(c, r, n, h, a >> 4, a & 15); for (byte i = 0; i < h; i++) m_attr(c, r + i, n, a); }
        else { byte h = rnd(6); C::clear_rect(c, r, n, h); for (byte i = 0; i < h; i++) for (int j = 0; j < n; j++) m_put(c + j, r + i, ' '); }
        if (k % 10 == 9) SAME();
    }
}
__noinline static void boxes(void) {
    SECTION("boxes"); C::clear(7, 0); m_clear(0x70);
    static const byte b[][4] = {{0, 0, 80, 25}, {2, 2, 2, 2}, {5, 2, 9, 1}, {16, 2, 1, 5}, {20, 2, 1, 1}, {30, 3, 7, 4}, {41, 10, 39, 15}};
    static const char p[2][6] = {{0xDA, 0xBF, 0xC0, 0xD9, 0xC4, 0xB3}, {0xC9, 0xBB, 0xC8, 0xBC, 0xCD, 0xBA}};
    for (byte i = 0; i < 7; i++) {
        byte x = b[i][0], y = b[i][1], w = b[i][2], h = b[i][3], x2 = x + w - 1, y2 = y + h - 1; bool d = i & 1; const char* q = p[d];
        C::draw_box(x, y, w, h, d);
        if (w > 1) for (byte c = x; c <= x2; c++) { m_put(c, y, q[4]); m_put(c, y2, q[4]); }
        if (h > 1) for (byte r = y; r <= y2; r++) { m_put(x, r, q[5]); m_put(x2, r, q[5]); }
        if (h > 1 && w > 1) { m_put(x, y, q[0]); m_put(x2, y, q[1]); m_put(x, y2, q[2]); m_put(x2, y2, q[3]); }
        check_info = i; if (w > 1 || h > 1) SAME(); else m_put(x, y, ' '), C::put_at(x, y, ' ');
    }
    C::draw_hline(70, 12, 30, true); for (byte c = 70; c < 80; c++) m_put(c, 12, 0xCD); SAME();
    for (byte i = 0; i < 6; i++) { EQ(C::box_char(i, false), p[0][i]); EQ(C::box_char(i, true), p[1][i]); }
}
static void m_scroll(byte t, byte b) { for (byte r = t; r < b; r++) { memcpy(model[r], model[r + 1], 80); memcpy(inv[r], inv[r + 1], 80); memcpy(attr[r], attr[r + 1], 40); } memset(model[b], ' ', 80); memset(inv[b], 0, 80); memset(attr[b], cur, 40); }
__noinline static void cursor(void) {
    SECTION("scrolling"); C::set_color(3, 4); cur = 0x34; C::scroll_up(5, 9); m_scroll(5, 9); SAME(); C::scroll_up(); m_scroll(0, 24); SAME(); C::scroll_up(9, 9); C::scroll_up(9, 5); C::scroll_up(3, 25); SAME();
    SECTION("the text cursor"); C::gotoxy(77, 23); EQ(C::wherex(), 77); EQ(C::wherey(), 23); C::puts("abcde"); m_put(77, 23, 'a'); m_put(78, 23, 'b'); m_put(79, 23, 'c'); m_put(0, 24, 'd'); m_put(1, 24, 'e'); SAME(); EQ(C::wherex(), 2); EQ(C::wherey(), 24);
    C::puts("\rX\nY"); m_scroll(0, 24); m_put(0, 24, 'X'); m_scroll(0, 24); m_put(0, 24, 'Y'); SAME(); C::gotoxy(200, 200); EQ(C::wherex(), 79); EQ(C::wherey(), 24); C::clear(1, 2); EQ(C::wherex(), 0); EQ(C::wherey(), 0);
}
// Keys, as the KERNAL gives them
static const char* petscii;
static char key_out;
__noinline static void getin(void) { key_out = *petscii ? *petscii++ : 0; }
__asm getin_at { jsr getin
    lda key_out
    rts }                                             // the KERNAL's GETIN gives the key in A
static void install(unsigned at, void* fn) { *(char*)at = 0x4C; *(void**)(at + 1) = fn; }     // JMP fn
__noinline static void keys(void) {
    SECTION("keys"); static const byte k[][2] = {{0x41, 'a'}, {0x5A, 'z'}, {0xC1, 'A'}, {0xDA, 'Z'}, {0x61, 'A'}, {0x7A, 'Z'}, {' ', ' '}, {'0', '0'}, {'@', '@'}, {'"', '"'}, {0x0D, KEY_ENTER}, {0x8D, KEY_SHIFT_ENTER}, {3, KEY_STOP}, {0x14, KEY_BACKSPACE}, {0x94, KEY_INSERT},
        {0x11, KEY_DOWN}, {0x91, KEY_UP}, {0x1D, KEY_RIGHT}, {0x9D, KEY_LEFT}, {0x13, KEY_HOME}, {0x93, KEY_CLR}, {0x85, KEY_F1}, {0x89, KEY_F2}, {0x86, KEY_F3}, {0x8A, KEY_F4}, {0x87, KEY_F5}, {0x8B, KEY_F6}, {0x88, KEY_F7}, {0x8C, KEY_F8}, {'[', '['}, {']', ']'}, {0x5F, '_'}, {0x5E, '^'}, {0xA0, ' '}, {0xDB, '{'}, {0xDD, '}'}, {0xDC, '|'}, {0xDE, '~'}, {0xA9, '\\'}, {0x5C, 0x9C}, {0x90, KEY_NONE}, {1, KEY_NONE}, {0xFF, KEY_NONE}};
    static char one[3];
    for (byte i = 0; i < sizeof(k) / 2; i++) { check_info = i; one[0] = k[i][0]; petscii = one; EQ(C::poll_key(), k[i][1]); } petscii = ""; EQ(C::poll_key(), KEY_NONE); petscii = "\x01\x90\x41"; EQ(C::get_key(), 'a');
    SECTION("line editor"); static char b[20];
#define ED(start, keys, max, end, text) strcpy(b, start); petscii = keys; EQ(C::input(3, 3, 5, b, max), end); STR(b, text)
    C::clear(1, 0);
    ED("", "\x41\x42\xC3\x0D", 10, KEY_ENTER, "abC"); ED("abc", "\x14\x13\x58\x0D", 10, KEY_ENTER, "xab"); ED("abc", "\x93\x03", 10, KEY_STOP, ""); ED("abc", "\x9D\x9D\x94\x59\x1D\x5A\x11", 10, KEY_DOWN, "ay zbc"); ED("abc", "\x41\x41\x41\x94\x91", 4, KEY_UP, "abca"); ED("abcdef", "\x0D", 4, KEY_ENTER, "abcd"); ED("", "\x14\x9D\x1D\x14\x8C", 4, KEY_F8, ""); ED("abc", "\x13\x14\x9D\x8D", 9, KEY_SHIFT_ENTER, "abc");
    ED("0123456789", "\x9D\x13\x1D\x1D\x1D\x1D\x1D\x1D\x14\x0D", 12, KEY_ENTER, "012346789"); m_clear(0x10); for (byte i = 0; i < 5; i++) m_put(3 + i, 3, "01234"[i]); SAME();
}
int main() {
    install(0xffe4, getin_at);
    C::load_font(nullptr); C::load_font(soft80_font);        // (does nothing if the font is in the program)
    C::init(1, 6, 0); C::init(1, 6, 0); drawing(); boxes(); cursor(); keys(); C::shutdown(); return finish(HANGS);
}
