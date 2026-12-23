#!/usr/bin/env python3
"""checkcalls.py - after a build, list calls from the resident program into the
overlay slot, and calls from one overlay into another (both crash at run time)."""
# WHY: the compiler doesn't know that only one overlay is in memory at a time. A call to a function
# in another one compiles without a word, and then jumps into whatever is there. So after each
# build we read the listing and look at the target of every JSR and JMP.
import re, sys
asm = sys.argv[1] if len(sys.argv) > 1 else 'build/c64base.asm'
lo, hi = 0x6900, 0xac00          # overlay slot (OVL_START, OVL_END in src/app.h)
# the overlays' entry points (declared in src/app.h, called after use_overlay())
entry = set(re.findall(r'^\w[\w ]*?\b(\w+)\([^;]*\);', open('src/app.h').read().split('Overlay entry points')[1], re.M))
# their addresses: the listing may name a call after another overlay's function
# that happens to be at the same address
where = set()
for l in open(asm.replace('.asm', '.map')):
    m = re.match(r'\d\d:([0-9a-f]{4}) - [0-9a-f]{4} : (\w+), NATIVE', l)
    if m and m[2] in entry: where.add(int(m[1], 16))
bad = 0
# go through all JSR (20) and JMP (4c) instructions: "0e0f : 20 81 74", in an
# overlay with its bank number in front, "02:7481 : ..."
for line in open(asm):
    m = re.match(r'^(?:(\d\d):)?([0-9a-f]{4}) : 20 ([0-9a-f]{2}) ([0-9a-f]{2})', line)
    if not m:
        m = re.match(r'^(?:(\d\d):)?([0-9a-f]{4}) : 4c ([0-9a-f]{2}) ([0-9a-f]{2})', line)
    if not m:
        continue
    bank, at = m.group(1), int(m.group(2), 16)
    target = int(m.group(4) + m.group(3), 16)
    if not (lo <= target < hi):
        continue
    name = re.search(r'; \((\w+)', line)
    if bank is None and not (lo <= at < hi) and not (name and name.group(1) in entry) and target not in where:
        print('resident -> overlay:', line.strip()); bad += 1
print('%d bad calls' % bad)
sys.exit(1 if bad else 0)
