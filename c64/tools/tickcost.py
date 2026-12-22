#!/usr/bin/env python3
"""tickcost.py REC FIRST LAST [N] - where the N most expensive ticks between
FIRST and LAST spend their cycles, in VICE. Time in a called function that is
also listed counts for that function only. Interrupts are included.
Run it from c64/;
the environment variable MISSION names another mission file, ALSO more labels."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

NAMES = """player_tick flight_step flight_forces flight_contacts arms_tick weapons_tick proj_step ground_hit_at
unit_at unit_near unit_hit unit_damage units_blast bomb_impact blast blast_tick crater_add crater_tick crater_col fx_tick
fx_boom veh_tick veh_draw fx_dust dust_draw proj_new flight_load sfx_at camera_tick sound_tick view_draw view_fade fx_draw ov_begin ov_smoke proj_draw ov_dot
player_draw hud_draw hud_puts hud_num near_dist game_world game_tick game_draw hw_wait_input
place render compose stamp think follow ov_alloc veh_test hw_wait_flip""".split()

rec, first, last = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
top = int(sys.argv[4]) if len(sys.argv) > 4 else 5
lab = vd.load_labels("build/stuka64.lbl")
at = {lab[p + n]: n for n in NAMES for p in ("_", "") if p + n in lab}
for n in os.environ.get("ALSO", "").split():
    at[lab[n]] = n
v = vd.Vice(os.path.abspath("build/stuka64.prg"))


def now(r):
    return (r["LIN"] - 250) % 312 * 63 + r["CYC"]


def since(a, b):
    """Between two breakpoints less than a frame passes. (The frame counter
    is of no use: it steps a few lines after line 250.)"""
    return (b - a) % vd.FRAME


try:
    v.load_mission(lab, os.path.abspath("build/stuka64.prg"), os.environ.get("MISSION", "build/missions/1-01.bin"))
    v.breakpoint(lab["tick_input_done"])
    v.breakpoint(lab["_hw_wait_tick"])
    v.run()
    player = vd.Player(v, lab, "game/simstate.h", rec)
    for t in range(first - 1):
        v.run()
        player.feed(t)
        v.run()
    for a in at:
        v.breakpoint(a)
    rets, ticks = set(), []
    for t in range(first - 1, last):
        while v.run() != lab["_game_world"]:
            pass
        stack, own, calls = [["(rest)", 0, 0xFFFF]], {}, {}
        mark = now(v.registers())
        while True:
            pc = v.run()
            r = v.registers()
            n = now(r)
            own[stack[-1][0]] = own.get(stack[-1][0], 0) + since(mark, n)
            mark = n
            if pc == lab["_hw_wait_tick"]:
                break
            if pc == lab["tick_input_done"]:
                player.feed(t)
                continue
            while len(stack) > 1 and r["SP"] > stack[-1][1]:
                stack.pop()
            if pc in at:
                lo, hi = v.read(0x101 + r["SP"], 2)
                back = (lo | hi << 8) + 1
                if back not in rets:
                    rets.add(back)
                    v.breakpoint(back)
                stack.append([at[pc], r["SP"], back])
                calls[at[pc]] = calls.get(at[pc], 0) + 1
        own.pop("hw_wait_flip", 0)      # waiting is not work
        own.pop("hw_wait_input", 0)
        ticks.append((sum(own.values()), t + 1, own, calls))
    mean = {}
    for _total, _t, own, _calls in ticks:
        for n, c in own.items():
            mean[n] = mean.get(n, 0) + c / len(ticks)
    print("on average: %d cycles: %s" % (sum(mean.values()), ", ".join(
        "%s %d" % (n, c) for n, c in sorted(mean.items(), key=lambda x: -x[1]) if c > 150)))
    for total, t, own, calls in sorted(sorted(ticks, key=lambda x: -x[0])[:top], key=lambda x: x[1]):
        print("tick %d: %d cycles: %s" % (t, total, ", ".join(
            "%s%s %d" % (n, " x%d" % calls[n] if calls.get(n, 1) > 1 else "", c)
            for n, c in sorted(own.items(), key=lambda x: -x[1]) if c > 700)))
finally:
    v.quit()
