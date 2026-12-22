#!/usr/bin/env python3
"""coverage.py BUILD HOST_WITH_COVERAGE REC:MISSION_BIN:TICKS:PLANE... - which lines
of the assembly's C references the recordings of vice-test never reach: there
the assembly is not compared with anything. A line may be excused with a
comment before its function that has "not on the C64" in it. The menu, its
texts and the disk are for vice-disk."""
import glob
import os
import re
import subprocess
import sys

build, host = sys.argv[1:3]
for f in glob.glob(build + "/*.gcda"):
    os.remove(f)
for job in sys.argv[3:]:
    rec, mission, ticks, plane = job.split(":")
    subprocess.run([host, "--mission", mission, "--ticks", ticks, "--input", rec, "--every", ticks] +
                   (["--plane", plane] if plane else []),
                   stdout=subprocess.DEVNULL, check=True)
total = missed = 0
for data in sorted(glob.glob(build + "/*_host.gcda")):
    name = os.path.basename(data)[:-5].split("-", 1)[-1]
    if name in ("main_host", "hw_host", "display_host", "view_host", "disk_host", "text_host"):
        continue
    text = subprocess.run(["gcov", "-t", "-o", build, data], capture_output=True, text=True).stdout
    here, excused = False, False
    for line in text.split("\n"):
        m = re.match(r" *([^:]+): *(\d+):(.*)", line)
        if not m:
            continue
        count, n, src = m[1], int(m[2]), m[3]
        if n == 0:
            if src.startswith("Source:"):
                here = src == "Source:host/%s.c" % name
            continue
        if not here:
            continue
        if "not on the C64" in src:
            excused = True
        elif src.startswith("}"):
            excused = False
            continue
        if count == "-":
            continue
        total += 1
        if count.startswith("#") and not excused:
            missed += 1
            print("%s.c:%d:%s" % (name, n, src[:90]))
print("coverage: %d lines of the references, %d never reached" % (total, missed))
