# C64 BASE

A dBASE III / Q&A style database for the Commodore 64, running in an 80x25
text mode, reading standard `.DBF` files that open unchanged on a PC, Mac,
LibreOffice, Excel, Python (`dbfread`) and so on. Written in C++ for Oscar64.

**To use it**, read the [manual](MANUAL.md). **To change it**, begin with
[how it works](docs/ARCHITECTURE.md). **To learn from it** for your own C64 programs, see the
[techniques you can borrow](docs/ARCHITECTURE.md#techniques-you-can-borrow). This file has all the details. Version 0.9.1: tested in VICE, not yet on real hardware.
**Do you have a real C64?** [docs/REALC64.md](docs/REALC64.md) tells what is worth a try.

![A customer on its form](docs/images/form.png)

![The same table as a list](docs/images/list.png)

![The command line](docs/images/command-line.png)

```
build.sh                 command line build (VS64 builds the same on save)
project-config.json      VS64 project
src/app.h                memory map, overlays, shared declarations
src/main.cpp             resident part: screens, navigation, editing, overlay loader
src/ovl_file.cpp         overlay CBFILE: open/pick a table, its .FMT form, remember it, index, save, pack, F8 menu
src/ovl_search.cpp       overlay CBSEARCH: Q&A style search (retrieve spec), CSV export
src/ovl_form.cpp         overlay CBFORM: the form designer (writes .FMT files)
src/soft80_build.cpp     compiles the soft80 library with this app's options
src/ovl_font.cpp         overlay CBFONT: font, start screen, settings; loaded once at start-up
src/logo.h               the title's letters, made by tools/mklogo.py
src/find.h               F1 Find, part of both CBFILE and CBSEARCH
src/ovl_struct.cpp       overlay CBSTRUCT: new table, modify structure, index of a big table
src/ovl_cmd.cpp          overlay CBCMD: dBASE style dot prompt (LIST, REPLACE ...)
lib/soft80/              reusable 80 column console library
lib/dbf/                 reusable dBASE III + .64X index library
tools/mkfont.py          generates lib/soft80/soft80_font.h (glyphs as ASCII art)
tools/mksample.py        generates the sample tables in data/
tools/mkbig.py           generates a big test table (default 5,000 records)
tools/checkcalls.py      after a build: finds resident code calling into an overlay
tools/squeeze.py         packs the program for the disks: it unpacks itself at the start
tools/memory.py          after a build: bytes left in the resident part and each overlay
tools/chkidx.py          checks a .64X index against its table
tests/                   automatic tests: ./build.sh test (tests/README.md)
tools/test/badsector.py  makes a block of a .d64 unreadable, for testing
tools/test/vice.sh       drives the program in VICE without a window, by hand
CLAUDE.md, AGENTS.md     notes for AI coding assistants (and new developers)
data/customer.dbf        sample table: 40 customers
data/customer.fmt        a form for it (dBASE III format file)
data/collect.dbf         sample table: 21 items of a C64 hardware collection
data/games.dbf           sample table: 64 well-known C64 games
data/big.dbf             test table: 5,000 invented people (too big for a .d64; it is on
                         build/c64base.d81)
MANUAL.md                for users; docs/C64-BASE-Manual.pdf is made from it (tools/mkmanual.py)
docs/REALC64.md          a checklist for who tries it on a real C64
docs/ARCHITECTURE.md     how the program works: read this first if you want to change it
CHANGELOG.md             what changed in each version
LICENSE, THIRD-PARTY.md  licences
build/c64base.d64        disk with the program, its overlays and the sample tables
build/c64base.d81        the same with data/big.dbf; both are in the release
```

## Build and run

```
./build.sh          # build/c64base.prg, .d64 and .d81
./build.sh run      # ... and start VICE
./build.sh test     # test everything (about 10 minutes)
./build.sh release  # ... and pack build/c64base-VERSION.zip
./build.sh font     # after editing glyphs in tools/mkfont.py
./build.sh sample   # recreate the sample tables in data/
```

On the C64: `LOAD"C64BASE",8` then `RUN`. The start screen shows the version
while the rest loads (`APP_VERSION` in `src/app.h`; the dot prompt shows it
too). The program opens the table you used last
time; the first time, `CUSTOMER.DBF` from drive 8, and if that isn't there
either it shows the table picker.

The table you open is remembered in a small file `C64BASE.CFG` on the drive the
program was loaded from (one line, e.g. `8:COLLECT.DBF`). If that disk is write
protected the program still works, it just won't remember.
The program comes in seven files, `C64BASE` plus `CBFONT` (the font and
start screen, read once) and the overlays `CBFILE`, `CBSEARCH`, `CBSTRUCT`, `CBCMD` and
`CBFORM`, which it loads when needed from the drive it was loaded from (or
drives 8-11). Keep them together on the disk; on an SD card the `.prg` names
(`CBFILE.PRG`) work too.
The first time it builds the index on the first character field with NAME in
its name (LASTNAME here) and saves it as `CUSTOMER.64X`. F8, I chooses another
field.

| Key | Action |
|---|---|
| CRSR down/right, `+` | next record (BROWSE: down = next row, from the last row to the next page; right = next page) |
| CRSR up/left, `-` | previous record (BROWSE: up = previous row, left = previous page) |
| HOME / CLR | first / last record |
| RETURN | edit the record (from FORM or BROWSE) |
| F1 | find, on the indexed field: text by its first letters (upper or lower case), a number, a date or a year, Y/N |
| F2 (SHIFT+F1) | add a record |
| F3 | switch between FORM (Q&A style) and BROWSE (dBASE style grid) |
| F4 | mark the record as deleted, or recall it |
| F5 | index order on/off |
| F6 | save all changes (asks for the drive; RETURN keeps the same one) |
| F7 | search (Q&A style, see below) |
| F8 | menu: O open another table (picker), N new table, M modify the fields (structure), F design the form, I choose the index field, P pack, S save to a drive, X export to CSV, D date order |
| `.` | dot prompt: dBASE style commands (see below) |
| RUN/STOP | leave search results; otherwise quit (asks to save if there are changes; resets to BASIC). In VICE this is the Esc key |

BROWSE shows 18 records per page, with "Page x of y" at the right of the status
line; moving past the first or last row turns the page.

### Dot prompt (.)

The `.` key opens a command line like dBASE III's dot prompt. Output scrolls
above it (a long listing pauses each screen; RUN/STOP stops it), CRSR up/down
brings back the last two commands, and RUN/STOP or `QUIT` goes back to the form
or list on the current record. Commands can be shortened to four letters
(`DISP`, `REPL`).

| Command | |
|---|---|
| `LIST [expr, ...] [OFF] [TO PRINT \| TO FILE name]` | records with a heading; all fields if no expressions; `OFF` leaves out record numbers; see Printing below |
| `DISPLAY [expr, ...]` | the same for the current record (or the scope / FOR) |
| `REPLACE field WITH expr [, field WITH expr ...]` | change fields of the current record (or the scope / FOR) |
| `DELETE` / `RECALL` | mark records as deleted / undeleted |
| `COUNT` | count records |
| `SUM expr, ...` | totals, e.g. `SUM BALANCE` |
| `GO n`, `GO TOP`, `GO BOTTOM`, or just `n` | move to a record |
| `? expr, ...` | show values for the current record |
| `HELP`, `CLEAR`, `QUIT` | |

All except `GO`, `?` and `HELP` take a scope and conditions, in any order:
`ALL`, `NEXT n`, `RECORD n`, `REST`, `FOR condition` (dBASE's `WHILE` is not
there: `FOR` does the same job here).
Without them `LIST`, `COUNT` and `SUM` take all records, the others the current
one (or all, when there is a `FOR`). Records go in the current order (index or
natural, F5), and only through the search result when a search is active.
`REPLACE`, `DELETE` and `RECALL` change the work copy like editing does: the
title shows `*` and F6 saves.

Expressions as in dBASE: field names, `"text"` `'text'` `[text]`, numbers,
`.T.` `.F.`, `+ - * /` (`+` also joins text), comparisons `= == <> # != < > <=
>=`, `$` (is contained in), `.AND.` `.OR.` `.NOT.` and parentheses. Text `=`
works like dBASE's SET EXACT OFF: `CITY = "Wel"` is true for Wellington;
`==` compares the whole text.

**Unlike dBASE, text comparisons ignore upper and lower case**, like the Q&A
search (F7): `COUNTRY = "new zealand"`, `"SONS" $ COMPANY` and
`"abc" == "ABC"` are all true. (dBASE and Clipper compare case-sensitively,
so there you would write `UPPER(COUNTRY) = "NEW ZEALAND"`, which works here
too.) Only the letters A-Z are matched this way; accented letters such as
`ü` must be typed as stored. Functions: `UPPER TRIM LEN SUBSTR LEFT RIGHT STR
VAL INT CTOD DTOC YEAR MONTH DAY RECNO DELETED IIF`. Dates are typed with
`CTOD("12/03/1986")` (in the date order setting).

Numbers are exact decimals (no floating point), so money adds up to the cent:
`REPLACE ALL BALANCE WITH BALANCE * 1.1` rounds each result to the field's
decimals. The range is about +-21 million with 2 decimals; results keep at most
4 decimals, and `/` gives at least 2.

Examples:

    LIST LASTNAME, CITY, BALANCE FOR COUNTRY = "New Zealand" .AND. BALANCE > 1000
    LIST OFF TRIM(FIRSTNAME) + " " + LASTNAME FOR "Sons" $ COMPANY
    COUNT FOR YEAR(SINCE) < 1985
    SUM BALANCE FOR ACTIVE
    REPLACE BALANCE WITH BALANCE * 1.1 FOR COUNTRY = "New Zealand"
    DELETE FOR BALANCE = 0
    GO 5
    DISPLAY

### Printing and exporting

Most C64 users today move files to a PC rather than print on a Commodore
printer, so there are three ways out:

- **F8, X - export to CSV**, for Excel, LibreOffice or Google Sheets. It writes
  the records of the current order and search (not the deleted ones) to a text
  file, `customer.csv` by default (type `9:name` for drive 9; it asks before
  replacing a file). Text is in quotes, dates are `YYYY-MM-DD`, logical fields
  `TRUE`/`FALSE`, and the file is UTF-8, so `Müller` arrives as `Müller`.
- **`LIST ... TO FILE name`** at the dot prompt writes the listing as shown on
  the screen to a text file on the table's drive (`.txt` is added if the name
  has no `.`; it asks before replacing a file, and refuses the open table). Line
  ends are PC style (CR LF). Accented letters stay in the table's code page 437
  (`ü` is byte $81): open it in an editor as "DOS/OEM 437" text, or use the CSV
  export.
