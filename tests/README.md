# The tests

    ./build.sh test                     everything (about 10 minutes)
    python3 tests/run.py                the unit tests
    python3 tests/run.py test_index     some of them; -v shows all they print
    python3 tests/e2e/run.py            the finished program in VICE (after a build)
    python3 tests/mutate.py 30          test the tests

## Unit tests: `tests/unit`

Each `test_*.cpp` is a little C64 program. Oscar64 compiles it and runs it in its own
emulator, so this is the same 6502 code as in the real program, without VICE.

The drive, the screen and the keyboard are replaced by ones in memory (`tests/unit/fake`):

- **Two drives** with the commands the program uses, that can be made to fail: switched off at
  any moment, full, write protected, a file that can't be read from some place on. They
  behave like a host folder, an SD2IEC (the `P` command) or a Commodore disk (block commands).
- **A screen** the test can read as text.
- **A keyboard**: `TYPE("{F1}smith{RET}")` types, and the program's own main loop reacts.

`run.py` makes copies of the sources in `build/test` in which the fakes are used. A few tests
need one more change there, such as taking the main loop out of `main()`; it says so if
the source doesn't look as expected any more.

| Test | What it checks |
|---|---|
| `test_dates`, `test_fields` | the dbf library: every date, every kind of value |
| `test_table`, `test_struct` | reading, changing, saving, packing, new structures, on every kind of drive |
| `test_faults` | the same with the drive switched off at **every** place where that is possible, full, protected, unreadable: a complete table must always be left |
| `test_index`, `test_bigindex` | the order of indexes in memory and in a file, against a simple sort |
| `test_merge` | building big indexes on drives with few channels, stopped and switched off; reading ahead |
| `test_corners`, `test_odd`, `test_plain` | the library at its limits; and saving again after the drive went off in the middle, at every place |
| `test_serial` | the fast disk routines in assembler, with a serial bus of our own |
| `test_soft80`, `test_soft80ram` | the screen library, dot by dot, with the font in the program and under the I/O chips |
| `test_edit`, `test_rare`, `test_open`, `test_picker`, `test_save`, `test_pack`, `test_menu`, `test_search`, `test_searchorder`, `test_searchend`, `test_export`, `test_start` | the program, by typing |
| `test_overlay` | loading the parts of the program, starting, leaving |
| `test_bigapp`, `test_bigfile`, `test_growing`, `test_missing`, `test_picklist` | big tables in the program, damaged files, long directories, missing drives |
| `test_expr`, `test_cmd`, `test_change`, `test_listfile`, `test_longlist`, `test_printer`, `test_prompt` | the command line |
| `test_structure`, `test_formread`, `test_designer` | new tables, `.FMT` files, the form designer |
| `test_randomkeys`, `test_randomform` | keys at random. Before every key the screen is compared with one drawn completely, and the index with the table. A different `seed` in the source tries other keys |

Every test also checks that nothing is read from a channel that has ended: a real 1541 can
make the C64 wait for ever then.

### Writing one

    #include "dbftest.h"            // the dbf library alone; "apptest.h" for the program
    #include "makedbf.h"            // tables made byte by byte
    int main() {
        SECTION("what this is about");
        CHECK(1 + 1 == 2);
        EQ(strlen("abc"), 3);       // a number, and what it should be
        STR("abc", "abc");          // the same for texts
        return finish(HANGS);
    }

A test must fit in the C64's memory, with the part of the program it tests. If Oscar64 "cannot
place" something, split the test, or give it less room for files with a line like
`// run.py: -dFD_ARENA=4000 -dPOOL_BYTES_OVERRIDE=1500` at the top.

## The finished program: `tests/e2e`

`run.py` makes a disk, starts it in VICE, types on the C64's keyboard, reads the screen, and
then checks the files with Python: on a `.d64`, a `.d81`, a host folder and an emulated 1541,
with 3,000 records, a bad sector and a full disk. It uses its own VICE settings. Without VICE
it says so and does nothing.

## Coverage: is every line tested?

    OSCAR64=/path/to/patched/oscar64 python3 tests/coverage.py -l

tells which lines of the program no unit test runs. It needs an Oscar64 that writes down what its
emulator executes: apply `oscar64-coverage.patch` to a copy of its source (`patch -p1 <
oscar64-coverage.patch`) and build that. It takes about 9 minutes, as everything is measured three
times (the reasons are in the file).

The unit tests run every line, except the endless loop that follows when `CBFONT` is missing. Up to
three lines can still be listed, whose code the optimiser has merged with identical lines elsewhere:
breaking those on purpose makes a test fail.

That a line is run doesn't mean that its result is checked. For that there is:

## Testing the tests

`mutate.py` makes small mistakes in the program on purpose, one at a time, and looks whether
a test notices. What nobody notices is harmless, or shows what is missing here.
