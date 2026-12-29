#!/usr/bin/env python3
"""gauntcheck.py GAUNT_PC GAUNT_C64 BUILD MISSION... - how dangerous whole missions
are in the PC's code and in the C64's (host/gaunt.h): damage per flight to
the far end and back, at three heights, and how many fighters come. A
mission's damage must be 0.5 to 1.8 times the PC's, all together 0.7 to 1.4.
Then the same without a rear gunner, and how often fighters ram the Stuka: 0.5
to 1.8 times as often as on the PC."""
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

pc, c64, build, *missions = sys.argv[1:]
RUNS = 12
mode = os.environ.get("ONLY", "").split()          # guns or fighters


def run(m, on_pc, extra):
    cmd = [os.path.abspath(pc), m] if on_pc else [os.path.abspath(c64), "%s/missions/%s.bin" % (build, m)]
    out = subprocess.run(cmd + extra, cwd=".." if on_pc else None, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True).stdout
    rows = [[int(v) / RUNS for v in f[1:]] for f in map(str.split, out.splitlines()) if len(f) == 5 and f[0].isdigit()]
    if len(rows) != 3:
        sys.exit("gauntcheck: %s does not run" % m)
    return rows


with ThreadPoolExecutor(8) as pool:
    jobs = {(m, p, a): pool.submit(run, m, p, a and ["alone"] or mode) for m in missions for p in (1, 0) for a in ((0,) if mode else (0, 1))}
R = {k: j.result() for k, j in jobs.items()}
print("%-7s %-31s   %-31s   %s" % ("damage", "PC at 250, 700, 1500 px", "C64 at 250, 700, 1500 px", "fighters PC, C64"))
bad = 0
for alone in (0,) if mode else (0, 1):
    all_p, all_c = 0.0, 0.0
    if alone:
        print("without the rear gunner")
    for m in missions:
        p, c = R[m, 1, alone], R[m, 0, alone]
        sp, sc = sum(r[1] for r in p), sum(r[1] for r in c)
        all_p, all_c = all_p + sp, all_c + sc
        ok = .5 <= (sc + 3) / (sp + 3) <= 1.8
        bad += not ok
        print("%-7s %9.1f %9.1f %9.1f     %9.1f %9.1f %9.1f     %4.1f %4.1f   x %.2f%s" % (
            m, *[r[1] for r in p], *[r[1] for r in c], sum(r[2] for r in p) / 3, sum(r[2] for r in c) / 3, sc / sp if sp else 1, "" if ok else "  WRONG"))
    ok = .7 <= all_c / all_p <= 1.4
    bad += not ok
    print("%s x %.2f%s" % ("without the gunner, all together" if alone else "all together", all_c / all_p, "" if ok else "  WRONG"))
if not mode:
    rams = [[round(RUNS * sum(r[3] for m in missions for r in R[m, p, a])) for a in (0, 1)] for p in (1, 0)]
    ok = .5 <= sum(rams[1]) / sum(rams[0]) <= 1.8
    bad += not ok
    print("rams in %d flights with a gunner, %d without: PC %d + %d, C64 %d + %d  x %.2f%s" % (
        2 * (36 * len(missions),) + (*rams[0], *rams[1], sum(rams[1]) / sum(rams[0]), "" if ok else "  WRONG")))
sys.exit(bad and "gauntcheck: missions are not as dangerous as on the PC")
