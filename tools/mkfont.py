#!/usr/bin/env python3
"""
mkfont.py - generates lib/soft80/soft80_font.h, the 4x8 CP437 font used by Soft80.

Each glyph is 8 rows of 4 pixels ('#' = ink). Column 4 is normally left blank as
the gap between characters; box-drawing and block glyphs use it so lines join.
In the generated header each row byte holds the glyph in the HIGH nibble.

ASCII letters, digits and punctuation are taken from the cc65 "soft80" charset
by Groepaz/Hitmen (cc65 is distributed under the zlib license). Everything else
(CP437 accents, symbols, box drawing, shades, blocks) is drawn or generated here.

Usage:  python3 tools/mkfont.py            (writes lib/soft80/soft80_font.h)
        python3 tools/mkfont.py --show     (prints every glyph as ASCII art)
"""
import os, sys

# code: 8 rows of 4 dots, from the top
CC65 = {
    '0x20': '.... .... .... .... .... .... .... ....',  #  
    '0x21': '.#.. .#.. .#.. .#.. .... .... .#.. ....',  # !
    '0x22': '#.#. #.#. #.#. .... .... .... .... ....',  # "
    '0x23': '#.#. #.#. #### #.#. #### #.#. #.#. ....',  # #
    '0x24': '.#.. .##. #... .#.. ..#. ##.. .#.. ....',  # $
    '0x25': '#.#. #.#. ..#. .#.. #... #.#. #.#. ....',  # %
    '0x26': '.#.. #.#. .#.. .#.. #.## #.#. .### ....',  # &
    '0x27': '.#.. .#.. #... .... .... .... .... ....',  # '
    '0x28': '..#. .#.. .#.. .#.. .#.. .#.. ..#. ....',  # (
    '0x29': '#... .#.. .#.. .#.. .#.. .#.. #... ....',  # )
    '0x2A': '.... #.#. .#.. ###. .#.. #.#. .... ....',  # *
    '0x2B': '.... .#.. .#.. ###. .#.. .#.. .... ....',  # +
    '0x2C': '.... .... .... .... .... .#.. .#.. #...',  # ,
    '0x2D': '.... .... .... ###. .... .... .... ....',  # -
    '0x2E': '.... .... .... .... .... .#.. .#.. ....',  # .
    '0x2F': '..#. ..#. .#.. .#.. .#.. #... #... ....',  # /
    '0x30': '.#.. #.#. ###. #.#. #.#. #.#. .#.. ....',  # 0
    '0x31': '.#.. .#.. ##.. .#.. .#.. .#.. ###. ....',  # 1
    '0x32': '.#.. #.#. ..#. .#.. #... #... ###. ....',  # 2
    '0x33': '.#.. #.#. ..#. .#.. ..#. #.#. .#.. ....',  # 3
    '0x34': '#.#. #.#. #.#. ###. ..#. ..#. ..#. ....',  # 4
    '0x35': '###. #... ##.. ..#. ..#. #.#. .#.. ....',  # 5
    '0x36': '.#.. #.#. #... ##.. #.#. #.#. .#.. ....',  # 6
    '0x37': '###. #.#. ..#. .#.. .#.. .#.. .#.. ....',  # 7
    '0x38': '.#.. #.#. #.#. .#.. #.#. #.#. .#.. ....',  # 8
    '0x39': '.#.. #.#. #.#. .##. ..#. #.#. .#.. ....',  # 9
    '0x3A': '.... .... .#.. .... .... .#.. .... ....',  # :
    '0x3B': '.... .... .#.. .... .... .#.. .#.. #...',  # ;
    '0x3C': '..#. .#.. .#.. #... .#.. .#.. ..#. ....',  # <
    '0x3D': '.... .... .### .... .### .... .... ....',  # =
    '0x3E': '#... .#.. .#.. ..#. .#.. .#.. #... ....',  # >
    '0x3F': '.#.. #.#. ..#. .#.. .#.. .... .#.. ....',  # ?
    '0x40': '.#.. #.#. ###. ###. #... #.#. .#.. ....',  # @
    '0x61': '.... .... .#.. ..#. .##. #.#. .##. ....',  # a
    '0x41': '.#.. .#.. #.#. ###. #.#. #.#. #.#. ....',  # A
    '0x62': '.... #... #... ##.. #.#. #.#. ##.. ....',  # b
    '0x42': '##.. #.#. #.#. ##.. #.#. #.#. ##.. ....',  # B
    '0x63': '.... .... .##. #... #... #... .##. ....',  # c
    '0x43': '.#.. #.#. #... #... #... #.#. .#.. ....',  # C
    '0x64': '.... ..#. ..#. .##. #.#. #.#. .##. ....',  # d
    '0x44': '##.. #.#. #.#. #.#. #.#. #.#. ##.. ....',  # D
    '0x65': '.... .... .#.. #.#. ###. #... .##. ....',  # e
    '0x45': '###. #... #... ##.. #... #... ###. ....',  # E
    '0x66': '.... .##. .#.. ###. .#.. .#.. .#.. ....',  # f
    '0x46': '###. #... #... ##.. #... #... #... ....',  # F
    '0x67': '.... .... .##. #.#. #.#. .##. ..#. ##..',  # g
    '0x47': '.#.. #.#. #... ###. #.#. #.#. .#.. ....',  # G
    '0x68': '.... #... #... ##.. #.#. #.#. #.#. ....',  # h
    '0x48': '#.#. #.#. #.#. ###. #.#. #.#. #.#. ....',  # H
    '0x69': '.... .#.. .... ##.. .#.. .#.. ###. ....',  # i
    '0x49': '###. .#.. .#.. .#.. .#.. .#.. ###. ....',  # I
    '0x6A': '.... ..#. .... ..#. ..#. ..#. ..#. ##..',  # j
    '0x4A': '.##. ..#. ..#. ..#. ..#. #.#. .#.. ....',  # J
    '0x6B': '.... #... #... #.#. ##.. #.#. #.#. ....',  # k
    '0x4B': '#.#. #.#. ##.. ##.. ##.. #.#. #.#. ....',  # K
    '0x6C': '.... ##.. .#.. .#.. .#.. .#.. ###. ....',  # l
    '0x4C': '#... #... #... #... #... #... ###. ....',  # L
    '0x6D': '.... .... #.#. ###. ###. #.#. #.#. ....',  # m
    '0x4D': '#.#. ###. ###. #.#. #.#. #.#. #.#. ....',  # M
    '0x6E': '.... .... ##.. #.#. #.#. #.#. #.#. ....',  # n
    '0x4E': '##.. #.#. #.#. #.#. #.#. #.#. #.#. ....',  # N (changed: cc65's N looks like M)
    '0x6F': '.... .... .#.. #.#. #.#. #.#. .#.. ....',  # o
    '0x4F': '.#.. #.#. #.#. #.#. #.#. #.#. .#.. ....',  # O
    '0x70': '.... .... ##.. #.#. #.#. ##.. #... #...',  # p
    '0x50': '##.. #.#. #.#. ##.. #... #... #... ....',  # P
    '0x71': '.... .... .##. #.#. #.#. .##. ..#. ..#.',  # q
    '0x51': '.#.. #.#. #.#. #.#. #.#. .#.. ..#. ....',  # Q
    '0x72': '.... .... ##.. #.#. #... #... #... ....',  # r
    '0x52': '##.. #.#. #.#. ##.. ##.. #.#. #.#. ....',  # R
    '0x73': '.... .... .##. #... .#.. ..#. ##.. ....',  # s
    '0x53': '.##. #... #... .#.. ..#. ..#. ##.. ....',  # S (changed: cc65's S looks like $)
    '0x74': '.... .#.. ###. .#.. .#.. .#.. ..#. ....',  # t
    '0x54': '###. .#.. .#.. .#.. .#.. .#.. .#.. ....',  # T
    '0x75': '.... .... #.#. #.#. #.#. #.#. .##. ....',  # u
    '0x55': '#.#. #.#. #.#. #.#. #.#. #.#. .#.. ....',  # U
    '0x76': '.... .... #.#. #.#. #.#. .#.. .#.. ....',  # v
    '0x56': '#.#. #.#. #.#. #.#. #.#. .#.. .#.. ....',  # V
    '0x77': '.... .... #.#. #.#. ###. ###. #.#. ....',  # w
    '0x57': '#.#. #.#. #.#. #.#. ###. ###. #.#. ....',  # W (changed: cc65's W looks like H)
    '0x78': '.... .... #.#. #.#. .#.. #.#. #.#. ....',  # x
    '0x58': '#.#. #.#. .#.. .#.. .#.. #.#. #.#. ....',  # X
    '0x79': '.... .... #.#. #.#. #.#. .##. ..#. ##..',  # y
    '0x59': '#.#. #.#. #.#. .#.. .#.. .#.. .#.. ....',  # Y
    '0x7A': '.... .... ###. ..#. .#.. #... ###. ....',  # z
    '0x5A': '###. ..#. .#.. .#.. .#.. #... ###. ....',  # Z
    '0x5B': '.##. .#.. .#.. .#.. .#.. .#.. .##. ....',  # [
    '0x5D': '##.. .#.. .#.. .#.. .#.. .#.. ##.. ....',  # ]
    'POUND': '#... #... .#.. .#.. .#.. ..#. ..#. ....',  # pound
}

