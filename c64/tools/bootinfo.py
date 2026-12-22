#!/usr/bin/env python3
"""bootinfo.py LABELS GAME MENU OUT - what boot/boot.s has to know of the game:
the addresses, and how far the bar goes for a sector of the two files."""
import os
import sys

labels = {f[2][1:]: int(f[1], 16) for f in map(str.split, open(sys.argv[1])) if len(f) == 3}
sectors = sum((os.path.getsize(p) + 253) // 254 for p in sys.argv[2:4])
with open(sys.argv[4], "w") as f:
    for n in ("_disk_fast", "_music_on", "_menu_there", "_music_start", "music_frame"):
        f.write("G%s = $%04X\n" % (n if n[0] == "_" else "_" + n, labels[n]))
    f.write("STEP = %d\n" % -(-40 * 256 // sectors))
