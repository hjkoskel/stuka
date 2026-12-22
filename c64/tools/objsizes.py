#!/usr/bin/env python3
"""objsizes.py OBJECTS... - bytes per segment of each object file, largest
first (od65). Works when the program does not link because it is too big."""
import re
import subprocess
import sys

rows = []
for f in sys.argv[1:]:
    text = subprocess.run(["od65", "--dump-segsize", f], capture_output=True, text=True, check=True).stdout
    seg = {n: int(s) for n, s in re.findall(r"(\w+):\s+(\d+)", text) if int(s)}
    rows.append((sum(v for k, v in seg.items() if k not in ("BSS", "ZPVARS", "LOWBSS", "PAGE2", "MISSION", "AIRCRAFT")), f, seg))
for n, f, seg in sorted(rows, reverse=True):
    print("%6d  %-14s %s" % (n, f.split("/")[-1][:-2], "  ".join("%s %d" % kv for kv in seg.items())))
print("%6d  all" % sum(r[0] for r in rows))