# Hand-drawn glyphs (ASCII gaps, control-range symbols, CP437 extras)
EXTRA = {
    0x5C: '#... #... .#.. .#.. ..#. ..#. ..#. ....',  # \
    0x5E: '.#.. #.#. .... .... .... .... .... ....',  # ^
    0x5F: '.... .... .... .... .... .... .... ####',  # _
    0x60: '#... .#.. .... .... .... .... .... ....',  # `
    0x7B: '.##. .#.. .#.. #... .#.. .#.. .##. ....',  # {
    0x7C: '.#.. .#.. .#.. .#.. .#.. .#.. .#.. .#..',  # |
    0x7D: '##.. .#.. .#.. ..#. .#.. .#.. ##.. ....',  # }
    0x7E: '.... .... .#.# #.#. .... .... .... ....',  # ~
    0x7F: '.... .#.. #.#. #.#. #.#. ###. .... ....',  # house
    # 0x01-0x1F CP437 symbols
    0x01: '.... .#.. #.#. ###. #.#. .#.. .... ....',  # smiley (simplified)
    0x02: '.... .#.. ###. #.#. ###. .#.. .... ....',
    0x03: '.... #.#. ###. ###. .#.. .... .... ....',  # heart
    0x04: '.... .#.. ###. ###. .#.. .... .... ....',  # diamond
    0x05: '.... .#.. ###. .#.. ###. .#.. .... ....',  # club
    0x06: '.... .#.. ###. ###. .#.. ###. .... ....',  # spade
    0x07: '.... .... .#.. ###. .#.. .... .... ....',  # bullet
    0x08: '#### #### #.## ...# #.## #### #### ####',
    0x09: '.... .#.. #.#. #.#. .#.. .... .... ....',
    0x0A: '#### #.## .#.# .#.# #.## #### #### ####',
    0x0B: '.... ..## ...# .##. #.#. .#.. .... ....',  # male
    0x0C: '.#.. #.#. .#.. ###. .#.. .... .... ....',  # female
    0x0D: '.##. .#.# .#.. .#.. ##.. ##.. .... ....',  # note
    0x0E: '.### .#.# .#.# .#.# ##.# ##.. .... ....',
    0x0F: '.... #.#. .#.. ###. .#.. #.#. .... ....',  # sun
    0x10: '#... ##.. ###. #### ###. ##.. #... ....',  # right triangle
    0x11: '...# ..## .### #### .### ..## ...# ....',  # left triangle
    0x12: '.#.. ###. .#.. .#.. ###. .#.. .... ....',  # up/down arrow
    0x13: '#.#. #.#. #.#. #.#. .... #.#. .... ....',  # !!
    0x14: '.### #.#. #.#. .##. ..#. ..#. .... ....',  # pilcrow
    0x15: '.##. #... .#.. #.#. .#.. ..#. ##.. ....',  # section
    0x16: '.... .... .... .... #### #### .... ....',
    0x17: '.#.. ###. .#.. ###. .#.. ###. .... ....',
    0x18: '.#.. ###. .#.. .#.. .#.. .#.. .... ....',  # up arrow
    0x19: '.#.. .#.. .#.. .#.. ###. .#.. .... ....',  # down arrow
    0x1A: '.... ..#. ###. ..#. .... .... .... ....',  # right arrow (compact)
    0x1B: '.... #... ###. #... .... .... .... ....',  # left arrow
    0x1C: '.... .... #... #... ###. .... .... ....',
    0x1D: '.... .... #.#. ###. #.#. .... .... ....',
    0x1E: '.... .#.. .#.. ###. ###. .... .... ....',  # up triangle
    0x1F: '.... ###. ###. .#.. .#.. .... .... ....',  # down triangle
    # misc CP437
    0x91: '.... .... ###. .### ###. #... .### ....',  # ae
    0x92: '.### #.#. #.#. #### #.#. #.#. #.## ....',  # AE
    0x9B: '.#.. .##. #... #... #... .##. .#.. ....',  # cent
    0x9D: '#.#. #.#. .#.. ###. .#.. ###. .#.. ....',  # yen
    0x9E: '##.. #.#. ##.. #.#. #.## #.#. #.#. ....',  # Pts
    0x9F: '..#. .#.. .#.. ###. .#.. .#.. #... ....',  # florin
    0xA6: '.##. #.#. .##. .... ###. .... .... ....',  # ordinal a
    0xA7: '.#.. #.#. .#.. .... ###. .... .... ....',  # ordinal o
    0xA8: '.#.. .... .#.. #... #... #.#. .#.. ....',  # inverted ?
    0xA9: '.... .... .... ###. #... #... .... ....',  # reversed not
    0xAA: '.... .... .... ###. ..#. ..#. .... ....',  # not
    0xAB: '#... #... #.## ..#. .#.. #... ..## ....',  # 1/2 (approx)
    0xAC: '#... #... #... ..#. .##. #### ..#. ....',  # 1/4 (approx)
    0xAD: '.#.. .... .#.. .#.. .#.. .#.. .#.. ....',  # inverted !
    0xAE: '.... .... .#.# #.#. .#.# .... .... ....',  # <<
    0xAF: '.... .... #.#. .#.# #.#. .... .... ....',  # >>
    # 0xE0-0xFF Greek & math
    0xE0: '.... .... .#.# #.#. #.#. #.#. .#.# ....',  # alpha
    0xE1: '.#.. #.#. #.#. ##.. #.#. #.#. ##.. #...',  # sharp s
    0xE2: '###. #... #... #... #... #... #... ....',  # Gamma
    0xE3: '.... .... ###. #.#. #.#. #.#. #.#. ....',  # pi
    0xE4: '###. #... .#.. ..#. .#.. #... ###. ....',  # Sigma
    0xE5: '.... .... .### #.#. #.#. #.#. .#.. ....',  # sigma
    0xE6: '.... .... #.#. #.#. #.#. ##.. #... #...',  # mu
    0xE7: '.... .... .### #.#. ..#. ..#. ..#. ....',  # tau (approx)
    0xE8: '###. .#.. #.#. #.#. #.#. .#.. ###. ....',  # Phi
    0xE9: '.#.. #.#. #.#. ###. #.#. #.#. .#.. ....',  # Theta
    0xEA: '.#.. #.#. #.#. #.#. #.#. .#.. #.#. ....',  # Omega
    0xEB: '.##. #... .#.. #.#. #.#. #.#. .#.. ....',  # delta
    0xEC: '.... .... .#.# #.#. #.#. .#.# .... ....',  # infinity (approx)
    0xED: '.... ..#. .#.. #.#. #.#. .#.. #... ....',  # phi
    0xEE: '.... .... .##. #... ###. #... .##. ....',  # epsilon
    0xEF: '.... .#.. #.#. #.#. #.#. #.#. #.#. ....',  # intersection
    0xF0: '.... ###. .... ###. .... ###. .... ....',  # identical
    0xF1: '.... .#.. ###. .#.. .... ###. .... ....',  # plus-minus
    0xF2: '#... .#.. ..#. .#.. #... .... ###. ....',  # >=
    0xF3: '..#. .#.. #... .#.. ..#. .... ###. ....',  # <=
    0xF4: '..#. .#.# .#.. .#.. .#.. .#.. .#.. .#..',  # top integral
    0xF5: '.#.. .#.. .#.. .#.. .#.. .#.. #.#. .#..',  # bottom integral
    0xF6: '.... .#.. .... ###. .... .#.. .... ....',  # divide
    0xF7: '.... .#.# #.#. .... .#.# #.#. .... ....',  # approx equal
    0xF8: '.#.. #.#. .#.. .... .... .... .... ....',  # degree
    0xF9: '.... .... .... .##. .##. .... .... ....',  # bullet op
    0xFA: '.... .... .... .#.. .... .... .... ....',  # middle dot
    0xFB: '..## ..#. ..#. ..#. #.#. .#.. .#.. ....',  # sqrt
    0xFC: '##.. #.#. #.#. .... .... .... .... ....',  # superscript n
    0xFD: '##.. ..#. .#.. ###. .... .... .... ....',  # superscript 2
    0xFE: '.... .... ###. ###. ###. .... .... ....',  # small square
    0xFF: '.... .... .... .... .... .... .... ....',  # nbsp
}

