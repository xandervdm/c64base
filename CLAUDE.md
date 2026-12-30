# C64 BASE - notes for AI assistants

A dBASE III / Q&A style database for the Commodore 64 in 80x25 text, written in
C++ for the Oscar64 compiler. It reads and writes standard `.DBF` files, dBASE
`.FMT` forms, and its own simple `.64X` indexes. `README.md` is the user and
developer manual; this file is what you need to know before changing code.

Aims: run on anything (1541, 1571, 1581, SD2IEC, Pi1541, Ultimate, emulators);
keep `lib/soft80` and `lib/dbf` reusable in other programs. Free and open source:
https://github.com/xandervdm/c64base (0.9 is the first public version).

## Before you finish any change

1. `./build.sh` (needs `oscar64` in the PATH or `$OSCAR64`, and VICE's `c1541`)
2. `python3 tools/checkcalls.py` - must say `0 bad calls`
3. `python3 tools/memory.py` - nothing negative, resident part not below ~100
4. Run it in VICE and look at the screen; check written files with Python
   (`dbfread`, encoding cp437) and `tools/chkidx.py`
5. Update `README.md` when keys, files, limits or the memory map change

The author builds with F5 in VS Code (VS64 extension, ninja). VS64 only watches
`src/main.cpp`, so `.vscode/tasks.json` deletes `build/c64base.prg` first.
VS64 ignores `definitions` for Oscar64 and passes `compilerFlags` as ONE
argument: never rely on `-d` options, put settings in the source.

## Layout

| Part | File | Runs |
|---|---|---|
| resident | `src/main.cpp`, `lib/soft80`, parts of `lib/dbf` | always in memory |
| CBFILE 1 | `src/ovl_file.cpp` + `dbf_fcode` of `lib/dbf` | open, picker, .FMT reader, config, save, pack, F8 menu |
| CBSEARCH 2 | `src/ovl_search.cpp` | F7 search, CSV export |
| CBSTRUCT 3 | `src/ovl_struct.cpp` + `dbf_scode` | new table, modify structure, building the index of a big table |
| CBCMD 4 | `src/ovl_cmd.cpp` | dot prompt |
| CBFONT 5 | `src/ovl_font.cpp` | once at start-up: font (copied to $DC00), start screen, reading C64BASE.CFG. 15 KB free: put start-up only code here |
| CBFORM 6 | `src/ovl_form.cpp` | form designer |

`src/app.h` has the memory map, regions, shared variables and entry points.

    $0400-$07FF  CBCMD buffers, or the picker's list
    $0880-$68FF  resident program; its last 0.6 KB is the stack
    $6900-$ABFF  overlay slot (some overlays keep buffers at its end, CBCMD its own stack)
    $AC00-$CBFF  search conditions, pool (index + table buffer)
    $CC00-$CFFF  colours            $E000-$FF3F  bitmap (under the KERNAL)
    $D000-$DFFF  under the I/O chips: search results, form layout, font

If the slot moves, change every region in `app.h`, OVL_START/OVL_END and the
two addresses in `tools/checkcalls.py`.

## Rules that prevent crashes

- Only resident code calls `use_overlay()`. An overlay never calls another
  overlay; it sets `pend_cmd` and the main loop continues (see F8 N/M/X/F).
- A library function used only by overlays is still linked into the resident
  part (e.g. atol, ultoa, strrchr, find_field, signed 32 bit division). Memory
  is tight: write a small local version in the overlay.
- The normal stack is tiny (130 bytes, 8 used). Recursion only in CBCMD, which has its own
  (`dot_prompt()`). `#pragma stacksize` also counts the static locals; if you make it
  smaller, measure: fill the STACK range of the .map with a pattern and look what is left.
- Locals of non-recursive functions are static and resident. In overlays, use
  file-level statics and give them an initial value (`= 0`, `= ""`): without
  one they go to the resident bss.
- An initialised global in the resident part placed after large bss objects
  makes the .prg bigger: leave zero ones uninitialised.
- `./build.sh` packs the program for the disks (`tools/squeeze.py`, `build/packed`): it unpacks itself. F5 uses the normal one.
  Only c64base.prg is packed, not the overlays.
- The fast parts of `lib/soft80/soft80.cpp` (`put_raw`, `put_pairs`) are assembler, the same as in C64 Ketch. A bug found in one: look in the other.
  `lib/dbf` differs much between the two.
- RAM under I/O is reached with `ioram_get`/`ioram_put` only.
- Logical file numbers / secondary addresses on the table's drive: 2 table,
  3 index, 4 write or block access, 5 config and overlays, 6 .FMT and exports, 6-12 index merging,
  15 commands. The secondary address must be unique per drive too. A 1541 has
  only three data channels: `index.release()` / `table.park()` free them.

## Oscar64 pitfalls (git version, commit 4a19987; all tests also pass with f7bd3d5)

- `return !ptr;` can compile to a test of a stale register: use bool flags
  (see `failed` in `ovl_cmd.cpp`).
- `utoa(x, ...); if (x & 512)` can test a register that `utoa()` has overwritten: use
  `(byte)(x >> 8) & 2`.
- Each source file is compiled with its own `#define`s only. That is why
  `src/soft80_build.cpp` exists: its options must match `app.h`.
- Use `nullptr`, not 0, for pointers; `link` can't be a variable name.
- A function pointer can't be compared with null, not even through a union (the code is silently
  left out): make such parameters required.
