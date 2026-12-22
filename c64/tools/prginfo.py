#!/usr/bin/env python3
"""prginfo.py PRG MAP - memory use of the program; fails if it is too big."""
import os
import re
import sys

HIMEM, STACK = 0xA000, 0x40
data = open(sys.argv[1], "rb").read()
segs = {m[1]: (int(m[2], 16), int(m[3], 16)) for m in re.finditer(
    r"^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+[0-9A-F]{6}", open(sys.argv[2]).read(), re.M)}
print("%s: %d bytes" % (sys.argv[1], len(data)))
for k in ("IRQCODE", "CODE", "RODATA", "DATA", "BSS", "ZPVARS", "MENU", "MENU2", "START"):
    if k in segs:
        a, b = segs[k]
        print("  %-8s $%04X-$%04X %6d" % (k, a, b, b - a + 1))
top = max(b for k, (a, b) in segs.items() if a < HIMEM and k not in ("ZPVARS", "PAGE2", "LOWBSS"))
for k, end in (("HICODE1", 0xF780), ("HICODE2", 0xFFFA)):
    print("  %-8s $%04X-$%04X %6d, free %d" % (k, *segs[k], segs[k][1] - segs[k][0] + 1, end - 1 - segs[k][1]))
# until the start, what goes above $F000 lies behind the code instead
m = re.search(r"__HICODE2_LOAD__\s+([0-9A-F]{6})", open(sys.argv[2]).read())
print("  free behind the load images: %d" % (HIMEM - int(m[1], 16) - (segs["HICODE2"][1] - segs["HICODE2"][0] + 1)))
print("  free in the menu's two parts: %d, %d" % (0x2000 - os.path.getsize(sys.argv[1] + ".menu"),
                                                  0x800 - os.path.getsize(sys.argv[1] + ".menu2")))
free = HIMEM - STACK - top - 1
print("  free below the C stack: %d" % free)
if free < 0:
    sys.exit("ERROR: the program does not fit")