def parse(s):
    rows = s.split()
    assert len(rows) == 8, s
    out = []
    for r in rows:
        assert len(r) == 4, s
        v = 0
        for i, c in enumerate(r):
            if c == '#': v |= 0x80 >> i
        out.append(v)
    return out

font = [[0] * 8 for _ in range(256)]
for k, v in CC65.items():
    if k == 'POUND': font[0x9C] = parse(v); continue
    font[int(k, 16)] = parse(v)
for k, v in EXTRA.items():
    font[k] = parse(v)

# ---- Accented letters (composed: accent on top of a base glyph) ------------
ACC_LO = {  # two rows above lowercase x-height (rows 0-1)
    'acute': ['..#.', '.#..'], 'grave': ['#...', '.#..'], 'circ': ['.#..', '#.#.'],
    'uml': ['....', '#.#.'], 'ring': ['.#..', '.#..'], 'tilde': ['.#.#', '#.#.'],
}
ACC_UP = {  # one row above a vertically squashed capital
    'acute': '..#.', 'grave': '#...', 'circ': '.#..', 'uml': '#.#.', 'ring': '.#..', 'tilde': '.##.',
}
def bits(r): return sum(0x80 >> i for i, c in enumerate(r) if c == '#')
def lower(base, acc):
    g = list(font[ord(base)])
    g[0], g[1] = bits(ACC_LO[acc][0]), bits(ACC_LO[acc][1])
    return g
