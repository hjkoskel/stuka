#!/usr/bin/env python3
"""prginfo.py PRG MAP - memory use of the program; fails if it is too big, or
if something of cc65's library is where only the menu should have it."""
import os
import re
import sys

STACK = 0x40
data, text = open(sys.argv[1], "rb").read(), open(sys.argv[2]).read()
segs = {m[1]: (int(m[2], 16), int(m[3], 16)) for m in re.finditer(
    r"^(\w+)\s+([0-9A-F]{6})\s+([0-9A-F]{6})\s+[0-9A-F]{6}", text, re.M)}
symbol = lambda n: int(re.search(r"\b%s\s+([0-9A-F]{6})" % n, text)[1], 16)  # noqa: E731
print("%s: %d bytes" % (sys.argv[1], len(data)))
for k in ("GAP", "IRQCODE", "CODE", "RODATA", "DATA", "BSS", "ZPVARS", "MENU", "MENU2", "START"):
    if k in segs:
        a, b = segs[k]
        print("  %-8s $%04X-$%04X %6d" % (k, a, b, b - a + 1))
for k, end in (("GAP", 0x0900), ("PAGE1", 0x01B8), ("PAGE2", 0x0400), ("LOWBSS", 0x0800), ("FLIGHT", 0xA000 - STACK),
               ("HICODE1", 0xF780), ("HICODE2", 0xFFFA)):
    print("  %-8s $%04X-$%04X %6d, free %d" % (k, *segs[k], segs[k][1] - segs[k][0] + 1, end - 1 - segs[k][1]))
if segs["IRQCODE"][0] != 0x0900:
    sys.exit("ERROR: GAP is too long")
size = lambda part: os.path.getsize(sys.argv[1] + part)  # noqa: E731
print("  free in the menu's three parts: %d, %d, %d" % (
    0x2000 - size(".menu"), 0x800 - size(".menu2"), 0x2C0 - size(".menu3")))
print("  free for START: %d" % (0xC80 - size(".start")))
# until the start, what goes above $F000 lies behind the code instead
images = symbol("__HICODE2_LOAD__") + segs["HICODE2"][1] - segs["HICODE2"][0] + 1
print("  free for code: %d (load images end at $%04X)" % (0xA000 - images, images))
print("  free for code and variables: %d" % (0x9D00 - 1 - segs["BSS"][1]))
# the library's part that is loaded with the menu (tools/menulib.py)
users, now = set(), ""
for line in text[text.index("Imports list"):].split("\n"):
    m = re.match(r"(\w+) \((\S+\.o)\):", line)
    if m:
        now = m[1] if m[2].startswith("m_") else ""
    m = re.match(r"\s+(\S+\.o)\s", line)
    if m and now and not (m[1].startswith("m_") or m[1] == "menu.c.o"):
        users.add("%s in %s" % (now, m[1]))
if users:
    sys.exit("ERROR: calls to cc65's library, which is only there with the menu: " + ", ".join(sorted(users)))
lib = re.findall(r"c64\.lib\((\w+)\.o\):\n((?: .*\n)*)", text)
lib = [n for n, s in lib if any(int(v, 16) for k, v in re.findall(r"^\s+(\w+)\s+Offs=\w+\s+Size=(\w+)", s, re.M) if k != "ZEROPAGE")]
if lib:
    sys.exit("ERROR: of cc65's library, in the program itself: " + " ".join(lib))
