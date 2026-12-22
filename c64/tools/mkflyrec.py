#!/usr/bin/env python3
"""mkflyrec.py OUT - a recording that puts the aircraft into 100 random states
(on its back, stalled, at the edges of the world, close to the ground in all
attitudes, rolling, out of fuel), each for eight ticks: it takes game/flight.s
through branches that ordinary flying rarely sees."""
import random
import sys

R = random.Random(65)
GROUND = 897                    # of mission 1-01, about; the runway is flat
out = ["# made by tools/mkflyrec.py: random states of the aircraft, every 8 ticks", "! 1 opt_aa 0"]
moves = []
for n in range(100):
    t = 2 + n * 8
    kind = n % 6
    speed = R.choice([150, 500, 900, 1300, 1800, 2400, 3200, 4500])
    ang, ud = R.randrange(65536), R.randrange(2)
    x, y, ground, brakes = R.randrange(600, 6000), R.randrange(100, 700), 0, R.randrange(2)
    if kind == 1:               # the edges
        x, ang = R.choice([(20, 32768 + R.randrange(-6000, 6000)), (7460, R.randrange(-6000, 6000) & 65535)])
        ud = ang > 16384 and ang < 49152
    elif kind == 2:             # touching down, more or less well
        x, y = R.randrange(200, 700), GROUND - R.randrange(4, 12)
        ang, ud, speed = R.randrange(-2500, 3500) & 65535, 0, R.choice([900, 1200, 1500, 2600, 2900])
        if n % 12 == 2:
            ang, ud = (32768 - ang) & 65535, 1
    elif kind == 3:             # on the ground
        x, y, ground = R.choice([60, 300, 700, 7440]), GROUND - 4, 1
        ang, ud, speed = 2000, R.randrange(2), R.choice([0, 40, 300, 800, 1400])
    elif kind == 4:             # near the top of the sky
        y = R.randrange(0, 20)
    v = {"pl_dead": 0, "pl_airframe": 100, "pl_engine": 100, "pl_autopull": 0, "fl_x": x, "fl_y": y, "fl_ang": ang,
         "fl_ud": int(ud), "fl_speed": speed, "fl_spd8": speed * 8, "fl_ground": ground, "fl_brakes": brakes,
         "fl_stalled": 0, "fl_blackout": R.choice([0, 3, 100, 250]),
         "fl_vy": R.choice([0, 120, 500, 700]),
         "fl_throttle": R.choice([0, 100, 256]), "fl_fuel": R.choice([3, 20, 30000, 32000])}
    out += ["! %d %s %d" % (t, k, w) for k, w in v.items()]
    moves += [(t, R.choice(["01", "02", "00", "02"])), (t + 5, R.choice(["01", "02", "00"]))]
out += ["%d %s 0 00" % m for m in moves]
open(sys.argv[1], "w").write("\n".join(out) + "\n")
