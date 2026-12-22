#!/usr/bin/env python3
"""flakcheck.py FLAK_PC FLAK_C64 MISSION BIN - the same passes over one gun,
or over riflemen, in the PC's code and in the C64's (host/flak.h). The C64's
aircraft is a smaller target, so its guns are tuned by damage per pass:
summed over the passes of a weapon it must be 0.6 to 1.6 times the PC's."""
import os
import subprocess
import sys

pc, c64, mission, path = sys.argv[1:]
path = os.path.abspath(path)
a = subprocess.Popen([os.path.abspath(pc), mission], cwd="..", stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
b = subprocess.Popen([os.path.abspath(c64), path], stdout=subprocess.PIPE, text=True)
A, B = [{f[0]: [int(v) / 300 for v in f[1:]] for f in map(str.split, p.communicate()[0].splitlines()) if len(f) == 4}
        for p in (a, b)]
print("%-16s %21s   %21s" % ("per pass", "PC rounds hits damage", "C64 rounds hits damage"))
bad = 0
for w in ("dshk", "k61", "k52", "rifles"):
    names = [n for n in A if n.startswith(w + "-")]
    for n in names:
        print("%-16s %7.1f %6.2f %6.1f    %7.1f %6.2f %6.1f" % (n, *A[n], *B[n]))
    p, c = sum(A[n][2] for n in names), sum(B[n][2] for n in names)
    ok = .6 <= c / p <= 1.6
    bad += not ok
    print("%-16s %21.1f   %21.1f  x %.2f%s" % (w + ", all", p, c, c / p, "" if ok else "  WRONG"))
sys.exit(bad and "flakcheck: the guns are not as dangerous as the PC's")
