#!/usr/bin/env python3
"""gauntcheck.py GAUNT_PC GAUNT_C64 BUILD MISSION... - how dangerous whole missions
are in the PC's code and in the C64's (host/gaunt.h): damage per flight to
the far end and back, at three heights, and how many fighters come. A
mission's damage must be 0.5 to 1.8 times the PC's, all together 0.7 to 1.4."""
import os
import subprocess
import sys

pc, c64, build, *missions = sys.argv[1:]
RUNS = 12
mode = os.environ.get("ONLY", "").split()          # guns or fighters
jobs = [(m, subprocess.Popen([os.path.abspath(pc), m] + mode, cwd="..", stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True),
         subprocess.Popen([os.path.abspath(c64), "%s/missions/%s.bin" % (build, m)] + mode, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)) for m in missions]
print("%-7s %-31s   %-31s   %s" % ("damage", "PC at 250, 700, 1500 px", "C64 at 250, 700, 1500 px", "fighters PC, C64"))
bad, all_p, all_c = 0, 0.0, 0.0
for m, *both in jobs:
    p, c = [[[int(v) / RUNS for v in f[1:]] for f in map(str.split, b.communicate()[0].splitlines()) if len(f) == 4 and f[0].isdigit()] for b in both]
    if len(p) != 3 or len(c) != 3:
        sys.exit("gauntcheck: %s does not run" % m)
    sp, sc = sum(r[1] for r in p), sum(r[1] for r in c)
    all_p, all_c = all_p + sp, all_c + sc
    ok = .5 <= (sc + 3) / (sp + 3) <= 1.8
    bad += not ok
    print("%-7s %9.1f %9.1f %9.1f     %9.1f %9.1f %9.1f     %4.1f %4.1f   x %.2f%s" % (
        m, *[r[1] for r in p], *[r[1] for r in c], sum(r[2] for r in p) / 3, sum(r[2] for r in c) / 3, sc / sp if sp else 1, "" if ok else "  WRONG"))
ok = .7 <= all_c / all_p <= 1.4
print("all together x %.2f%s" % (all_c / all_p, "" if ok else "  WRONG"))
sys.exit((bad or not ok) and "gauntcheck: missions are not as dangerous as on the PC")
