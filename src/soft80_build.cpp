// soft80_build.cpp - compiles the Soft80 library with this app's options.
// Oscar64 compiles every source file with only its own #defines, so the
// options are repeated here (they must match app.h).

#define SOFT80_CUSTOM_BUILD
#define SOFT80_FONT_ADDR 0xDC00
// init() and load_font() go into overlay CBFONT (see app.h)
#pragma section(soft80_icode, 0)
#define SOFT80_INIT_SECTION
#include <soft80/soft80.cpp>
