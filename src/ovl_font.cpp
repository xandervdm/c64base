// ovl_font.cpp - overlay CBFONT: loaded once at start-up. The Soft80 font
// (copied into the RAM under the I/O chips, SOFT80_FONT_ADDR), the start
// screen, and the settings in C64BASE.CFG: all of it needed only once, so none
// of it stays in the resident program.

#include "app.h"
#include <string.h>
#include <c64/kernalio.h>

// The stamp must be the first thing in the overlay's file: load_overlay() compares it.
// "__export": keep it, although nothing in the program seems to use it.
#pragma code(ostamp5)
#pragma data(ostamp5)
__export const char ovl5_stamp[] = BUILD_STAMP;

#pragma code(ocode5)
#pragma data(odata5)
#pragma optimize(size, outline)
#include <soft80/soft80_font.h>
#include "logo.h"

// the settings file, as it was read
static char line[32] = "";
static const byte LFN_CFG = 5;

// Read C64BASE.CFG: the table opened last (into cfg_name and cfg_dev; 0 = none) and the
// date order. save_config() in ovl_file.cpp writes it. Anything wrong with the file
// just means that nothing is remembered.
static void read_config() {
    krnio_setnam(CFG_NAME);
    if (!krnio_open(LFN_CFG, program_device(), LFN_CFG)) return;
    int n = (int)Dbf::serial_read(LFN_CFG, line, sizeof(line) - 1);
    krnio_close(LFN_CFG);
    if (n < 3) return;
    line[n] = 0;
    // cr: the end of the first line (13 is the C64's end of line)
    // second line: the date order (DMY, MDY or YMD)
    char* cr = strchr(line, 13);
    if (cr) {
        cfg_order = cr[1] == 'M' ? Dbf::DATE_MDY :
                    cr[1] == 'Y' ? Dbf::DATE_YMD : Dbf::DATE_DMY;
        Dbf::date_order = cfg_order;
        *cr = 0;
    }
    // "8:CUSTOMER.DBF": drive, colon, name
    char* colon = strchr(line, ':');
    if (!colon) return;
    *colon = 0;
    int d = to_word(line);
    char* nm = colon + 1;
    byte len = 0;
    while (nm[len] && nm[len] != 13 && len < 16) len++;
    nm[len] = 0;
    if (d < 8 || d > 30 || !len) return;
    cfg_dev = (byte)d;
    strcpy(cfg_name, nm);
}

// A text in the middle of a row.
static void centre(byte row, const char* s, byte fg) {
    C::set_attr(0, row, 80, fg, COL_BG);
    C::print_at((80 - (byte)strlen(s)) >> 1, row, s);
}

// where the logo is, and the colour of each of its rows
static const byte LOGO_ROW = 4, LOGO_COL = 10;
static const byte stripes[6] = { LIGHT_RED, ORANGE, YELLOW, LIGHT_GREEN, CYAN, LIGHT_BLUE };

// The logo is made of block characters. A character is 4 dots wide and 8 high, so its
// upper and its lower half are squares: every row of characters shows two lines of the
// drawing in logo.h.
static void title() {
    for (byte r = 0; r < 6; r++) {
        byte row = LOGO_ROW + r;
        C::set_attr(0, row, 80, stripes[r], COL_BG);
        // g: which of the 7 letters; x: dot in the letter, from the left (bit 7 first)
        byte col = LOGO_COL;
        for (byte g = 0; g < 7; g++) {
            // two lines of dots make a row of characters
            byte upper = logo[g][r * 2], lower = logo[g][r * 2 + 1];
            for (byte x = 0; x < 7; x++) {
                // dots: 0 none, 1 upper half, 2 lower half, 3 both
                byte dots = (upper & 0x80 ? 1 : 0) | (lower & 0x80 ? 2 : 0);
                if (dots) C::put_at(col + x, row, dots == 1 ? 0xDF : dots == 2 ? 0xDC : 0xDB);
                upper <<= 1;
                lower <<= 1;
            }
            col += g == 2 ? 12 : 8;              // a gap after "C64"
        }
    }
    centre(12, "A dBASE III and Q&A style database in 80 columns", WHITE);
    centre(14, "Version " APP_VERSION "   -   " __DATE__, YELLOW);
    centre(17, "Standard .DBF tables and .FMT forms, ready to swap with a PC", COL_DIM);
}

// Called once by main(): from here on there is an 80 column screen.
void start_screen() {
    C::init(COL_FG, COL_BG, COL_BG);
    C::load_font(soft80_font);
    title();
    // the KERNAL's clock: main() keeps this screen for a moment
    *(volatile byte*)0xA1 = 0;
    *(volatile byte*)0xA2 = 0;
    read_config();
}