def upper(base, acc):
    b = font[ord(base)]
    return [bits(ACC_UP[acc]), b[0], b[1], b[3], b[4], b[5], b[6], b[7]]
def cedilla(base):
    g = list(font[ord(base)]); g[7] = 0x40; return g

COMPOSE = {
    0x80: cedilla('C'), 0x81: lower('u', 'uml'), 0x82: lower('e', 'acute'),
    0x83: lower('a', 'circ'), 0x84: lower('a', 'uml'), 0x85: lower('a', 'grave'),
    0x86: lower('a', 'ring'), 0x87: cedilla('c'), 0x88: lower('e', 'circ'),
    0x89: lower('e', 'uml'), 0x8A: lower('e', 'grave'), 0x8B: lower('i', 'uml'),
    0x8C: lower('i', 'circ'), 0x8D: lower('i', 'grave'), 0x8E: upper('A', 'uml'),
    0x8F: upper('A', 'ring'), 0x90: upper('E', 'acute'), 0x93: lower('o', 'circ'),
    0x94: lower('o', 'uml'), 0x95: lower('o', 'grave'), 0x96: lower('u', 'circ'),
    0x97: lower('u', 'grave'), 0x98: lower('y', 'uml'), 0x99: upper('O', 'uml'),
    0x9A: upper('U', 'uml'), 0xA0: lower('a', 'acute'), 0xA1: lower('i', 'acute'),
    0xA2: lower('o', 'acute'), 0xA3: lower('u', 'acute'), 0xA4: lower('n', 'tilde'),
    0xA5: upper('N', 'tilde'),
}
for k, v in COMPOSE.items():
    font[k] = v