- **`LIST ... TO PRINT`** sends the listing to the printer on device 4 in its
  lower case mode (secondary address 7), as Commodore printers (MPS 801/803,
  1526) and printer interfaces in Commodore mode expect. Accented letters print
  as `?`. In VICE: Settings - Peripheral devices - Printer, device 4, output to
  a text file.

Neither prints page headings or totals yet: a report generator (dBASE's REPORT
FORM and LABEL FORM) would be its own overlay later.

### New table (F8, N) and Modify structure (F8, M)

Both open the structure editor: one row per field with its name, type, width
and decimals. CRSR up/down and HOME/CLR choose a row, RETURN edits it (name,
then type, width and decimals; RETURN on an empty box keeps the value shown in
the prompt), F1 inserts a field above, F4 removes one, F6 saves, RUN/STOP
cancels. RETURN on the empty row under the last field adds fields one after
another until you leave a name empty. Up to 19 fields (what the form shows),
records up to 1,024 bytes.

| Type | Width | |
|---|---|---|
| C Character | 1-254 | text |
| N Numeric | 1-19, decimals 0-15 (at most width - 2) | right aligned, sign and point count |
| D Date | 8 | shown in the date order (see below), stored YYYYMMDD |
| L Logical | 1 | Y/N |

**New table** first asks for a name (`games` becomes `games.dbf`; `9:games`
puts it on drive 9), then writes an empty table and opens it. If the name is
taken it asks for another one. The table gets the date of the table that was
open (the C64 has no clock).

