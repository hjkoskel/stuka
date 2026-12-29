#!/usr/bin/env python3
"""fightcheck.py FIGHT_PC FIGHT_C64 MISSION STRIKE_MISSION BIN... - the same air fights in
the PC's code and in the C64's (host/fight.h): how much damage the fighters
do to the Stuka, and how many are shot down. Over all fights of a kind the
C64's must be 0.6 to 1.7 times the PC's. Fighters that nobody shoots at
die when they fly into the Stuka: that must be rare."""
import os
import subprocess
import sys

pc, c64, mission, mission2, *paths = sys.argv[1:]
a = subprocess.Popen([os.path.abspath(pc), mission, mission2], cwd="..", stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
b = subprocess.Popen([os.path.abspath(c64)] + paths, stdout=subprocess.PIPE, text=True)
A, B = [{f[0]: [int(v) / 100 for v in f[1:]] for f in map(str.split, p.communicate()[0].splitlines()) if len(f) == 6}
        for p in (a, b)]
print("%-12s  %-34s   %s" % ("per fight", "PC shots hits damage downed lost", "C64 shots hits damage downed lost"))
for n in A:
    print("%-12s  %6.1f %5.2f %6.1f %5.2f %5.2f      %6s" % (
        n, *A[n], "%6.1f %5.2f %6.1f %5.2f %5.2f" % tuple(B[n]) if n in B else "no such type here"))
s, t = A.pop("il2-strike"), B.pop("il2-strike")
print("two Il-2s in %s, 2 minutes: PC %.2f of our units lost, %.2f Il-2s gone; C64 %.2f, %.2f" % (mission2, *s[:2], *t[:2]))
bad = not .6 <= t[0] / s[0] <= 1.7
for what, k, names in (("damage", 2, "alone gunner"), ("shot down by the gunner", 3, "gunner"),
                       ("shot down by escorts", 3, "escort 3to2"), ("the Stuka in the way", 3, "alone")):
    both = [n for n in A if n in B and n.split("-")[1] in names.split()]
    p, c = sum(A[n][k] for n in both), sum(B[n][k] for n in both)
    ok = p and .6 <= c / p <= 1.7 or p + c < 2          # rare on both
    bad += not ok
    print("%-26s PC %6.2f  C64 %6.2f  x %.2f%s" % (what, p, c, c / p if p else 0, "" if ok else "  WRONG"))
sys.exit(bad and "fightcheck: the fights do not end as on the PC")
