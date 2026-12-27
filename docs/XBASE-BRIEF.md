# Brief: a Clipper Summer '87 style language for the C64

Written 24 December 2026, to start a new conversation with. This is an idea with a proposed design:
nothing has been built, and the design may change. No name has been chosen.

## The goal

Let people write C64 programs in the language of dBASE III and Clipper Summer '87. For business
programs it is far better suited than BASIC: tables, indexes, forms and checked input are part of
the language. Xander would also like people to write games with it.

It is a project of its own, not a new part of C64 BASE. It can use its libraries.

## Proposed design

    on a PC or Mac                                on the C64

    PROG.PRG  -->  compiler  -->  p-code file  -->  runtime: runs the p-code
    (source)                      + disk image      + dbf and soft80 libraries

- **Compiler on the PC or Mac.** No compiler or editor has to fit on the C64. Clipper worked in a similar
  way: compiled to p-code, joined with a runtime.
- **P-code**: compact, and can be loaded from disk in pieces, or kept in an REU when there is one.
- **Language**: Summer '87, not Clipper 5: no code blocks, objects or preprocessor.

A `.PRG` is Clipper source on a PC and a program on the C64. That needs a naming rule.

## A first version of the language (to discuss)

- `IF/ELSEIF`, `DO CASE`, `DO WHILE`, `FOR/NEXT`, `PROCEDURE`, `FUNCTION`, `PRIVATE`, `PUBLIC`,
  `PARAMETERS`, `DECLARE` (arrays with one dimension)
- `USE`, `SEEK`, `SKIP`, `GO`, `APPEND BLANK`, `REPLACE`, `DELETE`, `EOF()`, `FOUND()`, `INDEX ON` a field
- `@ SAY ... GET ... PICTURE ... VALID`, `READ`, `@ ... BOX`, `@ PROMPT` / `MENU TO`, `INKEY()`, `SETKEY`
- The common functions for text, numbers and dates
- Later: `DBEDIT()`, `ACHOICE()`, several work areas and `SET RELATION`, `SAVE/RESTORE SCREEN`, reports

Check every item against Summer '87 documentation: this list is from memory.

## What can be reused from C64 BASE

| Part | Use |
|---|---|
| `lib/dbf` | tables and `.64X` indexes, standard `.DBF` files, safe saving |
| `lib/soft80` | 80 column text, boxes, keyboard, a line editor (a start for `GET`) |
| `src/ovl_cmd.cpp` | example of a parser and evaluator for dBASE expressions; exact decimal numbers without floating point |
| `src/ovl_form.cpp`, the `.FMT` reader in `src/ovl_file.cpp` | `@ SAY/GET` and boxes on the screen |
| `src/app.h`, `load_overlay()` in `src/main.cpp` | loading code from disk in pieces |
| `tests/` | unit tests in Oscar64's emulator, whole-program tests in VICE |

Read `docs/ARCHITECTURE.md` and `CLAUDE.md` first, above all the Oscar64 pitfalls.

## The hard parts

1. **Memory.** C64 BASE has 17 bytes of resident memory left, so the runtime needs a memory map of its
   own. The picture and colours of the 80 column screen alone take 9 KB, an open table over 2 KB.
2. **Variables** change type and size while the program runs. Strings need memory management that
   is quick at 1 MHz.
3. **`lib/dbf` was made for one table** with changes kept in memory until saved, and its index uses one
   field and 10 characters. Clipper programs expect several work areas, indexes on expressions, and
   changes that reach the disk by themselves.
4. **Numbers.** Clipper has floating point; C64 BASE has exact decimals with a limited range. Choose one.
5. **Compatibility.** Publish a list of what works. Never claim that any Clipper program runs.
6. **Licence.** Oscar64's runtime is GPL 3, with no exception that we know of. A runtime built with it is GPL 3
   too, and it would be delivered with **every program people write**. Find out early what that means for
   them; ask Oscar64's author about an exception, or write the runtime with something else.

## Games

P-code suits adventures, strategy, card, trading and management games, with tables for rooms, items
and high scores. It is too slow by itself for fast action. New commands for sprites, sound and joystick
can do the heavy work in machine code. Games also want a 40 column mode: the 80 column text is drawn
on a bitmap, which is slower and takes more memory.

## First step: a small test

Before the full language, show that it can work. Compile and run one page of source: a menu, an entry form with
`VALID`, and a `DO WHILE .NOT. EOF()` loop over `customer.dbf`. Then measure:

- memory left for the user's program and variables
- p-code instructions per second, and the same loop in BASIC V2 for comparison
- time to load, and to show and leave a form

Decide after that whether to go on, and with which parts of the language.

## Questions to answer first

1. Business programs first and games later, or both from the start?
2. What should the compiler be written in? Python is easy to install and change; C++ gives one file to download.
3. How close to Summer '87: could the same source also be compiled on a PC with
   [Harbour](https://harbour.github.io) (free, Clipper compatible)? That would make testing much
   easier: run the same program on both and compare.
4. A name. "Clipper" was a commercial product, so not that. "xBase" is the usual word for the language family.
5. A stock C64 only, or also programs that need an REU?
6. Does anything like this exist for the C64 already? Search first.

## Working with Xander

He builds with F5 in VS Code (VS64, Oscar64, VICE 3.10) on a Mac, tests in VICE, commits and pushes himself, and
wants plain, short text. Ask before downloading anything. Don't delete his files.
