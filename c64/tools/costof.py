#!/usr/bin/env python3
"""costof.py PRG LABELS FUNCTION [REC] - cycles of one function per call,
measured in VICE over TICKS ticks (environment, default 150) (interrupts inside it are included)."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

lab = vd.load_labels(sys.argv[2])
v = vd.Vice(os.path.abspath(sys.argv[1]))
try:
    if os.environ.get("MISSION"):
        v.load_mission(lab, os.path.abspath(sys.argv[1]), os.environ["MISSION"])
    v.breakpoint(lab["tick_input_done"])
    while v.run() != lab["tick_input_done"]:
        pass
    v.breakpoint(lab[sys.argv[3]])
    player = vd.Player(v, lab, "game/simstate.h", sys.argv[4] if len(sys.argv) > 4 else None)
    player.feed(0)
    costs, start, ret, tick = [], None, None, 0

    def now():
        r = v.registers()
        return v.read(lab["frame_count"], 1)[0], (r["LIN"] - 250) % 312 * 63 + r["CYC"], r

    while tick < int(os.environ.get("TICKS", "150")):
        pc = v.run()
        if pc == lab["tick_input_done"]:
            tick += 1
            player.feed(tick)
        elif pc == lab[sys.argv[3]]:
            f, c, r = now()
            start = (f, c)
            s = r["SP"]
            back = v.read(0x101 + s, 2)
            addr = (back[0] | back[1] << 8) + 1
            if addr != ret:
                ret = addr
                v.breakpoint(addr)
        elif pc == ret and start:
            f, c, r = now()
            # the frame counter steps a few lines after line 250
            n = (f - start[0]) % 256 * vd.FRAME + c - start[1]
            costs.append(n % vd.FRAME if n < 0 or n > 2 * vd.FRAME else n)
            start = None
    print("%s: %d calls, average %d, worst %d cycles (%.0f%% of a tick)" % (
        sys.argv[3], len(costs), sum(costs) / len(costs), max(costs), max(costs) / 393.12))
finally:
    v.quit()
