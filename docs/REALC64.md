# Trying C64 BASE on a real C64

Until now C64 BASE has only run in the VICE emulator. If you have a real C64 (or an Ultimate 64, or another one that isn't an emulator), this list shows what is worth a try. Every part of it helps. With little time, do only 1 to 6.

**First write down:** the C64 (PAL or NTSC, which model), the drive (1541, 1571, 1581, SD2IEC, Pi1541, Ultimate ...), a cartridge or another KERNAL, and the printer if there is one.

You need `c64base.d64`, or `c64base.d81` for a 1581. With an SD2IEC the files of the folder `sdcard` are worth a try too. **Use a copy, on a disk with nothing else on it:** when it saves, the program writes in the blocks of the disk itself, and that has never been done on a real drive.

F2, F4, F6 and F8 are SHIFT with F1, F3, F5 and F7.

| | Do this | It should |
|---|---|---|
| 1 | `LOAD "C64BASE",8` and `RUN`. Write down how long it takes | show a start screen with coloured letters, and then a customer on a form, with `/40` in the top line |
| 2 | Look at the letters | be readable, in 80 columns. Is it better on another screen or with another cable? |
| 3 | F3, cursor right, cursor left, and F3 again | show a list of 18 customers, the next page, the first page, and the form |
| 4 | F1, `smi`, RETURN | show John Smith from Auckland |
| 5 | RETURN, go to the city with cursor down, change it, SHIFT + RETURN. Then F6, RETURN | show a `*` behind `customer.dbf`, and after F6 "Saved ... (changes written in place)", if it is a disk or a disk image |
| 6 | Switch off and on, start again, look for Smith | still have your change |
| 7 | F2, fill in a new customer, F6, RETURN. Switch off and on, and look for it | be there, and 41 in the top line |
| 8 | F7, go to the country, type `UK;Ireland`, SHIFT + RETURN | make the top line green, with "Found" and the number. RUN/STOP shows all of them again |
| 9 | `.`, then `LIST LASTNAME, BALANCE FOR BALANCE > 5000` | show a list. `QUIT` goes back |
| 10 | F8, `X`, RETURN | write `customer.csv` on the disk |
| 11 | F8, `F`, move something on the form, F6, RUN/STOP | show the form as you made it |
| 12 | F8, `O`, choose `games.dbf` | show 64 games |
| 13 | F8, `N`: make a small table, and add two records | save it, and open it again |
| 14 | With a 1581 or an SD2IEC: open `big.dbf` from the `.d81`, and press F5 | show 5,000 people, and sort them. That takes minutes. The top line has `SEEK` or `DISK`: which one? |
| 15 | With a printer: `.`, then `LIST LASTNAME, CITY TO PRINT` | print the list |
| 16 | Look at the disk on a PC, or in VICE | have a `customer.dbf` that LibreOffice can open, with your changes in it |

**If something goes wrong,** what helps most: what you did, what the screen shows (a photo is fine), and if it happens again. Keep the disk, or an image of it. Write it in an issue on [GitHub](https://github.com/xandervdm/c64base/issues).

**If all goes well,** please tell that too: it would be the first time.