- `!f(...)` where f returns a pointer, inside a bigger expression or an argument, has the
  same problem: `if (f(...)) return true;` in a small function.
- A function that returns numbers and moves a `const char*&` along can stop the compiler
  ("TempForwardingTable").
- `stdio.h` and `stdlib.h`'s conversions bring the real `kernalio` along: not in tests.
- Always build with optimisation; `-O0` doesn't fit.
- For speed, index arrays at constant addresses with a byte (`abs,x`) instead of
  adding to pointers. `soft80.cpp` was made 2-9 times faster that way.

## Data safety

- Separate the numbers in block commands with spaces ("U1:4 0 18 0"): VICE's virtual drives refuse
  commas. Look for a 1581 directory before a 1541 one: a big file can have a block at 18/0 of a 1581.
- All table and index data goes through `serial_read()`/`serial_write()` (KERNAL ACPTR/CIOUT): don't
  use `krnio_read()`/`krnio_write()`, which are far slower and would take resident memory.
- Assembler must not change a function's parameters or locals (warning 2024): copy them to
  `__addr`, `__accu`, `__tmp` first.
- VS64 can empty `build/`: keep nothing there that the build doesn't make. A disk image with tables
  for testing is `data/tables.d81` (not in git).
- Save in place patches only changed records through U1/U2 block commands, with
  the record count last. Where that isn't possible it writes DBFSAVE.TMP and
  renames it. Never write over a table or form directly.
- `.64X`: 12 byte header, then 12 byte entries (10 byte upper case key, record
  number), sorted by key, then record number. Up to about 500 records it is kept
  in RAM; bigger ones are "paged" and READ FROM THE FILE while in use, so the
  file must not be deleted until the table has been saved. The index of a big table is only
  built when asked for: `pend_cmd = PEND_INDEX`, then `big_index()` in CBSTRUCT.
  Its version byte (INDEX_VERSION in dbf.cpp) goes up when the key format
  changes: old files are then built again, on the same field. `make_key()` is
  the only place that makes keys (`tools/chkidx.py` repeats it).
- Reading less than asked for sets `read_failed` and closes the channel, and
  `read_record()` returns ERR_FILE. Never write such data back, never edit such a
  record, and always check `read_record()`. Don't rely on the drive's status for
  this: some drives end the file and say `00, OK`. And never read on from a channel that
  gave an error or its last byte: a 1541 has closed it, and the KERNAL can wait for ever
  (`seek_on()` stops there; every unit test checks it). Test with
  `tools/test/badsector.py` (before this was fixed, one bad sector made F8 M blank
  half a table and delete the original).
- File names are PETSCII. `name_to_ascii` / `name_to_petscii` convert for the
  screen; index and form names follow the case of the table name.

## The form designer

