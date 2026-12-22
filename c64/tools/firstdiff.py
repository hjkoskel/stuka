#!/usr/bin/env python3
"""firstdiff.py REC FROM TO - which simulation variable differs first
between the host and VICE. Run it from c64/
(MISSION=... for another mission, PLANE=N for another aircraft) after a failing vice-test."""
import os
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

MISSION = os.environ.get("MISSION", "build/mission.bin")
PLANE = os.environ.get("PLANE")
rec, first, last = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
out = subprocess.run(["build/stuka64_host", "--mission", MISSION, "--input", rec, "--ticks", str(last),
                      "--dump", str(first)] + (["--plane", PLANE] if PLANE else []), capture_output=True, text=True, check=True).stdout.split("\n")
host = [bytes.fromhex(line) for line in out if line]
lab, sim = vd.load_labels("build/stuka64.lbl"), vd.load_simstate("game/simstate.h")
v = vd.Vice(os.path.abspath("build/stuka64.prg"))
try:
    v.load_mission(lab, os.path.abspath("build/stuka64.prg"), MISSION, int(PLANE) if PLANE else None)
    v.breakpoint(lab["tick_input_done"])
    v.breakpoint(lab["_hw_wait_tick"])
    v.run()
    player, found = vd.Player(v, lab, "game/simstate.h", rec), 0
    for t in range(last):
        v.run()
        player.feed(t)
        v.run()
        if t + 1 < first:
            continue
        want, at = host[t + 1 - first], 0
        for name, size in sim:
            got = v.read(lab["_" + name], size)
            if got != want[at:at + size]:
                print("tick %d %s: host %s, C64 %s" % (t + 1, name, want[at:at + size].hex(), got.hex()))
                found += 1
            at += size
        if found:
            break
    print("first difference shown above" if found else "no difference")
finally:
    v.quit()
