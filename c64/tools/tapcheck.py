#!/usr/bin/env python3
"""tapcheck.py HOST MISSION - the bomb release scheme (plan 11.1): what
drops bombs and what only fires the guns. Starts in the air."""
import os
import subprocess
import sys
import tempfile

START = """! 1 fl_x 4193
! 1 fl_y 400
! 1 fl_spd8 16000
! 1 fl_speed 2000
! 1 fl_vx 610
! 1 fl_throttle 256
! 1 fl_ground 0
"""


def run(lines, ticks=260):
    with tempfile.NamedTemporaryFile("w", suffix=".rec", delete=False) as f:
        f.write(START + "\n".join("%d %02x %x %02x" % x for x in sorted(lines)) + "\n")
    out = subprocess.run([sys.argv[1], "--mission", sys.argv[2], "--input", f.name, "--ticks", str(ticks),
                          "--trace", "1"], capture_output=True, text=True, check=True).stdout
    os.unlink(f.name)
    last = dict(x.split("=") for x in out.splitlines()[-1].split())
    return last["bombs"], int(last["rds"]), last["dead"]


def taps(*at):
    """one press of one tick at each tick"""
    return [x for t in at for x in ((t, 0x10, 1, 0), (t + 1, 0, 0, 0))]


FULL, NO_SC500, ONE_PAIR = "1+4", "0+4", "0+2"
CASES = [
    ("strafing with a tap every 10 ticks", taps(*range(20, 240, 10)), FULL, True),
    ("trigger held for 4 s", [(20, 0x10, 1, 0), (120, 0, 0, 0)], FULL, True),
    ("two taps 7 ticks apart", taps(50, 57), NO_SC500, True),
    ("two taps 8 ticks apart", taps(50, 58), FULL, True),
    ("two presses in one tick", [(50, 0x10, 2, 0), (51, 0, 0, 0)], NO_SC500, None),
    ("the second press held", [(50, 0x10, 1, 0), (51, 0, 0, 0), (54, 0x10, 1, 0), (200, 0, 0, 0)], NO_SC500, True),
    ("three quick taps", taps(50, 53, 56), NO_SC500, True),
    ("two double taps", taps(50, 53, 90, 93), ONE_PAIR, True),
    ("three double taps", taps(50, 53, 90, 93, 130, 133), "0+0", True),
    ("a double tap with no bombs left", taps(50, 53, 90, 93, 130, 133, 170, 173), "0+0", True),
    ("SPACE held", [(50, 0, 0, 4), (150, 0, 0, 0)], NO_SC500, False),
    ("SPACE twice", [(50, 0, 0, 4), (52, 0, 0, 0), (54, 0, 0, 4), (56, 0, 0, 0)], ONE_PAIR, False),
]
bad = 0
for name, lines, bombs, guns in CASES:
    got, rounds, dead = run(lines)
    fired = rounds < 1000
    ok = got == bombs and (guns is None or fired == guns) and dead == "0"
    bad += not ok
    if not ok:
        print("%s: bombs %s (should be %s), guns %s, dead %s" % (name, got, bombs, "fired" if fired else "silent", dead))
print("tapcheck: %d cases, %d wrong" % (len(CASES), bad))
sys.exit(bad != 0)