# ---- Shades and blocks ------------------------------------------------------
font[0xB0] = [0x80, 0x20] * 4                      # light shade
font[0xB1] = [0xA0, 0x50] * 4                      # medium shade
font[0xB2] = [0x70, 0xD0] * 4                      # dark shade
font[0xDB] = [0xF0] * 8                            # full block
font[0xDC] = [0x00] * 4 + [0xF0] * 4               # lower half
font[0xDD] = [0xC0] * 8                            # left half
font[0xDE] = [0x30] * 8                            # right half
font[0xDF] = [0xF0] * 4 + [0x00] * 4               # upper half

# ---- Box drawing 0xB3-0xDA (generated from arm weights) ---------------------
# weights per arm: (up, down, left, right), 0 = none, 1 = single, 2 = double
BOX = {
    0xB3: (1,1,0,0), 0xB4: (1,1,1,0), 0xB5: (1,1,2,0), 0xB6: (2,2,1,0),
    0xB7: (0,2,1,0), 0xB8: (0,1,2,0), 0xB9: (2,2,2,0), 0xBA: (2,2,0,0),
    0xBB: (0,2,2,0), 0xBC: (2,0,2,0), 0xBD: (2,0,1,0), 0xBE: (1,0,2,0),
    0xBF: (0,1,1,0), 0xC0: (1,0,0,1), 0xC1: (1,0,1,1), 0xC2: (0,1,1,1),
    0xC3: (1,1,0,1), 0xC4: (0,0,1,1), 0xC5: (1,1,1,1), 0xC6: (1,1,0,2),
    0xC7: (2,2,0,1), 0xC8: (2,0,0,2), 0xC9: (0,2,0,2), 0xCA: (2,0,2,2),
    0xCB: (0,2,2,2), 0xCC: (2,2,0,2), 0xCD: (0,0,2,2), 0xCE: (2,2,2,2),
    0xCF: (1,0,2,2), 0xD0: (2,0,1,1), 0xD1: (0,1,2,2), 0xD2: (0,2,1,1),
    0xD3: (2,0,0,1), 0xD4: (1,0,0,2), 0xD5: (0,1,0,2), 0xD6: (0,2,0,1),
    0xD7: (2,2,1,1), 0xD8: (1,1,2,2), 0xD9: (1,0,1,0), 0xDA: (0,1,0,1),
}
VX = {1: [1], 2: [0, 2]}   # x positions of vertical strokes
HY = {1: [3], 2: [2, 4]}   # y positions of horizontal strokes

