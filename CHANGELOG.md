# Changes

## 0.9.1 - December 2026

Better documents. The program works as in 0.9, and your tables and forms can stay as they are.

- `docs/REALC64.md`, also in the zip: a checklist for who tries C64 BASE on a real C64
- The manual and the README: mistakes corrected, and pictures in the README
- The version is no longer in the top line, where a longer one has no room. It is on the start screen and the command line

## 0.9 - December 2026

The first public version. It is called 0.9 because it has not run on a real C64 yet.

- Opens and saves standard dBASE III `.DBF` files: the same file works on the C64 and in LibreOffice, Excel or Python
- 80 columns, on a stock C64 without memory expansion
- Form and list views, find, a Q&A style search, a dBASE style command line
- A form designer, which reads and writes dBASE `.FMT` files
- New tables, changing the fields of a table, CSV export and printing
- Tables up to 65,000 records (tested with 5,000)
- Runs from a `.d64`, a `.d81` or a folder on an SD card

**What to know**

- Only tested in VICE. Tests on a real 1541, 1571, 1581, SD2IEC, Pi1541 or Ultimate are very welcome
- Big tables are slow on a stock 1541
- Memo fields can't be read, and there are no reports or labels yet
