# C64 BASE user manual

*Version 0.9.1*

![The start screen](docs/images/start.png)

C64 BASE is a database for the Commodore 64 with an 80 column screen. Use it for
addresses, a collection, a club's members, stock, or anything else that fits in a
table. It stores tables in the standard dBASE III format (`.DBF`), so you can open them
on a PC in LibreOffice, Excel and many other programs, and take them back to the C64.

> **Version 0.9.1 is a test version.** It has been tested in the VICE emulator, but not yet
> on a real C64 or with a real disk drive. Work on copies of tables you care about.

**Contents**

1. [Getting started](#1-getting-started)
2. [The screen](#2-the-screen)
3. [Your first table, step by step](#3-your-first-table-step-by-step)
4. [Looking through records](#4-looking-through-records)
5. [Adding, changing and deleting](#5-adding-changing-and-deleting)
6. [Saving](#6-saving)
7. [Order and Find](#7-order-and-find)
8. [Searching](#8-searching)
9. [Tables: open, new, change](#9-tables-open-new-change)
10. [Your own form](#10-your-own-form)
11. [The command line](#11-the-command-line)
12. [To and from a PC, and printing](#12-to-and-from-a-pc-and-printing)
13. [Big tables](#13-big-tables)
14. [When something goes wrong](#14-when-something-goes-wrong)
15. [Limits](#15-limits)
16. [All keys at a glance](#16-all-keys-at-a-glance)

## 1. Getting started

### What you need

A C64 or an emulator, and a drive: a 1541, 1571 or 1581, a Pi1541, or an SD2IEC. The drive
number can be 8 to 11.

Do you have a real C64? `REALC64.md`, in the zip and in the folder `docs`, tells what is worth a try.

### From a disk or a disk image

There are two disk images with the same program:

| | |
|---|---|
| `c64base.d64` | for a 1541 or 1571, 170 KB |
| `c64base.d81` | for a 1581, 800 KB. It also has `BIG.DBF`, a table of 5,000 invented people to try |

In an emulator, take the `.d81` if you are going to have big tables. **Make a copy first and work with the copy**, because the
program writes to the disk. Then type:

    LOAD"C64BASE",8
    RUN

### From an SD card

Copy everything in the `sdcard` folder into one folder on the card, and load `C64BASE.PRG`. For
tables of more than a few hundred records, a disk image on the card is the better choice: see
[Saving](#6-saving).

### The files

| File | |
|---|---|
| `C64BASE` | the program |
| `CBFILE` `CBSEARCH` `CBSTRUCT` `CBCMD` `CBFONT` `CBFORM` | parts of the program, loaded when needed |
| `CUSTOMER.DBF`, `COLLECT.DBF`, `GAMES.DBF` | sample tables: customers, a C64 collection, and 64 well-known games |
| `CUSTOMER.FMT` | a form for the first one |

Keep the program and its six parts together, always from the same version, and **leave the
disk in the drive**. Loading a part takes a while on a 1541; the message line shows how far
it is. The program adds a small file, `C64BASE.CFG`, in which it remembers the table you
opened last.

### In the VICE emulator

RUN/STOP is the Esc key. F2, F4, F6 and F8 usually work as they are; on a real C64 they are SHIFT
with F1, F3, F5 and F7. If SHIFT+RETURN or other keys don't do what you expect, look at the
keyboard settings of VICE.

## 2. The screen

The first start opens the sample table with 40 customers.

![A record on its form](docs/images/form.png)

**The top line** shows, from left to right:

| | |
|---|---|
| `C64 BASE` | the program. Its version is on the start screen, and on the command line (chapter 11) |
| `customer.dbf` | the table. A `*` after the name: there are changes you haven't saved |
| `Rec 35/40` | this is record number 35 of 40 |
| `Sort LASTNAME` | the records are sorted by this field; `natural`: by record number |
| `RAM` | the whole table is in memory, which is fast. `SEEK` and `DISK`: see [Big tables](#13-big-tables) |
| `FORM` | the view, or `NEW` or `DELETED` for a record |

**The line above the keys** is for messages and questions. **The bottom line** shows the keys.

Two words you will meet everywhere: a **record** is one card of the card index, here one
customer. A **field** is one entry on the card, for example CITY.

## 3. Your first table, step by step

Let's make a table for a games collection. It takes about ten minutes, and you will have used
most of the program.

**1. Name it.** Press **F8**, then **N**. Type `games` and press RETURN.

**2. Describe the fields.** Press RETURN on the empty row, then answer the questions for each
field: name, type, width. RETURN alone keeps what is offered. After the last question the
next field begins.

| Name | Type | Width | Decimals | |
|---|---|---|---|---|
| TITLE | C | 24 | | text |
| GENRE | C | 10 | | text |
| YEAR | N | 4 | 0 | number |
| BOUGHT | D | | | date |
| PRICE | N | 7 | 2 | number with cents |
| WORKS | L | | | yes or no |

When it asks for a seventh name, press RETURN without typing anything.

![The fields of the new table](docs/images/structure.png)

**3. Save the structure** with **F6**. The table is there, and it is empty.

**4. Add a record.** Press **F2** and fill in the fields. RETURN goes to the next one. Dates can
be typed short: `14/2/2020`. After the last field the record is kept.

![Adding a record](docs/images/new-record.png)

Add three or four more the same way.

**5. Save.** Press **F6**, then RETURN. Until you do this, new records are only in memory!

**6. See them as a list.** Press **F3**. They are sorted by title. F3 again goes back to the form.

![The games as a list](docs/images/games-list.png)

**7. Search.** Press **F7**, move down to YEAR, type `1985`, and press **SHIFT+RETURN**. Now you see
only the games of that year. RUN/STOP shows all of them again.

**8. Make it look nice.** Press **F8**, then **F**: this is the form designer.

- Move the cursor to the top row and type `MY GAMES`.
- Move it to row 2, column 4. The message line shows where you are.
- Press **F3**, move down and right until the box is around all fields, and press RETURN.
- Press **F6** to save the form, and RUN/STOP to leave.

![Drawing a box in the designer](docs/images/designer.png)

And this is your own form:

![The finished form](docs/images/games-form.png)

## 4. Looking through records

| Key | On the form | In the list |
|---|---|---|
| cursor down, `+` | next record | next record |
| cursor up, `-` | previous record | previous record |
| cursor right | next record | next page |
| cursor left | previous record | previous page |
| HOME | first record | first record |
| CLR (SHIFT+HOME) | last record | last record |

**F3** switches between the form and the list. The list shows 18 records on a page and as many
fields as fit on the line. RETURN on a record opens it for editing.

![The list](docs/images/list.png)

## 5. Adding, changing and deleting

**F2** adds a record. **RETURN** changes the one you see. While you are typing:

| Key | |
|---|---|
| RETURN, cursor down | next field; after the last one the record is kept |
| cursor up | previous field |
| cursor left, right | move in the text |
| DEL, INST | delete a character, insert a blank |
| HOME, CLR | to the beginning of the field, empty the field |
| **SHIFT+RETURN** | keep the record now |
| **RUN/STOP** | forget the changes |

What you type is checked when you leave a field. If it can't be right, a message tells you
why, and you can correct it:

![A wrong value](docs/images/invalid.png)

- **Numbers**: digits, with a `.` for decimals and a `-` in front if negative.
- **Dates**: as `14/2/2020`, `14.2.2020` or `14-2-20`. Years with two digits mean 1930 to
  2029. The 31st of April and the like are not accepted. **F8, D** changes the order to
  month/day/year or year-month-day.
- **Yes/no fields**: `Y` or `N`.

**F4** marks a record as deleted, and F4 again takes the mark off.

![A record marked as deleted](docs/images/deleted.png)

Marked records stay in the table, with a `*` in the list, until you **pack** it: **F8, P** removes
them for good and saves the table. There is no way back after that.

## 6. Saving

**Changes are only in memory until you press F6.** It asks for the drive; RETURN takes the same one
again. If you quit or open another table with unsaved changes, the program asks what to do
with them. If you switch the computer off, they are lost.

**F8, S** saves the table to another drive, for example `9`. You then go on working with that
copy.

The program takes care that a full disk or an error can't destroy your table:

- On Commodore disks and disk images it only changes the parts of the file that need it, in
  an order that keeps the table readable all the time.
- Everywhere else, and when packing, it writes a complete new file first and deletes the
  old one only when that has worked. So there must be room for a second copy.

**So keep big tables on a disk or in a disk image**, preferably a `.d81`, and not as a loose file on
an SD card or in a folder of an emulator. With 5,000 records in VICE, saving one changed record
takes up to 11 seconds on a `.d81`, and half a minute in a folder. A real drive is slower.

The message tells you which way it was done: "changes written in place" is the quick one.

If the message line says that there is no room for more changes, save, then carry on.

## 7. Order and Find

An **index** keeps the records sorted by one field. The program makes one when you first open a
table: on the first text field with NAME in its name, otherwise on the first field. It is
kept in a file with the ending `.64X`, which you can delete at any time: it will be made
again.

**F5** (`Sort` in the bottom line) switches between index order and the order in which the records were added.

**F8, I** chooses another field. The cursor keys go through the fields, RETURN makes the index, and
RUN/STOP leaves everything as it was. Save your changes first.

![Choosing the index field](docs/images/index.png)

**F1 Find** jumps to a value of the index field:

| Field | Type |
|---|---|
| text | the first letters, for example `lon` for London; capitals don't matter |
| number | the number |
| date | the date, or only the year |
| yes/no | `Y` or `N` |

If there is no such record, you get the next one in the order.

Good to know:

- Only the first 10 characters of a text are sorted. Of a number, the last 10 count, so numbers
  that need more than 10 characters, sign and point included, can be in the wrong place.
- Memo fields and number fields more than 14 wide can't be chosen.
- After you change the fields of a table (F8, M), the index is on the usual field again.

## 8. Searching

Find goes to one record. **F7 Search** picks out all records that match what you ask for.

An empty form appears. Type conditions into one or more fields. **All** of them must be true.
SHIFT+RETURN starts the search, F7 clears the conditions, RUN/STOP leaves.

![Customers in the UK or Ireland with a balance over 500](docs/images/search.png)

| Type | It finds |
|---|---|
| `Smith` | exactly Smith |
| `Sm..` | what begins with Sm |
| `..son` | what ends in son |
| `..mit..` | what contains mit |
| `Sm?th` | `?` is any one letter: Smith, Smyth |
| `>1000` `>=1000` `<5` `<=5` | more, at least, less, at most |
| `100..500` | from 100 to 500; for numbers and dates |
| `1/1/1985..31/12/1989` | the same with dates |
| `>=A..<=M` | from A to M, for text |
| `UK;Ireland` | the one or the other |
| `/UK` | anything but UK |
| `=` | nothing in this field |
| `Y` or `N` | for yes/no fields |

Capitals don't matter. Accented letters must be typed as they are in the table.

![The result](docs/images/search-result.png)

While you see a result, the top line is green and says how many records were found. You can edit
them, look at them as a list, export or print them. **RUN/STOP** shows all records again. **F7** brings
back your conditions, so that you can change them.

A result can hold 1,024 records. If there are more, the program says so and shows the first ones.

## 9. Tables: open, new, change

**F8** shows the menu. Press the letter:

![The F8 menu](docs/images/menu.png)

| | |
|---|---|
| **O** | open another table |
| **N** | make a new table |
| **M** | change the fields of this table |
| **F** | design its form (chapter 10) |
| **I** | choose the index field (chapter 7) |
| **P** | pack: remove the deleted records (chapter 5) |
| **S** | save to another drive (chapter 6) |
| **X** | export to a CSV file (chapter 12) |
| **D** | change how dates are written (chapter 5) |

### Open

![Choosing a table](docs/images/picker.png)

Choose with the cursor keys and RETURN. **D** goes to the next drive, 8 to 11. **T** lets you type a
name, also with a drive: `9:games.dbf`.

### New

Type a name without the ending, or `9:games` for drive 9. Then describe the fields, as in
chapter 3.

| Type | For | Width |
|---|---|---|
| C | text | 1 to 254 characters |
| N | numbers | 1 to 19, with sign and point; up to 15 decimals |
| D | dates | always 8 |
| L | yes or no | always 1 |

Field names have up to 10 letters, digits or `_`, and begin with a letter. Make text fields as wide
as the longest text you expect: every record takes the full width on the disk.

| Key | |
|---|---|
| RETURN | edit the field; on the empty row, add fields |
| F1 | insert a field here |
| F4 | remove the field |
| F6 | save |
| RUN/STOP | leave without saving |

### Change the fields

**F8, M** shows the fields of the table in the same way. You can rename, widen, insert and remove
them. The right side shows what each one was before. With F6 the whole table is rewritten:

- Renamed fields keep their contents.
- **The contents of removed fields are lost.**
- Text that is too long for a narrower field is cut, and numbers that don't fit are cleared.
  The program tells you how many values that were.

Save your changes first, and keep a copy of the table. There must be room for a second copy
on the disk.

## 10. Your own form

Every table can have its own form. Without one, the fields are simply listed one below the other.
**F8, F** opens the designer. It shows the form as it will look, with the field names in grey.

**Text**: move the cursor, and type. DEL deletes.

**Everything else**:

| Key | |
|---|---|
| RETURN on a field or a text | pick it up; move it with the cursor keys; RETURN puts it down |
| `+` `-` while you carry a field | make it wider or narrower |
| RETURN on a side of a box | move the box |
| RETURN on a corner of a box | change its size |
| F1 | add a field: choose it with F1 or the cursor keys, RETURN puts it at the cursor |
| F3 | draw a box: move to the opposite corner, RETURN. F3 again for double lines |
| F4 | remove the field, text or box at the cursor |
| F6 | save |
| F7 | begin again with the automatic form |
| F8 | delete the form |
| RUN/STOP | leave |

While you are carrying or drawing something, RUN/STOP puts it back as it was.

Tips:

- A box one row high, or one column wide, is a line.
- Begin fields on an even column. On an odd one, the character in front of the field gets
  its colour too.
- A field narrower than its contents scrolls while you type.
- When you edit a record, the fields come in the order in which you put them on the form.
- You can leave fields out. They stay in the table, and you see them in the list.

The form is a dBASE format file with the ending `.FMT`, next to the table. If a form made on a PC
has things in it that C64 BASE can't show, the designer warns you before it saves over them.

## 11. The command line

Press **`.`** (the full stop, `DOT` in the bottom line) for a command line like the "dot prompt" of dBASE III. It is
the quickest way to list, add up, or change many records at once.

![Some commands](docs/images/command-line.png)

Cursor up brings back the last two commands. RUN/STOP or `QUIT` leaves. Capitals don't matter, and
commands can be shortened to four letters. A command can have 78 characters.

### Examples

For the sample table of customers:

    LIST LASTNAME, CITY, BALANCE FOR BALANCE > 5000
    LIST LASTNAME, PHONE FOR COUNTRY = "UK" .OR. COUNTRY = "Ireland"
    COUNT FOR ACTIVE
    COUNT FOR SINCE >= CTOD("1/1/1987")
    SUM BALANCE FOR CITY = "Wellington"
    REPLACE ALL BALANCE WITH BALANCE * 1.1
    REPLACE CITY WITH "Lower Hutt" FOR CITY = "Hutt"
    DELETE FOR YEAR(SINCE) < 1985
    ? LASTNAME, BALANCE / 12
    GO TOP

> **Careful with `REPLACE` and `DELETE`:** they can change every record at once, and don't ask.
> But nothing is on the disk until F6. If a command did the wrong thing, open the table again
> (F8, O) and answer **N** when you are asked about saving.

### The commands

| Command | |
|---|---|
| `LIST` | show records: all fields, or what you name after it |
| `DISPLAY` | the same for the current record |
| `REPLACE field WITH value` | change a field; several with commas between |
| `DELETE`, `RECALL` | mark as deleted, take the mark off |
| `COUNT` | count records |
| `SUM value` | add up |
| `GO 12`, `GO TOP`, `GO BOTTOM` | go to a record; the number alone does it too |
| `? value` | show or calculate something |
| `HELP`, `CLEAR`, `QUIT` | |

After `LIST` you can write `OFF` to leave out the record numbers, `TO PRINT` or `TO FILE name`.

### Which records?

| | |
|---|---|
| `ALL` | all of them |
| `NEXT 10` | ten, from the current one |
| `REST` | from the current one to the end |
| `RECORD 7` | number 7 |
| `FOR condition` | only those for which it is true |

If you say nothing, `LIST`, `COUNT` and `SUM` take all records, and the other commands only the
current one, or all if there is a `FOR`. While you see a search result, only its records count.

### Values and conditions

| | |
|---|---|
| text | `"Smith"` or `'Smith'` |
| yes, no | `.T.` `.F.` |
| calculate | `+` `-` `*` `/` and `( )`; `+` also joins texts |
| compare | `=` `<>` `<` `<=` `>` `>=` |
| contains | `"SON" $ LASTNAME` |
| combine | `.AND.` `.OR.` `.NOT.` |

`=` only compares as many letters as there are on the right: `CITY = "Wel"` is true for Wellington.
`==` compares the whole text. Unlike dBASE, C64 BASE doesn't distinguish capitals.

| Function | |
|---|---|
| `UPPER(t)` | in capitals |
| `TRIM(t)` | without the blanks at the end |
| `LEN(t)` | how long |
| `LEFT(t,n)` `RIGHT(t,n)` | the first or last n characters |
| `SUBSTR(t,from,n)` | n characters from a place; the first one is 1 |
| `STR(n,width,decimals)` | number to text |
| `VAL(t)` | text to number |
| `INT(n)` | without decimals |
| `CTOD(t)` `DTOC(d)` | text to date, date to text |
| `YEAR(d)` `MONTH(d)` `DAY(d)` | parts of a date |
| `RECNO()` | the record's number |
| `DELETED()` | is it marked as deleted? |
| `IIF(condition,a,b)` | a if it is true, otherwise b |

Example: `LIST TRIM(FIRSTNAME) + " " + LASTNAME, IIF(BALANCE > 5000, "big", "small")`

Amounts are calculated exactly. The result of `*` has up to four decimals, that of `/` at least two, and
both are rounded. Brackets and functions can be put inside each other up to 8 deep. The
largest amount with two decimals is about 21 million.

## 12. To and from a PC, and printing

### Taking a table to the PC

The `.DBF` file is all you need. Copy it from the SD card, or take it out of the disk image with
a tool such as DirMaster, or c1541, which comes with VICE:

    c1541 c64base.d64 -read customer.dbf CUSTOMER.DBF

LibreOffice Calc opens it directly. If it asks for the character set, choose "Western Europe
(DOS/OS2-437)"; then letters such as ü come out right.

**Or export:** **F8, X** writes a `.CSV` file that any spreadsheet can read. It has the records you see
now, in the same order, without the deleted ones. So you can search first, and export the result.

### Bringing a table to the C64

It must be a dBASE III file. In LibreOffice, use "Save as", dBASE (.dbf). Put it on the SD card, or
into a disk image:

    c1541 mydisk.d64 -write MEMBERS.DBF members.dbf

Then open it with F8, O. Text should use character set 437. The contents of memo fields can't be shown.

### Printing

`LIST ... TO PRINT` prints on a Commodore printer, or one that behaves like it, with number 4.
Accented letters come out as `?`. For anything nicer, export to CSV and print from the PC.

`LIST ... TO FILE name` writes the list to a text file on the table's drive.

## 13. Big tables

A table can have up to 65,000 records. If it doesn't fit in memory, the top line shows how the
program reads it:

| | |
|---|---|
| `RAM` | all in memory |
| `SEEK` | the drive can go straight to a record. An SD2IEC should be able to do that |
| `DISK` | the drive can only read a file from the start: 1541, 1571, 1581, Pi1541 |

With `DISK`, going back or jumping far means that the drive reads the file from the start. The
program keeps the records around you in memory, so most pages come at once, but now and then you
have to wait. If you press a key while a page is being drawn, the program leaves the rest of it and
goes on: hold down the cursor key to go quickly.

**A big table opens in the order in which its records were added.** The index is only made when you
press **F5** for the first time:

- That can take minutes, and on a 1541 much longer. The message line shows how far it is, and
  **RUN/STOP** cancels it.
- There must be room on the disk: about 24 bytes per record.
- After that the index is kept in its file, and F5 switches between the two orders as usual. With
  `DISK`, index order is slower, because the records of a page are all over the file.
- Find (F1) needs the index.

Also good to know:

- Big tables save much faster in a disk image than as a loose file: see [Saving](#6-saving).
- Until you save, new records come last, even in index order, and Find doesn't see new values.
- There is only room for a limited number of changes. The program says when it is time to save.

## 14. When something goes wrong

| Message | What to do |
|---|---|
| `CBFONT IS MISSING` | the program's files are not all on the disk: copy all of them again |
| `... not found on drives 8-11` | put the program disk back in the drive |
| `... is from a different build` | the files are from different versions: copy all of them again |
| `Cannot open: 62,FILE NOT FOUND` | the table isn't on that disk |
| `Not a dBASE III file` | on the PC, save it as dBASE III or IV without memo fields |
| `Record too long or too many fields` | see [Limits](#15-limits) |
| `Save failed: 72,DISK FULL` | your changes are still in memory. Save to another drive with F8, S |
| `Save failed: PART OF THE FILE IS UNREADABLE` or `23,READ ERROR` | the disk is damaged; see below |
| `Can't read this record` | the same |
| `Save failed: 26,WRITE PROTECT ON` | take the write protection off, then save again |
| `No room for more changes` | save with F6, then go on |
| `No index: disk full or damaged?` | make room, then F8, I |
| `Find needs the index order` | press F5 first |
| `Not indexed yet - F5 puts it in order` | nothing is wrong: see [Big tables](#13-big-tables) |
| `*** Variable not found` | there is no field with that name; perhaps a typing error |
| `*** Data type mismatch` | for example a text compared with a number: `YEAR = "1985"` |

**The disk is damaged.** If part of a table can't be read, C64 BASE refuses to pack it, to change its
fields or to save it to another drive, because the unreadable records would be lost for good. The
table stays as it is. Try the disk again, perhaps in another drive. To rescue what can be read,
export it with F8, X: the file then has all records up to the damaged place.

**A file DBFSAVE.TMP is on the disk.** Saving was interrupted. If your table is there, delete the
file. If your table is missing, this is it: rename the file.

**The order is wrong, or Find misses records.** The table was perhaps changed by another program.
Make the index again with F8, I.

**The program doesn't react.** It may be waiting for the drive. If its light is on, give it time.

## 15. Limits

| | |
|---|---|
| Records in a table | 65,000 |
| Fields in a table | 32; 19 if you make or change it here |
| Length of a record | 1,024 characters |
| Fields on the automatic form, and to search in | the first 19 |
| Length of a search condition | 40 characters |
| Length of a command | 78 characters |
| Brackets and functions inside each other | 8 deep |
| Records in a search result | 1,024 |
| Fields and boxes on your own form | 32 of each |
| Indexes | one per table, on one field |

Not possible in this version: memo fields, printed reports and labels, and linking two tables.

## 16. All keys at a glance

| Key | |
|---|---|
| cursor keys, `+` `-` | go through the records |
| HOME, CLR | first, last record |
| RETURN | edit |
| F1 | find |
| F2 | add |
| F3 | form or list |
| F4 | mark as deleted, or not |
| F5 | index order on or off |
| F6 | **save** |
| F7 | search |
| F8 | menu: **O**pen **N**ew **M** fields **F**orm **I**ndex **P**ack **S**ave to e**X**port **D**ates |
| `.` | command line |
| RUN/STOP | leave the search result, or quit the program |

| While editing | |
|---|---|
| RETURN, cursor down/up | next, previous field |
| SHIFT+RETURN | keep |
| RUN/STOP | forget |

---

C64 BASE is free software: see the files `LICENSE` and `THIRD-PARTY.md`.

C64 BASE is Xander's idea: he decided what it should do and how it should work, and tried it out at every step.
Most of the code and documentation, this manual too, was written by Claude, Anthropic's AI model, working to his
direction.