def box(u, d, l, r):
    px = [[0] * 4 for _ in range(8)]
    def hline(y, x0, x1):
        for x in range(min(x0, x1), max(x0, x1) + 1): px[y][x] = 1
    def vline(x, y0, y1):
        for y in range(min(y0, y1), max(y0, y1) + 1): px[y][x] = 1
    vw = u or d; hw = l or r
    xs = VX.get(vw, []); ys = HY.get(hw, [])
    through_v = u and d; through_h = l and r
    # straight-through strokes
    if through_v:
        if not l: vline(xs[0], 0, 7)
        if not r: vline(xs[-1], 0, 7)
    if through_h:
        if not u: hline(ys[0], 0, 3)
        if not d: hline(ys[-1], 0, 3)
    # corners: horizontal arm side (L/R) x vertical arm side (U/D)
    for hs, hw_ in (('L', l), ('R', r)):
        for vs, vw_ in (('U', u), ('D', d)):
            if not hw_ or not vw_: continue
            edge_x = 0 if hs == 'L' else 3
            edge_y = 0 if vs == 'U' else 7
            # 'far' vertical stroke = farthest from the horizontal arm's edge
            far_x = max(xs) if hs == 'L' else min(xs)
            near_x = min(xs) if hs == 'L' else max(xs)
            far_y = max(ys) if vs == 'U' else min(ys)
            near_y = min(ys) if vs == 'U' else max(ys)
            if len(xs) == 2 and len(ys) == 2:
                # outer pair: far stroke of each meets; inner pair: near strokes meet
                hline(far_y, edge_x, far_x); vline(far_x, edge_y, far_y)
                hline(near_y, edge_x, near_x); vline(near_x, edge_y, near_y)
            else:
                stop_x = near_x if (through_v and len(xs) == 2) else far_x
                start_y = near_y if (through_h and len(ys) == 2) else far_y
                for y in ys: hline(y, edge_x, stop_x)
                for x in xs: vline(x, edge_y, start_y)
    return [sum(0x80 >> x for x in range(4) if px[y][x]) for y in range(8)]

