#!/usr/bin/env python3
"""funcsizes.py CC65_ASM... - bytes of code per C function (from the .s files
that cc65 leaves in build/), to see what is worth writing in assembly."""
import re
import subprocess
import sys
import tempfile

rows = []
for f in sys.argv[1:]:
    with tempfile.NamedTemporaryFile(suffix=".lst") as l, tempfile.NamedTemporaryFile(suffix=".o") as o:
        subprocess.run(["ca65", "-t", "c64", "-l", l.name, "-o", o.name, f], check=True)
        name = start = at = None
        for line in open(l.name):
            m = re.match(r"([0-9A-F]{6})r? \d+\s", line)
            if not m:
                continue
            at = int(m[1], 16)
            p = re.search(r"\.proc\s+_(\w+)", line)
            if p:
                name, start = p[1], at
            elif ".endproc" in line and name:
                rows.append((at - start, name, f.split("/")[-1]))
                name = None
for r in sorted(rows, reverse=True):
    print("%5d  %-20s %s" % r)
