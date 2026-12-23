#!/usr/bin/env python3
"""mklogo.py - makes src/logo.h, the title on the start screen, from the
drawings below. One '#' becomes a square of half a character's height; each
letter is 7 wide and 12 high, one byte per line (bit 7 is the left dot).

Usage:  python3 tools/mklogo.py > src/logo.h"""
# Seven letters side by side, one line of dots per line
ART = """
.#####. .#####. ....##. ######. .#####. .#####. #######
####### ####### ...###. ####### ####### ####### #######
##...## ##...## ..####. ##...## ##...## ##...## ##.....
##..... ##..... .##.##. ##...## ##...## ##..... ##.....
##..... ##..... ##..##. ##..##. ##...## ##..... ##.....
##..... ######. ##..##. ######. ####### ######. ######.
##..... ####### ####### ######. ####### .###### ######.
##..... ##...## ####### ##..##. ##...## .....## ##.....
##..... ##...## ....##. ##...## ##...## .....## ##.....
##...## ##...## ....##. ##...## ##...## ##...## ##.....
####### ####### ....##. ####### ##...## ####### #######
.#####. .#####. ....##. ######. ##...## .#####. #######
"""
# rows[line][letter]; each line of a letter becomes the bits of one byte
rows = [r.split() for r in ART.strip().split('\n')]
print('// Made by tools/mklogo.py: the letters C 6 4 B A S E, 7 x 12 dots each')
print('static const byte logo[7][12] = {')
for g, name in enumerate('C64BASE'):
    print('    {' + ', '.join('0x%02X' % int((r[g] + '.').replace('#', '1').replace('.', '0'), 2) for r in rows) + '},   // ' + name)
print('};')
