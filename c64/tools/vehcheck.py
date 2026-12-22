#!/usr/bin/env python3
"""vehcheck.py HOST MISSION_BIN... - vehicles in every mission, for 80 s:
land vehicles never stand in the river, boats never leave it, and nobody
leaves the route or stands still on it. On the range a crater in the road must turn the trucks
back, which drive on when no bomb falls; tanks drive through it."""
import os
import struct
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive  # noqa: E402

HOST, VARS = sys.argv[1], vicedrive.load_simstate("game/simstate.h")
TICKS, WATER, LEFT = 2000, 3, 4
bad, late = [], []


def run(path, rec="", ticks=TICKS):
    """x, step and flags of every vehicle after each tick"""
    data = open(path, "rb").read()
    n = data[64]
    with tempfile.NamedTemporaryFile("w", suffix=".rec") as f:
        f.write(rec)
        f.flush()
        out = subprocess.run([HOST, "--mission", path, "--input", f.name, "--ticks", str(ticks), "--dump", "1"],
                             capture_output=True, text=True, check=True).stdout
    track = []
    for line in out.splitlines():
        raw, p, d = bytes.fromhex(line), 0, {}
        for name, size in VARS:
            d[name] = raw[p:p + size]
            p += size
        track.append([(d["un_xl"][i] | d["un_xh"][i] << 8, d["ve_step"][i], d["un_flags"][i]) for i in range(n)])
    return data, track


def check(path):
    data, track = run(path)
    name, n = os.path.basename(path)[:-4], data[64]
    at_map, at_flags = struct.unpack_from("<H", data, 22)[0], struct.unpack_from("<H", data, 30)[0]
    obj = struct.unpack_from("<H", data, 60)[0]
    veh = struct.unpack_from("<H", data, 65)[0]
    moved = 0
    for i in range(n):
        typ, _f, x0, _y, w = struct.unpack_from("<BBHHB", data, obj + 12 * i)
        r0, r1, mode, lead = struct.unpack_from("<HHBB", data, veh + 8 * i)
        mode &= 15                                      # the rest is its wave (game/rules.s)
        xs = [t[i][0] for t in track if t[i][0] < 0x6000]   # else still to come
        if not xs:
            late.append("%s/%d" % (name, i))
            continue
        moved += len(set(xs)) > 1
        if mode and _f & 16 == 0 and len(set(xs)) == 1 and (x0 > r0 + 8 if _f & LEFT else x0 < r1 - 8):
            bad.append("%s: vehicle %d stands at %d, its route is %d-%d" % (name, i, x0, r0, r1))
        if mode and (min(xs) < min(r0, x0) - 12 or max(xs) > max(r1, x0) + 12):
            bad.append("%s: vehicle %d drove from %d to %d, its route is %d-%d" % (name, i, min(xs), max(xs), r0, r1))
        for x in sorted(set(xs)):
            wet = data[at_flags + data[at_map + (x + w // 2 >> 3)]] & 7 == WATER
            if wet != (typ in BOATS) and (mode or lead != 255):
                bad.append("%s: vehicle %d at %d: %s" % (name, i, x, "in the river" if wet else "a boat on land"))
                break
    return "%s %d/%d" % (name, moved, n)


tables = open("data/tables.c").read()
kinds = tables[tables.index("unit_kind"):]
kinds = [int(k) for k in kinds[kinds.index("{") + 1:kinds.index("}")].replace("\n", "").split(",") if k.strip()]
BOATS = {i for i, k in enumerate(kinds) if k & 8}
with ThreadPoolExecutor(12) as pool:
    done = list(pool.map(check, sys.argv[2:]))
print("vehcheck: vehicles that moved / all: " + ", ".join(done))
print("vehcheck: never came: " + ", ".join(sorted(late)))


def bomb(x):
    """the SC 500 released in level flight at tick 30 from about x"""
    return "".join("! 1 %s %d\n" % kv for kv in (
        ("fl_x", x), ("fl_y", 500), ("fl_spd8", 17600), ("fl_speed", 2200), ("fl_vx", 670), ("fl_vy", 0),
        ("fl_throttle", 256), ("fl_ground", 0))) + "30 00 0 04\n31 00 0 00\n"


def impact(path, rec):
    """the first new crater: the first map byte that changes is not in the
    dump, so follow the bomb"""
    with tempfile.NamedTemporaryFile("w", suffix=".rec") as f:
        f.write(rec)
        f.flush()
        out = subprocess.run([HOST, "--mission", path, "--input", f.name, "--ticks", "200", "--dump", "1"],
                             capture_output=True, text=True, check=True).stdout
    x = None
    for line in out.splitlines()[31:]:
        raw, p, d = bytes.fromhex(line), 0, {}
        for name, size in VARS:
            d[name] = raw[p:p + size]
            p += size
        k = next((k for k in range(32) if d["pr_type"][k] == 2), None)
        if k is None:
            return x
        x = d["pr_xl"][k] | d["pr_xh"][k] << 8


path = next((p for p in sys.argv[2:] if p.endswith("range.bin")), None)
if path:
    goal, start = 3380, 2980                # in front of the trucks, which patrol to the right
    start += goal - impact(path, bomb(start))
    hole = impact(path, bomb(start))
    free, blocked = run(path)[1], run(path, bomb(start))[1]
    far = [[max(t[i][0] for t in track) for i in (4, 5, 6)] for track in (blocked, free)]
    tanks = [blocked[-1][i][0] for i in range(4)]
    print("a crater at %d: the trucks come to %s, without it to %s; the tanks from the right to %s" % (
        hole, *far, tanks))
    if max(far[0]) > hole or min(far[1]) < hole + 100:
        bad.append("range: the crater does not stop the trucks")
    if max(tanks) > hole + 300:
        bad.append("range: the tanks do not get on")
print("\n".join(bad[:12]))
sys.exit(bad != [])