`compose()` is the only place that decides what a cell shows: field over label
over box, the same order as `form_draw()` in `main.cpp` (boxes first, then
texts, then fields). Print through `show()`; never paint one layer over
another. After an edit, only the cells that changed are shown again.

## Automatic tests

`./build.sh test` runs everything (`tests/README.md`). Run it before every release, and the
unit tests (`python3 tests/run.py`, 2 minutes) after every change. They run every line of the program:
keep it so (`tests/coverage.py`, see `tests/README.md`). New code gets tests; a bug gets
a test that fails first. If `run.py` stops because the source doesn't look as it expects,
adapt the replacement there. The screen drawing of the designer and of the main program is
partial for speed: `test_randomform` and `test_randomkeys` find what it forgets.

## Testing in VICE by hand

`tools/test/vice.sh` starts VICE without a window, types keys, takes
screenshots. Lessons learned:

- `detach 8` in the monitor before reading an image: writes are flushed then.
- Using the text monitor while a 1541 is loading with true drive emulation can hang the
  transfer. (The binary monitor, used by `tests/e2e`, does it well.)
- Long key texts must be sent in pieces.
- Stop VICE by its process id; `pkill -f x64sc` also kills your own shell.
- VICE has no SD2IEC. Its host folders accept no `P` command, so they behave
  like a drive without random access. A test build can be patched for it, but
  must treat `P` as binary: its parser cuts commands at ":".
- Printer: `-busdevice4 -devicebackend4 1 -pr4drv ascii -pr4output text
  -pr4txtdev 0 -prtxtdev1 FILE` (written when VICE ends).
- Not tested on real hardware yet.

`tools/mkbig.py` makes tables of any size for testing paged indexes; `data/big.dbf` (5,000
records, on `build/c64base.d81`) is made by it. `data/games.dbf` is our own choice of 64 games,
from `tools/mksample.py`: no GameBase64 data, and it must stay that way without permission.

`checkcalls.py` accepts a call by the entry point's address, because the listing
can name it after another overlay's function at that address.

## Version

`APP_VERSION` in `src/app.h`, shown on the start screen and at the dot prompt
with the build date. Not in the title bar: 0.10.1 would not fit there. Also in `MANUAL.md` (twice)
and `README.md`.

`./build.sh release` packs `build/c64base-VERSION.zip`: a `.d64`, a `.d81` (with `big.dbf`), files for an SD
card, manual and licences. It uses fresh sample tables, never the ones in `data/`,
which the author changes while testing.

## Documentation

- `docs/ARCHITECTURE.md`: overview for people new to the code. Keep it true when the
  structure changes; every function in `src` and `lib` has a comment above it, new
  ones should too.
- `MANUAL.md`: for users. After changing it or `docs/images`, run
  `python3 tools/mkmanual.py` (needs pandoc and Chrome) for the PDF in the release.
  Screenshots are 640x400, from `tools/test/vice.sh snap`.
- Comment-only changes can be proved harmless: the `.prg` files must be the same
  before and after, apart from the build date and time.

## Names

The program is C64BASE, its overlays CBFILE, CBSEARCH ... (`#pragma overlay` in
`app.h` gives the file names). The `dbf` library and its temporary files (DBF...)
keep their own names: the library is meant for other programs too.

## Licences

Source MIT, font glyphs zlib (cc65), ready-to-run files MIT too: the author of Oscar64
allows its runtime in them (`THIRD-PARTY.md`). Don't add code under other terms.

## Working with the author

- He tests in VICE through VS Code and backs the folder up himself. Ask before
  downloading anything. Don't delete his files: move them to `_to_delete/`.
- GameBase64 data must not be shipped or downloaded without his go-ahead; he
  wants to ask the GB64 team for permission first.
- Write plain, short text for users on the C64 screen; a message has room for
  78 characters (60 in list view).

## Ideas not done yet

Keeping the chosen index field after Modify structure; reports and labels; REU support (index and overlays in
expansion RAM); read-only lookups into a second table (`CUSTOMER->NAME`); colours
and several pages on forms; ports to the Atari
800XL and Amiga, after splitting off a platform layer.
