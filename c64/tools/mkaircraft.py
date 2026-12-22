#!/usr/bin/env python3
"""mkaircraft.py SPRITES_SPR PLANES_TXT TABLES_C NUMBER OUT_BIN [OUT_PNG] -
the file of a player's aircraft: 64 hires sprite frames of 64 bytes (32
headings of the body, then of the details, at 60 % of the PC's size), then
its PlaneData. Heading h points h * 11.25 degrees counterclockwise from right.
Like the PC loader it doubles the art with Scale2x and then rotates.

NUMBER eNN: the frames of a fighter (number in gentables_list.FIGHTERS)
instead, one sprite each, upright: headings to the left are mirrored. 32
headings, or for fNN every second one.
"""
import math
import re
import struct
import sys

import numpy as np

SCALE = 0.6
HIDE = {"brake", "bomb", "wingbomb"}

sys.path.insert(0, __file__.rsplit("/", 1)[0])
from gentables_list import FIGHTERS, PLAYER  # noqa: E402

FIGHTER = sys.argv[4][0] in "ef"
TYPE = FIGHTERS[int(sys.argv[4][1:])] if FIGHTER else PLAYER[int(sys.argv[4])]
NAME = re.search(r"^\[%s\].*?^sprite\s*=\s*(\S+)" % TYPE, open(sys.argv[2]).read(), re.M | re.S)[1]
row = None if FIGHTER else re.search(r'/\* %s \*/ \{ "([^"]*)", (.*?) \}' % TYPE, open(sys.argv[3]).read())
DATA = b"" if FIGHTER else struct.pack("<14s9H2B2H2BHBH6B", row[1].encode(), *[int(v.rstrip("u")) for v in row[2].split(", ")])

lines = open(sys.argv[1]).read().split("\n")
legend, tags, rows, at = {}, {}, [], None
for i, s in enumerate(lines):
    f = s.split()
    if f[:1] == ["legend"]:
        legend[f[1]] = int(f[2])
        tags[f[1]] = f[3] if len(f) > 3 else ""
    if f[:2] == ["sprite", NAME]:
        at, px, py = i, int(f[2]), int(f[3])
if at is None:
    sys.exit("mkaircraft.py: no sprite " + NAME)
for s in lines[at + 1:]:
    if s.strip() == "end":
        break
    rows.append(s)
w = max(map(len, rows))
# 0 empty, 1 body, 2 detail, 3 outline: body, or detail where it is thick
img = np.zeros((len(rows), w), np.uint8)
DETAIL = {133, 137, 138, 139, 140, 135, 128 + 8}
for y, s in enumerate(rows):
    for x, c in enumerate(s):
        if c in legend and tags[c] not in HIDE:
            p = legend[c]
            img[y, x] = 3 if p == 136 else 2 if p in (132, 133, 135, 137, 140) else 1


def scale2x(s):
    p = np.pad(s, 1, mode="edge")
    a, b, c, d, m = p[:-2, 1:-1], p[1:-1, 2:], p[1:-1, :-2], p[2:, 1:-1], s
    o = np.zeros((s.shape[0] * 2, s.shape[1] * 2), np.uint8)
    o[::2, ::2] = np.where((c == a) & (c != d) & (a != b), a, m)
    o[::2, 1::2] = np.where((a == b) & (a != c) & (b != d), b, m)
    o[1::2, ::2] = np.where((d == c) & (d != b) & (c != a), c, m)
    o[1::2, 1::2] = np.where((b == d) & (b != a) & (d != c), d, m)
    return o


big = scale2x(scale2x(img))
N = 6                                   # samples per pixel and axis
body, detail = [], []
for h in range(32):
    c, s = math.cos(h * math.pi / 16), math.sin(h * math.pi / 16)
    oy, ox = np.mgrid[0:21 * N, 0:24 * N]
    dx, dy = (ox + .5) / N - 12, (oy + .5) / N - 10.5
    if FIGHTER and 8 < h < 24:              # upright when it flies to the left
        c, s, dx = -c, s, -dx
    lx, ly = (dx * c - dy * s) / SCALE + px + .5, (dx * s + dy * c) / SCALE + py + .5
    ix, iy = np.floor(lx * 4).astype(int), np.floor(ly * 4).astype(int)
    ok = (ix >= 0) & (iy >= 0) & (ix < big.shape[1]) & (iy < big.shape[0])
    v = np.where(ok, big[np.clip(iy, 0, big.shape[0] - 1), np.clip(ix, 0, big.shape[1] - 1)], 0)
    v = v.reshape(21, N, 24, N).transpose(0, 2, 1, 3).reshape(21, 24, -1)
    solid, det, line = (v > 0).mean(2), (v == 2).mean(2), (v == 3).mean(2)
    b = solid >= (.35 if FIGHTER else .45)
    body.append(b)
    detail.append(b & (det >= .42) | (det >= .3) & (solid < .55) & (det > line))


if FIGHTER:                                 # one colour: the shape only
    body = body[::1 if sys.argv[4][0] == "e" else 2]
    detail = []


def pack(m):
    return np.packbits(m.astype(np.uint8), axis=1).tobytes() + b"\0"


open(sys.argv[5], "wb").write(b"".join(pack(m) for m in body + detail) + DATA)
if len(sys.argv) > 6:
    from PIL import Image
    n = len(body)
    out = np.full((2 * (n // 16) * 22, 16 * 25, 3), (108, 94, 181), np.uint8)
    for h in range(n):
        for k, (bg) in enumerate(((108, 94, 181), (88, 141, 67))):
            y, x = (h // 16 + n // 16 * k) * 22, h % 16 * 25
            cell = out[y:y + 21, x:x + 24]
            cell[:] = bg
            cell[body[h]] = (68, 68, 68) if k == 0 else (108, 108, 108)
            if detail:
                cell[detail[h]] = (0, 0, 0)
    Image.fromarray(out).resize((16 * 25 * 3, out.shape[0] * 3), 0).save(sys.argv[6])
