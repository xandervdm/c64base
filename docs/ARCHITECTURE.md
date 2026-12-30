# How C64 BASE works

A guide for people who want to read or change the source. You should know some C++;
you don't need to know the C64. The details are in the comments of the source files:
this guide gives you the picture they fit into.

- [The problem, and the three ideas that solve it](#the-problem-and-the-three-ideas-that-solve-it)
- [The C64 in five minutes](#the-c64-in-five-minutes)
- [Which file does what](#which-file-does-what)
- [Memory](#memory)
- [Overlays](#overlays)
- [What happens when ...](#what-happens-when-)
- [How to ...](#how-to-)
- [Techniques you can borrow](#techniques-you-can-borrow)
- [Traps](#traps)
- [Words](#words)

## The problem, and the three ideas that solve it

The C64 has 64 KB of memory, a 1 MHz processor, a 40 column screen, and a disk drive
that reads about 400 bytes per second. We want 80 columns, tables bigger than the
memory, and more program than fits.

1. **Draw the text ourselves.** In the C64's graphics mode, characters 4 dots wide give
   80 columns. That is `lib/soft80`.
2. **Leave the table on the disk.** Memory only holds what has changed, and a small table
   as a whole. Nothing is written until the user saves. That is `lib/dbf`.
3. **Load parts of the program when they are needed.** One part is always there, six
   others take turns in the same place. These are the *overlays*.

## The C64 in five minutes

**Memory** goes from `$0000` to `$FFFF` (`$` means hexadecimal). Parts of it are there
twice: the ROMs with BASIC (`$A000`) and the operating system, called the *KERNAL*
(`$E000`), and the I/O chips (`$D000`) lie "over" RAM with the same addresses. A register
at address 1 switches them on and off. The program uses the RAM below all three.

**Video.** The *VIC* chip reads the picture from memory. Our picture has 320 x 200 dots
(8,000 bytes) and one byte of colour, foreground and background, for each block of 8 x 8
dots. So **two characters next to each other share their colours**. That is why coloured
fields begin on even columns everywhere in this program.

**Characters.** The C64 has its own code, *PETSCII*, in which upper and lower case are not
where ASCII has them. We use the PC's code page 437 in tables and on the screen, because
dBASE files do. Only file names and the keyboard are PETSCII and must be translated.

**Files.** The drive is a computer of its own at the end of a slow cable. You send it
requests: open a file, read the next byte, or a command such as `S0:NAME` ("scratch", i.e.
delete) on its *command channel*. It answers there with a status such as
`62,FILE NOT FOUND,00,00`. Each open file has a *logical file number* for the KERNAL and a
*secondary address* for the drive; we mostly use the same number for both. A 1541 can have only
about three files open at a time, so files are closed as soon as possible.

**Reading in the middle of a file** is something a 1541 can't do: it reads from the start.
An SD2IEC can (the `P` command). The library finds out and does the best it can.

## Which file does what

Read them in this order:

| | File | |
|---|---|---|
| 1 | `src/app.h` | memory, overlays, shared variables, what each part offers |
| 2 | `src/main.cpp` | the main loop, the form and the list, editing. Start at `main()`, at the end |
| 3 | `lib/dbf/dbf.h` | tables and indexes: what can be done with them |
| 4 | `src/ovl_file.cpp` | opening, saving, forms, the picker, the F8 menu |
| 5 | `lib/dbf/dbf.cpp` | how it is done |
| 6 | `lib/soft80/soft80.cpp` | 80 columns; short, and a good example of fast code for the 6502 |

And when you need them:

| File | |
|---|---|
| `src/ovl_search.cpp` | F7 search, and the CSV export |
| `src/ovl_struct.cpp` | new table, change the structure |
| `src/ovl_form.cpp` | the form designer |
| `src/ovl_cmd.cpp` | the command line: a small language with its own lexer and parser |
| `src/ovl_font.cpp` | what runs once at the start |

```mermaid
flowchart TD
    main["main.cpp<br>always in memory"]
    main --> soft80["lib/soft80<br>screen and keyboard"]
    main --> dbf["lib/dbf<br>tables and indexes"]
    main -->|loads and calls| ovl["one of the overlays<br>CBFILE, CBSEARCH, CBSTRUCT,<br>CBCMD, CBFONT, CBFORM"]
    ovl --> soft80
    ovl --> dbf
    ovl -->|helpers| main
    dbf --> drive[("disk drive")]
```

The two libraries know nothing about the program and can be used in others. The README
says how.

## Memory

    $0400-$07FF   1 KB    buffers of the command line, or the picker's list
    $0880-$68FF  24 KB    the resident program, its variables, and the stack
    $6900-$ABFF  17 KB    the overlay slot
    $AC00-$CBFF   8 KB    search conditions, and the pool: index and table records
    $CC00-$CFFF   1 KB    colours
    $D000-$DFFF   4 KB    below the I/O chips: search result, form, font
    $E000-$FF3F   8 KB    the picture, below the KERNAL

**It is full.** The resident part has some 40 bytes left and `CBFILE` some 150. After
every build, `python3 tools/memory.py` shows what is left. Two consequences you will see
all over the source:

- **Local variables are not on a stack.** Oscar64 gives them fixed addresses, which is
  much faster on this processor, but they take up resident memory. Overlays therefore use
  variables of the file (`static char line[96] = "";`) for anything big. Only functions that
  call themselves use a real stack. That is the command line with its brackets inside brackets, so
  `CBCMD` brings its own stack, and the rest of the program has a very small one.
- **A library function that only one overlay uses is still resident.** That is why some
  overlays have their own little version of `atol` or `strncmp`.

**The pool** (7 KB) is shared by the index and the table. With a small table the whole index
and all records fit, and everything is fast. With a big one, the pool holds a piece of the
index and the records that were changed. `setup_memory()` in `ovl_file.cpp` decides.

## Overlays

All six are compiled to run at `$6900`. `use_overlay(OVL_SEARCH)` loads one, unless it is
there already; then its functions can be called:

```cpp
if (use_overlay(OVL_SEARCH)) cmd_search();
```

The rules:

1. **Only the resident part calls `use_overlay()`.** An overlay that did so would be
   overwritten while it runs.
2. **An overlay never calls another one.** If F8 in `CBFILE` needs the form designer, it
   puts `PEND_FORM` into `pend_cmd` and returns. The main loop loads `CBFORM` and carries on.
3. **Don't keep pointers into an overlay**, not even to a text.

Breaking them crashes the C64, but only at run time. `python3 tools/checkcalls.py` looks for
calls from the resident part into an overlay that aren't one of its entry points in `app.h`.

Every file begins with the date and time of the build. If the resident part finds another
one, it refuses the overlay: the addresses in it would be wrong.

## What happens when ...

### ... you press "cursor down"

`main()` gets `KEY_DOWN`, adds 1 to `pos` and calls `refresh()`. `pos` is a place in the
order shown now. `rec_at(pos)` turns it into a record number, by way of the search result,
the index, or not at all. `table.read_record()` puts that record into `rec_buf`, and
`form_show()` or `browse_update()` shows it.

### ... you edit a record

`edit_record()` takes one field after another: `format_field()` makes the text,
`Console::input()` lets you type, `set_field_text()` checks it and stores it in `rec_buf`. At
the end `write_record()` keeps the record **in memory** and `index.update()` moves it to its
new place. The `*` after the file name appears because `table.modified()` is now true.

### ... you save

`do_save()` calls `Table::save()`, which tries two ways:

```mermaid
flowchart TD
    A["F6"] --> B{"Is it a Commodore disk,<br>and not Pack or another drive?"}
    B -->|yes| C["Change only the blocks<br>with changed records"]
    C --> D["Append new records,<br>then update the number of records"]
    B -->|no| E["Write everything to<br>DBFSAVE.TMP"]
    E --> F{"Written completely?"}
    F -->|yes| G["Delete the old file,<br>rename the new one"]
    F -->|"no, or the old one<br>can't be read"| H["Delete the new file:<br>the old one is untouched"]
```

The first way uses the drive's block commands. The file is a chain of blocks, each with 254 bytes
of the file and the place of the next one: `blk_goto()` follows it to the block wanted, and
`blk_patch()` changes the bytes there. The second is for drives without such blocks, like an SD
card or a folder in VICE. There a table is written completely for a single change, so all of it
goes through `serial_read()` and `serial_write()`, which are as short as possible.

Either way, there is a readable table on the disk at every moment, apart from the short step
between deleting and renaming, when the data is in `DBFSAVE.TMP`. Then the index is written.

### ... you open a big table

Its index has more entries than the memory holds, and making it takes minutes. So the table is
shown in the order of its records, until F5 is pressed. Then the main loop calls `big_index()` in
`CBSTRUCT` (`CBFILE` has no room for it), and `Index::build_big()` sorts as many records as fit,
writes them to a temporary file, and goes on with the next ones. Then it merges these files, up
to eight at once, until one is left, the `.64X` file. From then on the index is
read from that file, 64 entries at a time.

Most drives can't jump to a place in a file. `read_record()` therefore reads many records at once
when going back, into memory that is free as long as there are few changes, and
`browse_update()` reads the records of a page in the order they have in the file.

### ... you search

`run_search()` reads every record and tests it with the conditions. The numbers of those
that match go into a list below the I/O chips, at most 1,024. From then on `total()` and
`rec_at()` use that list, so everything else works the same with a search as without.

## How to ...

### ... build and test

    ./build.sh                        compile, and make a disk image
    python3 tools/checkcalls.py       must say "0 bad calls"
    python3 tools/memory.py           how much memory is left
    ./build.sh run                    start it in VICE
    ./build.sh test                   test everything, see tests/README.md

The unit tests run in Oscar64's own emulator with a drive, a screen and a keyboard that exist only
in memory; then the finished program is tested in VICE. `tools/test/vice.sh` can run it without a
window by hand, type keys and take screenshots.

### ... add a command to the F8 menu

1. Choose an overlay with room. `CBFILE` is full, so take `CBSEARCH`, `CBSTRUCT` or `CBFORM`.
2. Write the function there, say `void cmd_print_labels()`.
3. In `app.h`, add `PEND_LABELS` to the `PEND_` list, and the function to the entry points of
   its overlay, at the end of the file.
4. In `cmd_menu()` in `ovl_file.cpp`: `if (k == 'L') { pend_cmd = PEND_LABELS; return; }`
5. In `main()`, where `pend_cmd` is looked at: load the overlay and call the function.
6. Build, and run both tools above.

### ... add a function to the command line

In `ovl_cmd.cpp`, add its name to `fn_names` and its number to the `F_` list, **at the same
place in both**, and a `case` in `function()`. `F_LEN` is a simple example.

### ... change the colours or the version

Both are in `app.h`: the `COL_` constants, and `APP_VERSION`.

### ... change a character of the font

Edit its drawing in `tools/mkfont.py`, then run `./build.sh font`.

## Techniques you can borrow

If you write your own programs for the C64, you may want to look at how one thing is done, and
leave the rest. The source is under the MIT licence, so take what you need. Most files begin with a
"reading guide", and `lib/soft80/soft80.h` and `lib/dbf/dbf.h` each have a small complete program to
start from.

| To learn how to ... | look at |
|---|---|
| set up the VIC for a bitmap, and use the RAM under the KERNAL | `init()` in `lib/soft80/soft80.cpp` |
| draw text quickly on a bitmap | `put_raw()` and `put_pair()` there |
| turn the C64's keys into ASCII, and make a line editor | `map_key()` and `input()` there |
| call the KERNAL from C++ | `kernal_getin()` there |
| use the RAM under the I/O chips | `ioram_get()` in `src/main.cpp` |
| run a program bigger than the memory | the regions in `src/app.h`, `load_overlay()` in `src/main.cpp` |
| read and write files several times as fast | `take_bytes()` and `serial_write()` in `lib/dbf/dbf.cpp` |
| read the directory of a disk | `read_dir()` in `src/ovl_file.cpp` |
| ask a drive what went wrong | `read_status_on()` in `lib/dbf/dbf.cpp` |
| change bytes in the middle of a file on a disk | `save_in_place()` there |
| replace a file without risking the old one | `write_fmt()` in `src/ovl_form.cpp` |
| read and write dBASE files | `Table::open()` and `write_header()` in `lib/dbf/dbf.cpp` |
| find something in a sorted list | `lower_bound()` there |
| sort more than fits in memory | `build_big()` there |
| compare text with "any characters" in it | `wild()` in `src/ovl_search.cpp` |
| calculate with money, without floating point | `multiply()` and `div10()` in `src/ovl_cmd.cpp` |
| write a small command language | `next()`, `expr()` and `execute()` there |
| draw on a screen without flicker | `compose()` in `src/ovl_form.cpp` |
| test a C64 program automatically | `tests/run.py` and `tests/e2e/vice.py` |

## Traps

- `return !pointer;` can be compiled wrongly by this version of Oscar64. Use a `bool`.
- Oscar64 compiles each source file with only its own `#define`s. The options of the soft80
  library are therefore in `src/soft80_build.cpp` **and** in `app.h`, and must be the same.
- `buf` is used by nearly everyone. Don't expect a text in it to survive a call to
  `message()`, `title_bar()` or anything that shows a record.
- `rec_buf` holds one record. Reading another one throws away unsaved edits in it.
- A static variable without a value in an overlay goes into the resident part: write
  `static byte n = 0;`, not `static byte n;`.
- Without optimisation (`-O0`) the program doesn't fit.
- `read_record()` can fail: a bad sector, a drive switched off. Check it before you change or
  copy the record, or blanks will replace the user's data.

`CLAUDE.md` has more of these, and what was learned about testing.

## Words

| | |
|---|---|
| **bank** | here: the number of an overlay. Elsewhere: a piece of memory that can be switched |
| **block** | 256 bytes on a disk, of which a file uses 254 |
| **browse** | the list view (dBASE's name for it) |
| **BSS** | variables without a starting value; they take no room in the program file |
| **cached** | the whole table is in memory |
| **CP437** | the PC's character set in dBASE's days |
| **device** | drive number, 8 to 11 and up |
| **draw list** | the texts and boxes of a form, as small records one after another |
| **key** | the 10 characters an index sorts by |
| **LFN, SA** | logical file number and secondary address of an open file |
| **pack** | save without the deleted records |
| **paged** | an index that stays in its file |
| **pool** | the memory shared by index and table |
| **position** | place in the order shown now; not the same as the record number |
| **resident** | always in memory |
| **scratch** | delete a file |
| **slot** | overlay slot: where overlays are loaded. Change slot: a changed record in memory. Form slot: a field on a form |
| **spec** | the search conditions (from Q&A's "retrieve spec") |
| **stale** | an index that no longer belongs to the table's contents |
