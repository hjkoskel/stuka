#!/usr/bin/env python3
"""feelcheck.py FEEL_PC FEEL_C64 [-v] - compares the C64's flight model with
the PC's, for all 13 aircraft. Fails outside the tolerances."""
import subprocess
import sys

# measure: (relative tolerance, absolute tolerance)
TOL = {"takeoff_run": (.05, 4), "takeoff_time": (.05, .1), "level_speed": (.03, 0), "dive_brakes_speed": (.03, 0),
       "dive_clean_speed": (.03, 0), "pullout_loss": (.05, 3), "pullout_g": (.05, .1),
       "pullout_blackout": (.12, 12), "loop_height": (.05, 4), "stall_speed": (.05, 0), "zoom_height": (.05, 4),
       "zoom_time": (.05, .1), "landed": (0, 0), "brake_run": (.08, 5)}
a, b = ({tuple(line.split()[:2]): float(line.split()[2]) for line in
         subprocess.run([p], capture_output=True, text=True, check=True).stdout.splitlines()} for p in sys.argv[1:3])
bad, worst = 0, {}
for k in a:
    r, t = TOL[k[1]]
    d = b[k] - a[k]
    ok = abs(d) <= max(t, r * abs(a[k]))
    bad += not ok
    rel = abs(d) / max(1e-9, abs(a[k])) if a[k] else 0
    worst[k[1]] = max(worst.get(k[1], (0, "")), (rel, k[0]))
    if not ok or "-v" in sys.argv:
        print("%-5s %-8s %-18s PC %9.2f  C64 %9.2f  (%+.1f%%)" % ("" if ok else "FAIL", *k, a[k], b[k], 100 * d / a[k] if a[k] else 0))
print("feelcheck: %d measures, %d outside. Largest differences: %s" % (
    len(a), bad, ", ".join("%s %.1f%%" % (m, 100 * v[0]) for m, v in worst.items())))
sys.exit(bad != 0)