**Modify structure** shows the open table's fields, with notes such as "was
CITY" or "was N 10,2" for what you changed and "new" for added fields. F6 asks
for confirmation, then copies every record into the new layout: renamed fields
keep their values, removed fields lose theirs, and values are converted when a
type or size changes (numbers are rounded to the new decimals, dates become
text in the date order and back, Y/N/T/F text becomes logical). Values that don't fit
are cut (text) or cleared (numbers, dates), and the program tells you how many.
Like a full save, it writes `DBFSAVE.TMP` first and replaces the original only
when that is complete, so the drive needs room for a second copy. Save your
changes before modifying (the menu tells you if you haven't). The index is
rebuilt afterwards, on the first NAME field again: F8, I if you want another.

### Index field (F8, I)

Index order (F5) and Find (F1) use one field. F8, I shows it: the cursor keys go
through the fields, RETURN builds the index on that field and RUN/STOP leaves it
as it was. The choice is kept in the `.64X` file, also when the index has to be
built again. Save your changes first. Notes:

- Numbers are in order of value, negative ones first; dates from old to new
  (empty ones first); No before Yes.
- Find on a number looks for that number, not for its first digits; if there is
  none it shows the next one. On a date, type a whole date or just the year.
- Only the first 10 characters of a text count: longer ones that begin the same
  stay in record order. Of a number the last 10 count, so in a wider field, values
  that need more than 10 characters (with sign and point) are in the wrong place.
  Memo fields and numbers more than 14 wide can't be chosen.

### Opening a table (F8, O)

The picker lists the `.DBF` files on the current drive with their size, and the
disk name and free blocks. CRSR up/down and HOME/CLR choose, RETURN opens, D
steps to the next drive (8-11), T lets you type a name (`games.dbf`, or
`9:games.dbf` for another drive), RUN/STOP goes back. If the file can't be
opened the previous table stays open.

File names are shown the way a C64 in lower case mode shows them: names made on
the C64 or with c1541 appear in lower case, files on SD cards and in VICE host
folders appear as they are named there (`COLLECT.DBF`). Type a name the way it
is shown. The index takes the same case as the table (`COLLECT.64X`).

While editing: RETURN or CRSR down/up moves between fields (up from the
first field wraps to the last), SHIFT+RETURN keeps the record, RUN/STOP throws
the changes away. Values are checked as you leave a field: numbers are right
aligned with the field's decimals (`12.5` becomes `12.50`), dates must be real
dates (see below), logical fields Y or N. Memo fields can't be edited. A wrong
value keeps your text in the field and the message says what is expected.

### Forms (F8, F)

A table can have its own form, like a paper card: labels anywhere, the fields
where you want them, boxes around groups. It is kept next to the table as a
dBASE III format file with the same name (`CUSTOMER.FMT`), so the same form
works in dBASE, Clipper or FoxPro on a PC, and a form written there works
here. Without one, the automatic layout (one field per row) is used. The
sample `CUSTOMER.FMT` shows the idea.

F8, F opens the designer with the current form (or the automatic layout to
start from). What you see is what the form will look like:

| Key | In the designer |
|---|---|
| cursor keys, HOME | move the cursor |
| typing, DEL | labels and other text |
| RETURN on a field | pick it up: cursor keys move it, `+`/`-` make it narrower or wider (a long field then scrolls while typing), RETURN puts it down, RUN/STOP puts it back |
| RETURN on a label | pick it up and move it the same way |
| RETURN on a box | on a side: move the box; on a corner: change its size. F3 switches between single and double |
| F1 | add a field that isn't on the form (F1 or cursor keys choose, RETURN places it at the cursor) |
| F3 | box from the cursor: move to the opposite corner, F3 single/double, RETURN. One row high or one column wide makes a line |
| F4 | remove the field, label or box at the cursor |
| F6 | save the form (and use it) |
| F7 | start again from the automatic layout |
| F8 | delete the form: back to the automatic layout |
| RUN/STOP | leave (asks to save changes) |

RETURN goes through the fields in the order they are on the form file: the
order they were added (a moved field keeps its place). Fields left off the
form can't be edited in the form view, but still can in BROWSE (F3) and with
REPLACE. The search form (F7) always uses the automatic layout.

Where things overlap, a label covers a box line and a field covers both, so a
title can sit on the border of its box. RETURN and F4 act on what you see at
the cursor. If the `.FMT` has lines that only dBASE understands, the designer
asks before saving, because they would be lost. The new form is written to a
temporary file first: a full disk never costs you the old one.

What is read from a `.FMT`: `@ row,col SAY "text"` (also `'text'` or
`[text]`), `@ row,col GET field`, both on one line (`@ 5,6 SAY "Name" GET
LASTNAME`), `PICTURE "@S20"` (show 20 characters, scrolling), and `@ r1,c1 TO
r2,c2` boxes and lines with `DOUBLE`. Everything else (comments, `READ`, `CLEAR`, `SET`,
`VALID`, colours, expressions, memory variables, other work areas) is skipped,
so forms written for dBASE still open. Rows 1-22 and columns 0-79 are used. A
form can have up to 32 fields, 32 boxes or lines, and about 900 bytes of labels
and boxes in all.

### Dates (F8, D)

D in the F8 menu switches between three ways of showing and typing dates:
**DD/MM/YYYY** (the default), **MM/DD/YYYY** and **YYYY-MM-DD**. The choice is
kept in `C64BASE.CFG` and applies to the form, BROWSE, search conditions and
the conversions in Modify structure. The file itself always holds YYYYMMDD,
the dBASE format, so the setting doesn't change any data.

When typing a date, the parts can be separated by `/`, `.` or `-`, and days
and months can have one digit (`5/6/2001`). Two-digit years mean 2000-2029 for
00-29 and 1930-1999 for 30-99. `YYYY-MM-DD` and `YYYYMMDD` are understood in
any setting. The day is checked against the month, including 29 February in
leap years (not in 1900 or 2100).

### Searching (F7)

The search form is the record form with conditions typed into the fields, as
in Q&A's Retrieve Spec. All filled-in fields must match. SHIFT+RETURN searches,
F7 clears all conditions, RUN/STOP leaves the form unchanged. Results are shown
in the current order (F5 re-sorts them); the title bar turns green and shows
"Found n/m". RUN/STOP (Esc in VICE) leaves the results and shows all records
again; searching with an empty form does the same.

| Condition | Meaning |
|---|---|
| `Smith` | equal (not case-sensitive) |
| `Sm..`  `..ith`  `..mit..` | `..` stands for any characters, `?` for one character |
| `>1000`  `<=5`  `>=M` | comparisons (numbers, dates, text) |
| `100..500`  `1/1/1985..31/12/1989` | ranges for numbers and dates (dates in the date order); for text use `>=A..<=M` |
| `=` | field is empty |
| `/x` | NOT x, e.g. `/New Zealand` |
| `a;b` | a OR b, e.g. `UK;Ireland` |
| `Y` / `N` | logical fields |

Changes stay in memory until F6 (an `*` after the file name shows there are
unsaved ones). How F6 saves depends on where the table is:

- **On a Commodore disk** (a real 1541/1571/1581, or a `.d64`/`.d71`/`.d81`
  image on Pi1541, SD2IEC or in VICE) the file is **updated in place**: the
  program finds the file's blocks through the directory and rewrites only the
  blocks that hold changed records, using the drive's block commands
  (`U1`/`B-P`/`U2`). New records are added with the DOS append mode, and the
  record count in the header is changed last, so the file is a valid table at
  every step. Saving is quick, needs no free space beyond the new records, and
  keeps search results. The message ends in "(changes written in place)".
- **Anywhere else** (files on an SD2IEC card or in a VICE host folder, CMD
  partitions) a complete new file is written to `DBFSAVE.TMP` first, and it
  replaces the original only once it has been written completely. A full disk
  never damages the table, but the drive needs free space for a second copy.
  If part of the old file can't be read, it stays and the save fails.
  The same happens for P Pack, and when more than 1,024 records of a table in
  RAM have been changed.

For `data/big.dbf` (5,000 records, 260 KB) in VICE without the slow bus emulation, one changed
record takes 0.4 to 11 seconds to save on a `.d81` (the drive has to follow the file's blocks up to
the record) and 32 seconds in a host folder.

Saving to another drive (F8, S) always writes a complete file there and
carries on with that copy. The table keeps its original date (the C64 has no
clock). The index is saved after every save, and rebuilt when record numbers
changed.

### Big tables

A small table's index is kept in RAM (up to about 500 records). A bigger
table's index stays in its `.64X` file and is read 64 entries at a time, so
tables can have up to 65,000 records. On a drive with the `P` command (SD2IEC,
and probably CMD drives and the Ultimate's IEC drive) Find and index order
read only what they need. Drives without it (stock 1541/1571/1581, disk
images on Pi1541) can only reach a place in a file by reading from the start,
so there a big table opens in natural order. F5 still switches to index order.

- **Building** the index of a big table takes minutes, so it isn't done when the table is
  opened, but the first time you press F5 (RUN/STOP cancels). Every record is read once
  and sorted in runs of about 540, which are merged through temporary files (`DBFIXA0`,
  ...) on the table's drive, up to 8 at a time, or as many as the drive can have open.
  The drive needs room for about twice the index's size (12 bytes per record) while this
  runs. If it's interrupted, the temporary files are removed the next time. The 5,000 records
  of `data/big.dbf` take about 80 seconds from a VICE folder without the slow bus
  emulation; 700 records on a (emulated) stock 1541 take about 3 minutes.
- **Going back** without the `P` command: the records around the current one are kept in
  the part of the work buffer that isn't used for changes, so only one page in three or four
  has to read the file from the start. A page in index order is read in one sweep through
  the file. A page is not drawn to the end if you press the next key already.
- **Editing**: until you save, a record whose indexed field you change keeps
  its place in index order, and new records are listed after the others (in
  the order they were added). Find doesn't see the new values yet.
- **Saving** writes the changes to the table as usual, then merges them into
  the index file (it reads the old one and writes a new one, so it takes a
  little while for a big table). Saving to another drive, P Pack, or changing
  more records than can be noted (about 70-300, depending on the record size)
  builds the index again instead.

The title bar shows how records are being read: **RAM** (the whole table fits
in the work buffer, the part of the 7 KB pool the index doesn't need: fast
on any drive, and records can be added until the buffer is full), **SEEK** (drive accepts the `P` position command on ordinary files,
which SD2IEC and CMD drives should; not yet tested on real hardware) or
**DISK** (stock 1541, Pi1541, disk images: reads forward, re-opens to go
backward, so it is slow for big tables). For tables that don't fit in RAM the
work buffer holds the changed and added records instead (about 70 of the
sample's size); when it fills up the app asks you to save first.

Copying files from a PC: `.DBF` files go onto a `.d64` as PRG files (e.g.
`c1541 x.d64 -write CUSTOMER.DBF customer.dbf`), or straight onto an SD2IEC card.
In VICE's "host directory" drive mode any file name works when picked from the
list; only the built-in default `CUSTOMER.DBF` (unshifted, so `customer.dbf` to
VICE) needs a lower-case host name on case-sensitive systems such as Linux.

In VS Code, F5 ("Launch Vice") builds with VS64 and gives VICE your `data/`
folder as drive 8 and `build/` (where the overlay files are written) as drive 9. For big tables, put a
disk image in drive 8 instead (saving is much quicker), but don't keep it in `build/`: VS64
can empty that folder. Builds must be optimised: `project-config.json` uses the
debug preset with `"compilerFlags": "-O2"` (VS64 passes `-O0 -O2`, the later
one wins). Unoptimised `-O0` and VS64's release preset (`-O3`) produce code too
big for the memory map.

## Memory map

| Address | Use |
|---|---|
| `$0400-$07FF` | `CBCMD`'s command line, history and working buffers (the C64's own text screen, unused by the 80 column display) |
| `$0801-$087F` | start-up code |
| `$0880-$68FF` | resident program (code, data, bss, 0.6K stack); some 40 bytes still free |
| `$0400-$07FF` | (also) the file picker's list |
| `$6900-$ABFF` | overlay slot (16.75 KB): `CBFILE`, `CBSEARCH`, `CBSTRUCT`, `CBCMD`, `CBFORM` or `CBFONT`, loaded when needed (`CBCMD` has its own stack in `$A740-$ABFF`; `CBSTRUCT` keeps its field list and a record buffer in `$A580-$ABFF`, `CBFORM` its design and `CBSEARCH` its matches in `$A400-$ABFF`) |
| `$AC00-$CBFF` | search conditions + 7 KB pool shared by the index (a small table's index, or a big one's window and notes) and the table work buffer (the rest) |
| `$CC00-$CFE7` | Soft80 colour matrix |
| `$D000-$D7FF` | RAM under the I/O chips: search results (up to 1,024 matches) |
| `$D800-$DBFF` | RAM under the I/O chips: the table's form (fields, labels, boxes) |
| `$DC00-$DFFF` | RAM under the I/O chips: the font (copied from `CBFONT` at start-up) |
| `$E000-$FF3F` | Soft80 bitmap, in the RAM under the KERNAL ROM |

BASIC ROM is switched off by `main()` while the program runs, so the RAM under it can be used.

### Overlays

New features go into overlays so the resident program doesn't grow. An overlay
is code placed in its own section (see `src/app.h`); the linker writes it to a
separate file that `use_overlay()` loads into the overlay slot. Each overlay
starts with a build stamp, so a file left over from an older build is refused
instead of crashing. Rules: only resident code calls `use_overlay()`, and an
overlay never calls code in another overlay. Locals of overlay functions live
in the resident program's static stack frames, so keep them small. After a
build, `python3 tools/checkcalls.py` lists any resident code that calls into
the overlay slot other than through the declared entry points (that crashes:
e.g. a library function moved into an overlay that resident code still uses).

## Using the libraries in other programs

Add `-i=<path to c64base>/lib` (or `"includes"` in VS64) and include
`<soft80/soft80.h>` / `<dbf/dbf.h>`; each header pulls in its own `.cpp` with
`#pragma compile`, so nothing else needs listing. They don't depend on each
other or on the app.

**soft80**: `Soft80::Console::init()`, `print_at`, `print_field`,
`set_attr`, `draw_box`, `putc`/`puts` with scrolling, `get_key` (returns ASCII
plus `KEY_*` codes for cursor/function keys), and `input()` (a line editor).
Text is CP437, so ASCII/DOS data shows as is; the 256-glyph font takes 1 KB (two 4-pixel glyphs per byte). Colour is per 8x8 cell = two
text columns: start coloured areas on an even column with an even width. The
program must keep `$CC00-$CFFF` and `$E000-$FFFF` free (end the main region at
`0xcc00`). Change `SOFT80_SCREEN` / `SOFT80_BITMAP` to move it. The font is
normally part of the program; with `SOFT80_FONT_ADDR` defined (this app uses
`0xDC00`, under the I/O chips) the program copies it there with
`Console::load_font()` instead, which saves 1 KB. Oscar64 compiles the
library's source without the program's `#define`s, so such a program defines
`SOFT80_CUSTOM_BUILD` too and compiles the library from a file of its own that
repeats the options before including `soft80.cpp` (see `src/soft80_build.cpp`).

**dbf**: `Dbf::Table` (`open`, `attach_work_buffer`, `read_record`,
`get_field`, `format_field`, `find_field`; editing with `set_field_text`,
`set_deleted`, `new_record`, `write_record`; `save(device, pack)`;
structure with `create`, `restructure`, `Dbf::check_field`,
`Dbf::record_length`) and `Dbf::Index` (`build_file`, `save`, `load`,
`find`, `rec_no`, `position_of`, `update`; for big tables `set_storage(...,
paged = true)`, `build_big` and `prepare_save` before saving). Uses only KERNAL I/O, so it should also work on Oscar64's C128 and
Plus/4 targets (untested). Its rarely used parts (open, save, index
build/load/save) are in the sections `dbf_fcode`/`dbf_fdata`, and the
structure functions and `build_big` in `dbf_scode`/`dbf_sdata`. The program must place them in
a region: its main region, or overlays as this app does. Limits are `#define`s in `dbf.h` (`DBF_MAX_FIELDS`,
`DBF_MAX_RECORD`, `DBF_KEY_LEN`, logical file numbers).

```cpp
static Dbf::Table t;
static Dbf::IndexEntry mem[500];
static Dbf::Index idx(mem, 500);
char value[256];

if (t.open("CUSTOMER.DBF", 8) == Dbf::OK) {
    if (idx.load(t, "CUSTOMER.64X") != Dbf::OK)
        idx.build_file(t, t.find_field("LASTNAME"), "CUSTOMER.64X");
    bool exact;
    word pos = idx.find("SMI", exact);
    t.read_record(idx.rec_no(pos));
    t.format_field(t.find_field("CITY"), value);
}
```

## .64X index format

Little endian. 12-byte header: magic `0x5836` ("6X"), DBF record count, DBF
update date (Y, M, D), field number, key length (10), version (1), entry
count. Then the entries, sorted: 10-byte upper-cased, space-padded key + 2-byte
record number. The characters of a negative number are turned round (`0x3F - c`,
`-` as `0x1F`) so that it sorts before the others. Every record is indexed, including ones marked as deleted. An
index with another version, or whose record count or date doesn't match the `.DBF`, is stale
and rebuilt. Big and small tables use the same format.

## Not done yet

- Fast random access to big tables on drives without the `P` command (stock
  1541/1581, Pi1541): possible with the drive's block commands, which the
  in-place save already uses.
- Big-table support is tested in VICE (1581 with true drive emulation, host
  folders with and without an emulated SD2IEC `P` command), not yet on real
  hardware.
- Today's date for the DBF header (the C64 has no clock; the file's date is kept).
- Memo (`.DBT`) contents, more than 19 fields on the form, horizontal
  scrolling in BROWSE.
- Find only upper-cases A-Z, so accented first letters (Müller) need to be typed
  exactly as stored.
- Searching a large table reads it once from start to end, then goes through
  the index once to put the matches in order: minutes on a stock 1541.
- Saving in place is tested in VICE (drive emulation and virtual drives, d64/d81);
  not yet on real drives, Pi1541 or SD2IEC with a mounted disk image.
- Memory: the resident program has only a few bytes left (functions' local
  variables live there too), `CBFILE` 0.15 KB and `CBCMD` 0.4 KB; `CBSTRUCT` has
  4.5 KB, `CBFORM` 6 KB and `CBSEARCH` 7 KB (`tools/memory.py`
  shows it after a build). New features should go into overlays and keep their
  locals small.
- One index per table, on one field.
- Forms: no colours, `PICTURE` templates other than `@S`, `VALID`/`RANGE`,
  calculated fields or several pages; a form is read from the table's own
  drive (after saving to another drive, copy the `.FMT` too). Field
  highlights that start on an odd column share a colour cell with the
  character before them.
- Changing a structure copies the whole table; for a big table on a stock 1541
  that takes a while.
- Dot prompt: no LOCATE/CONTINUE, SKIP, WHILE, date arithmetic (`date + 30`),
  memory variables, SET commands, INDEX ON, reports or LOWER/AT/SPACE/ROUND...
  (left out for lack of room).
- Oscar64 (git version used here) can miscompile a test of a pointer against
  null in a `return` (`return !p;`): `ovl_cmd.cpp` uses flags instead.

## How this was made

C64 BASE is my idea: I wanted dBASE and Q&A on a C64, in 80 columns. I decided what it
should do and how it should work, and tried it out at every step. Most of the code and
documentation was written by Claude, Anthropic's AI model, working to my direction.

You don't have to take its quality on trust. The source is all here, with comments, and
`./build.sh test` runs over 140,000 checks, then uses the finished program in VICE. So far
it has only been tested in VICE, not on real hardware: [docs/REALC64.md](docs/REALC64.md) is a checklist for who has one. If something doesn't work, please
open an issue.

It builds on the work of others: the [Oscar64](https://github.com/drmortalwombat/oscar64)
compiler, and the "soft80" character set from cc65 by Groepaz/Hitmen.

Xander

## Licence

The source, including the soft80 and dbf libraries, is under the
[MIT license](LICENSE). The font's letters, digits and punctuation come from
cc65's "soft80" charset (Groepaz/Hitmen, zlib license). The ready-to-run `.prg`,
`.d64`, `.d81` and `.zip` files contain parts of the Oscar64 runtime library, which
its author allows without any requirements. See [THIRD-PARTY.md](THIRD-PARTY.md).
