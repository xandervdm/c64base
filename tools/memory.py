#!/usr/bin/env python3
"""memory.py - after ./build.sh: bytes left in the resident part and in each
overlay. Run it from the project folder."""
# (Oscar64 writes two lists after a build: the .lbl with every name and its address, and the .map with
# the memory each function takes. Both are plain text.)
import re

# The memory map comes from the #pragma lines in app.h, so it can't get out of step
src = open('src/app.h').read()
ends = {int(n): int(e, 16) for e, n in re.findall(r'region\(ovl\d, 0x\w+, (0x\w+), , (\d),', src)}
start = int(re.search(r'OVL_START\s+(0x\w+)', src)[1], 16)
stack = int(re.search(r'stacksize\((\d+)\)', src)[1])
names = {int(n): f.upper() for f, n in re.findall(r'overlay\((\w+), (\d)\)', src)}

# Resident part: from the end of its variables (BSSEnd in the label file) to the
# stack, which is right below the overlay slot
bss = next(int(m[1], 16) for m in (re.match(r'al C?:?(\w+) \.BSSEnd', l) for l in open('build/c64base.lbl')) if m)
print('%-9s %5d free' % ('resident', start - stack - bss))

# Overlays: the highest address used in each bank of the map file
top = {}
for l in open('build/c64base.map'):
    m = re.match(r'(\d\d):([0-9a-f]+) - ([0-9a-f]+) :', l)
    if m: top[int(m[1])] = max(top.get(int(m[1]), 0), int(m[3], 16))
for n, t in sorted(top.items()):
    print('%-9s %5d free, %5d bytes to load' % (names[n], ends[n] - t, t - start))
