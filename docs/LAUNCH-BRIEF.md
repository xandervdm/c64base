# Brief: bringing C64 BASE to the retro community

Written 24 December 2026, to start a new conversation with. It says where things stand; nothing
about the launch has been decided, unless it says so here.

## The goal

Put C64 BASE in front of people who enjoy the Commodore 64, so that they use it, test it on real
hardware, and learn from its source. It is a free hobby project: nothing is for sale.

## What it is

A dBASE III and Q&A style database for the C64, in 80 columns, version 0.9.

- Opens and saves standard `.DBF` files: the same file works on the C64 and in LibreOffice, Excel or Python.
- Form and list views, find, Q&A style search, a form designer (dBASE `.FMT` files), a dBASE style
  command line, CSV export, printing.
- Tables up to 65,000 records, with 5,000 tested; the index of a big table stays on the disk.
- Runs from `.d64`, `.d81` or an SD card folder. Needs no memory expansion.
- C++ for the Oscar64 compiler. Commented throughout so that others can learn from it
  (`docs/ARCHITECTURE.md`, "Techniques you can borrow"). Two reusable libraries: `lib/soft80`, `lib/dbf`.
- Tests run every line of the source, then use the finished program in VICE.

Three audiences: people who want to use a database on a C64, C64 programmers (the source and the
two libraries), and people who remember dBASE, Clipper or Q&A.

## Where things stand

- Repository: `github.com/xandervdm/c64base`, private. Everything is committed on the Mac.
- `./build.sh release` makes `build/c64base-0.9.zip`: both disk images, files for an SD card, the
  manual and the licences. Build it again before publishing: the zip in `build/` may be older than
  the last commit.
- Manual (`MANUAL.md` and a PDF) and 16 screenshots (`docs/images`) are ready.

## Say honestly

- **Tested only in VICE, never on real hardware.** The first thing to ask the community for is tests on
  a real 1541, 1571, 1581, SD2IEC, Pi1541, Ultimate and THEC64. SD2IEC's fast positioning (`P`
  command) is the least tested part.
- **Made with Claude.** The README has a section "How this was made", in Xander's voice: his idea and
  decisions, code mostly written by Claude, checkable by source and tests. Some people dislike
  AI-made projects. The approach so far: say it openly and briefly, and let the program and its tests speak.
- Big tables are slow on drives that can't jump to a place in a file. Don't promise speed.
- Memo fields can't be read or edited, and there are no reports or labels yet.

## Rules to keep

- Licences: source MIT, font glyphs zlib (from cc65, by Groepaz/Hitmen), ready-to-run files GPL 3
  because of Oscar64's runtime. See `THIRD-PARTY.md`.
- No GameBase64 data. `data/games.dbf` is our own list. Xander wants to ask the GB64 team for
  permission before anything of theirs is used or downloaded.
- dBASE, Q&A and Clipper are other people's product names: say "in the style of", not that it is one of them.
- Xander posts, pushes and publishes himself.

## Still to decide or do

1. Test on real hardware before the launch, or launch as a 0.9 test version and ask for testers?
2. Make the repository public. Before that: look at the whole history for anything private, decide on
   the full name in `LICENSE` (now "Xander"), and decide whether these briefs should be in it.
3. A GitHub release 0.9 with the zip and notes; issue templates that ask for drive, hardware and version.
4. Where to announce it. Candidates to look into, with their current rules on new members, self-promotion and
   AI-made work: CSDb, Lemon64, Forum64, the C64 and retro groups on Reddit and Facebook, itch.io,
   the Oscar64 project's discussions, retro news sites, YouTube channels and magazines.
5. In what order: probably a few testers first, then the forums, then news sites and video makers.
6. A short video or animated picture: opening the same `.DBF` on the C64 and in Excel is the
   clearest way to show the point.
7. How to handle bug reports and contributions, and how much time to give them.