for code, arms in BOX.items():
    font[code] = box(*arms)

def render(codes):
    for y in range(8):
        print(' '.join(''.join('#' if font[c][y] & (0x80 >> x) else '.' for x in range(4)) for c in codes))
    print()

def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = os.path.join(here, '..', 'lib', 'soft80', 'soft80_font.h')
    if len(sys.argv) > 1 and sys.argv[1] == '--show':
        for s in range(0, 256, 16): render(range(s, s + 16))
        return
    with open(out, 'w') as f:
        f.write('// GENERATED by tools/mkfont.py - edit the glyphs there, not here.\n')
        f.write('// 256-glyph CP437 4x8 font, 4 pixels per glyph row, two glyphs per byte.\n')
        f.write('// ASCII glyphs derived from the cc65 soft80 charset (zlib license).\n')
        f.write('#ifndef SOFT80_FONT_H\n#define SOFT80_FONT_H\n\n')
        f.write('// Row-striped, packed: soft80_font[r * 128 + (c & 127)] holds pixel row r\n')
        f.write('// of glyph c & 127 in the high nibble and of glyph c | 128 in the low nibble.\n')
        f.write('static const char soft80_font[8 * 128] = {\n')
        for r in range(8):
            f.write('    // pixel row %d\n' % r)
            for c0 in range(0, 128, 16):
                f.write('    ' + ','.join('0x%02X' % ((font[c][r] & 0xF0) | (font[c + 128][r] >> 4))
                                         for c in range(c0, c0 + 16)) + ',\n')
        f.write('};\n\n#endif\n')
    print('wrote', os.path.normpath(out))

if __name__ == '__main__':
    main()
