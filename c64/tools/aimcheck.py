#!/usr/bin/env python3
"""aimcheck.py HOST MISSION PLANE X - the aiming aid: lets bombs (JU87B) or
shells (JU87G) go from many positions and compares the mark at that moment
with the place where they land."""
import math
import os
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive  # noqa: E402

host, mission, plane = sys.argv[1:4]
VARS = vicedrive.load_simstate("game/simstate.h")
GUN = plane == "JU87G"
X = int(sys.argv[4])                    # nothing stands on the ground from here on


def s16(b):
    return int.from_bytes(b, "little", signed=True)


def drop(case):
    height, angle, speed = case
    a = math.radians(angle)
    start = {"fl_x": X, "fl_y": 880 - height, "fl_spd8": speed * 8, "fl_speed": speed, "opt_aim": 1, "fl_ground": 0,
             "fl_ang": int(angle * 65536 / 360) & 0xFFFF, "fl_throttle": 256,
             "fl_vx": int(speed * 0.305 * math.cos(a)), "fl_vy": int(-speed * 0.305 * math.sin(a))}
    with tempfile.NamedTemporaryFile("w", suffix=".rec") as f:
        f.write("".join("! 1 %s %d\n" % kv for kv in start.items()))
        f.write("30 10 1 00\n31 00 0 00\n" if GUN else "30 00 0 04\n31 00 0 00\n")
        f.flush()
        out = subprocess.run([host, "--mission", mission, "--input", f.name, "--ticks", "200", "--dump", "1"],
                             capture_output=True, text=True, check=True).stdout
    mark = i = x = None
    for t, line in enumerate(out.splitlines(), 1):
        raw, p, d = bytes.fromhex(line), 0, {}
        for name, size in VARS:
            d[name] = raw[p:p + size]
            p += size
        if t == 30 and d["aim_shown"][0]:
            mark = s16(d["fl_x"]) + s16(d["aim_away"])
        if t >= 31:
            if i is None:
                i = max((k for k in range(32) if d["pr_type"][k]), default=None)
                if i is None:
                    return None
            if not d["pr_type"][i]:
                return None if mark is None else (case, mark, x + vx // 2)
            last, x = x, d["pr_xl"][i] | d["pr_xh"][i] << 8
            vx = x - last if last else 0
    return None


cases = [(h, a, s) for h in ((60, 120, 200) if GUN else (120, 250, 400, 600))
         for a in ((-10, -20, -35) if GUN else (0, -20, -45, -65, -80)) for s in (1500, 2200, 3000)]
with ThreadPoolExecutor(12) as pool:
    got = [r for r in pool.map(drop, cases) if r]
worst, bad = 0, 0
for case, mark, hit in got:
    off = abs(mark - hit)
    worst = max(worst, off)
    limit = 40 if GUN else 12 + case[0] // 25
    if off > limit:
        bad += 1
        print("height %d px, %d degrees, speed %d: mark at %d, hit at %d" % (*case, mark, hit))
print("aimcheck: %d drops, the mark was at most %d px off, %d too far" % (len(got), worst, bad))
sys.exit(bad != 0 or not got)
