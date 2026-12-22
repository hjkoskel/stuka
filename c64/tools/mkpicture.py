#!/usr/bin/env python3
"""mkpicture.py OUT [PNG] - draws the loading picture (boot/boot.s): a Ju 87
diving at dusk, from a small model of our own, as a multicolour bitmap.
OUT: bitmap 8000 B, screen 1000 B, colour RAM 1000 B, background 1 B."""
import math
import sys

import numpy as np

W, H, SS = 320, 200, 3                  # in hires pixels; a multicolour pixel is 2 wide
PEPTO = np.array([[0x00, 0x00, 0x00], [0xFF, 0xFF, 0xFF], [0x68, 0x37, 0x2B], [0x70, 0xA4, 0xB2], [0x6F, 0x3D, 0x86],
                  [0x58, 0x8D, 0x43], [0x35, 0x28, 0x79], [0xB8, 0xC7, 0x6F], [0x6F, 0x4F, 0x25], [0x43, 0x39, 0x00],
                  [0x9A, 0x67, 0x59], [0x44, 0x44, 0x44], [0x6C, 0x6C, 0x6C], [0x9A, 0xD2, 0x84], [0x6C, 0x5E, 0xB5],
                  [0x95, 0x95, 0x95]], float)

# ---- the model: metres; x to the nose, y to the left wing, z up
GREEN, DARK, BELLY, GLASS, FRAME, BLACK, WHITE, YELLOW, METAL = (
    (104, 146, 78), (74, 98, 62), (134, 160, 176), (170, 206, 214), (60, 66, 60), (18, 18, 18), (238, 238, 238), (206, 190, 70), (120, 120, 120))
faces = []                              # (4 points, colour)


def quad(a, b, c, d, colour):
    faces.append((np.array([a, b, c, d], float), colour))


def camo(p):
    """splinter pattern above, light blue below is decided by the caller"""
    x, y = p[0], p[1]
    return GREEN if math.sin(x * 1.7 + abs(y) * 1.1) + math.sin(abs(y) * 1.9 - x * .8) > 0 else DARK


def loft(rings, colour):
    """rings of points, joined"""
    for r, s in zip(rings, rings[1:]):
        n = len(r)
        for i in range(n):
            q = [r[i], r[(i + 1) % n], s[(i + 1) % n], s[i]]
            quad(*q, colour(np.mean(q, 0), q))


def body(stations, colour, n=20, power=2.0):
    rings = []
    for x, w, lo, hi in stations:
        mid, h = (lo + hi) / 2, (hi - lo) / 2
        ring = []
        for k in range(n):
            c, s = math.cos(2 * math.pi * k / n), math.sin(2 * math.pi * k / n)
            ring.append((x, w * math.copysign(abs(c) ** (2 / power), c), mid + h * math.copysign(abs(s) ** (2 / power), s)))
        rings.append(ring)
    loft(rings, colour)


def fine(stations, step):
    out = []
    for a, b in zip(stations, stations[1:]):
        n = max(1, round(max(abs(b[0] - a[0]), abs(b[1] - a[1]) if len(a) > 4 else 0) / step))
        out += [tuple(a[i] + (b[i] - a[i]) * k / n for i in range(len(a))) for k in range(n)]
    return out + [stations[-1]]


def cross(u, v, size):
    """a Balkenkreuz around 0, 0: black, a white edge"""
    u, v = abs(u) / size, abs(v) / size
    if max(u, v) > 1:
        return None
    if min(u, v) < .16:
        return BLACK
    return WHITE if min(u, v) < .34 else None


def model():
    def skin(p, _q):
        c = cross(p[0] + 2.7, p[2] - .1, .42) if abs(p[1]) > .15 else None
        if c:
            return c
        if 4.62 < p[0] < 4.9 and p[2] < -.1:
            return BLACK                                    # the radiator
        return BELLY if p[2] < -.22 else YELLOW if -3.9 < p[0] < -3.5 else camo(p)
    body(fine([(4.62, .44, -.72, .42), (4.0, .5, -.9, .5), (3.2, .52, -.78, .56), (2.4, .54, -.7, .6), (1.0, .52, -.66, .62), (-1.0, .44, -.5, .56),
               (-3.0, .3, -.28, .46), (-4.8, .14, -.05, .38), (-5.9, .05, .1, .32)], .16), skin, 24, 2.4)
    body([(4.62, .44, -.72, .42), (4.63, .01, -.2, -.1)], lambda p, q: BLACK if p[2] < -.12 else DARK)
    body([(4.6, .3, -.22, .38), (4.9, .26, -.18, .34), (5.15, .14, -.06, .22), (5.25, .01, .07, .09)], lambda p, q: YELLOW)
    body(fine([(2.45, .3, .5, .62), (1.95, .38, .5, 1.12), (.6, .42, .5, 1.28), (-.9, .4, .5, 1.22), (-1.9, .3, .4, .62)], .12),
         lambda p, q: FRAME if (p[0] * 1.9) % 1 < .3 or p[2] < .72 or p[2] > 1.2 else GLASS)

    def wing(side):
        def ring(y, z, lead, trail, thick):
            pts = [(0, 0), (.08, .55), (.3, 1), (.6, .7), (1, 0), (.6, -.35), (.3, -.5), (.08, -.4)]
            return [(lead + (trail - lead) * u, side * y, z + thick * v) for u, v in pts]
        st = [(.4, -.42, 2.25, -1.15, .27), (2.0, -.98, 2.05, -1.05, .27), (6.3, -.12, 1.45, -.35, .12), (6.9, 0, 1.0, .0, .04)]
        rows = []
        for a, b in zip(st, st[1:]):
            n = max(2, round((b[0] - a[0]) / .13))
            rows += [ring(*[a[i] + (b[i] - a[i]) * k / n for i in range(5)]) for k in range(n)]
        rows.append(ring(*st[-1]))
        split = []
        for r in rows:                  # the chord in smaller pieces, for the cross
            fine_r = []
            for a, b in zip(r, r[1:] + r[:1]):
                fine_r += [tuple(a[i] + (b[i] - a[i]) * k / 4 for i in range(3)) for k in range(4)]
            split.append(fine_r)

        def colour(p, q):
            under = np.cross(np.subtract(q[1], q[0]), np.subtract(q[3], q[0]))[2] * side > 0
            c = cross(p[0] - .5, abs(p[1]) - 4.7, .85)
            if c:
                return c
            return BELLY if under else camo(p)
        loft(split, colour)

        # the trousers and the wheel
        rings = []
        for z, half, x0, x1 in ((-.95, .2, 2.1, .7), (-1.4, .22, 2.12, .75), (-1.75, .27, 2.2, .7), (-2.1, .27, 2.15, .75), (-2.3, .16, 1.95, 1.0)):
            m, r = (x0 + x1) / 2, (x0 - x1) / 2
            rings.append([(m + r * math.cos(t), side * 2.05 + half * math.sin(t), z) for t in np.linspace(0, 2 * math.pi, 14, endpoint=False)])
        loft(rings, lambda p, q: BELLY if p[2] < -1.9 else GREEN)
        rings = [[(1.5 + r * math.cos(t), side * 2.05 + w, -2.2 + r * math.sin(t)) for t in np.linspace(0, 2 * math.pi, 14, endpoint=False)]
                 for w, r in ((-.12, .05), (-.12, .36), (.12, .36), (.12, .05))]
        loft(rings, lambda p, q: BLACK)
        # the siren, and the tail
        body([(2.6, .01, -1.31, -1.29), (2.45, .12, -1.42, -1.18), (2.1, .1, -1.4, -1.2)], lambda p, q: METAL, 8)
        for i in range(len(rows)):
            rows[i] = [(x, side * abs(y), z) for x, y, z in rows[i]]
        tail = [[(-4.8, side * y, .38 + t), (-5.2, side * y, .42 + t), (-6.05, side * y, .38), (-5.2, side * y, .34 - t)] for y, t in
                [(.05 + 2.4 * k / 8, .03) for k in range(9)]]
        loft(tail, lambda p, q: camo(p))
    wing(1)
    wing(-1)
    for side in (1, -1):
        for k in range(6):
            z0, z1 = .35 + 1.35 * k / 6, .35 + 1.35 * (k + 1) / 6
            lead = lambda z: -4.55 - (z - .35) * .55  # noqa: E731
            for m in range(6):
                a, b = m / 6, (m + 1) / 6
                pt = lambda f, z: (lead(z) + (-6.3 - lead(z)) * f, side * .05 * (1 - f), z)  # noqa: E731
                quad(pt(a, z0), pt(b, z0), pt(b, z1), pt(a, z1), camo((pt(a, z0)[0], z0 * 2)))
    # the bomb and the propeller
    body(fine([(2.3, .02, -1.2, -1.16), (2.1, .2, -1.38, -.98), (1.7, .27, -1.45, -.91), (.9, .25, -1.43, -.93), (.2, .06, -1.24, -1.12)], .3), lambda p, q: METAL, 12)
    for k in range(3):
        a = 2 * math.pi * k / 3 + .5
        c, s = math.cos(a), math.sin(a)
        for r0, r1, w0, w1 in ((.2, .8, .09, .16), (.8, 1.7, .16, .06)):
            q = [(4.98, r * c - w * s, .08 + r * s + w * c) for r, w in ((r0, -w0), (r0, w0), (r1, w1), (r1, -w1))]
            quad(*q, (70, 60, 44))


def rotation(yaw, pitch, roll):
    y, p, r = map(math.radians, (yaw, pitch, roll))
    cy, sy, cp, sp, cr, sr = math.cos(y), math.sin(y), math.cos(p), math.sin(p), math.cos(r), math.sin(r)
    roll_m = np.array([[1, 0, 0], [0, cr, -sr], [0, sr, cr]])
    pitch_m = np.array([[cp, 0, sp], [0, 1, 0], [-sp, 0, cp]])
    yaw_m = np.array([[cy, -sy, 0], [sy, cy, 0], [0, 0, 1]])
    return yaw_m @ pitch_m @ roll_m


def aircraft(img, centre, scale, yaw, pitch, roll, near=26.0):
    """into the picture: seen along +y (x to the right, z up), with a z-buffer"""
    h, w, _ = img.shape
    depth = np.full((h, w), 1e9)
    m = rotation(yaw, pitch, roll)
    sun = np.array([-.55, -.45, .7])
    sun /= np.linalg.norm(sun)
    for pts, colour in faces:
        p = pts @ m.T
        n = np.cross(p[2] - p[0], p[3] - p[1])
        size = np.linalg.norm(n)
        if size < 1e-9:
            continue
        n /= size
        if n[1] > 0:
            n = -n                      # both sides are painted
        light = .42 + .85 * max(0., float(n @ sun)) + .12 * n[2]
        f = near / (near + p[:, 1])
        sx, sy = centre[0] + p[:, 0] * f * scale, centre[1] - p[:, 2] * f * scale
        x0, x1 = max(0, int(sx.min())), min(w - 1, int(sx.max()) + 1)
        y0, y1 = max(0, int(sy.min())), min(h - 1, int(sy.max()) + 1)
        if x0 > x1 or y0 > y1:
            continue
        gx, gy = np.meshgrid(np.arange(x0, x1 + 1) + .5, np.arange(y0, y1 + 1) + .5)
        for t in ((0, 1, 2), (0, 2, 3)):
            ax, ay, bx, by, cx, cy = sx[t[0]], sy[t[0]], sx[t[1]], sy[t[1]], sx[t[2]], sy[t[2]]
            area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
            if abs(area) < 1e-9:
                continue
            u = ((bx - gx) * (cy - gy) - (cx - gx) * (by - gy)) / area
            v = ((cx - gx) * (ay - gy) - (ax - gx) * (cy - gy)) / area
            inside = (u >= -.001) & (v >= -.001) & (u + v <= 1.001)
            z = u * p[t[0], 1] + v * p[t[1], 1] + (1 - u - v) * p[t[2], 1]
            part = depth[y0:y1 + 1, x0:x1 + 1]
            hit = inside & (z < part)
            part[hit] = z[hit]
            img[y0:y1 + 1, x0:x1 + 1][hit] = np.clip(np.array(colour) * light, 0, 255)
    return depth < 1e9


# ---- what is behind it
def noise(h, w, cell, seed):
    r = np.random.RandomState(seed)
    g = r.rand(int(h / cell[0]) + 3, int(w / cell[1]) + 3)
    y, x = np.mgrid[0:h, 0:w]
    y, x = y / cell[0], x / cell[1]
    i, j = y.astype(int), x.astype(int)
    fy, fx = y - i, x - j
    fy, fx = fy * fy * (3 - 2 * fy), fx * fx * (3 - 2 * fx)
    return (g[i, j] * (1 - fx) + g[i, j + 1] * fx) * (1 - fy) + (g[i + 1, j] * (1 - fx) + g[i + 1, j + 1] * fx) * fy


def scene():
    h, w = H * SS, W * SS
    y, x = np.mgrid[0:h, 0:w] / SS
    stops = [(0, (50, 38, 116)), (45, (53, 40, 121)), (85, (108, 94, 181)), (118, (150, 110, 130)), (143, (200, 130, 90)), (160, (232, 196, 110)), (200, (240, 220, 130))]
    img = np.stack([np.interp(y, [s[0] for s in stops], [s[1][k] for s in stops]) for k in range(3)], -1)
    clouds = .6 * noise(h, w, (9 * SS, 60 * SS), 5) + .4 * noise(h, w, (4 * SS, 22 * SS), 6)
    c = np.clip((clouds - .56) * 6, 0, 1) * np.clip((y - 62) / 25, 0, 1) * np.clip((156 - y) / 20, 0, 1)
    img += (np.stack([np.interp(y, [60, 150], v) for v in ((120, 104), (112, 55), (190, 43))], -1) - img) * (c * .85)[..., None]
    # the ground, fires on it and their smoke
    hills = 163 + 5 * np.sin(x / 41) + 3 * np.sin(x / 13 + 1) + 1.5 * np.sin(x / 5)
    for fx, size in ((30, 1.0), (88, .5), (282, .75)):
        up = np.clip((164 - y) / 110, 0, 1.2)
        middle = fx + 46 * up ** 1.4 + 4 * np.sin(y / 7 + fx)
        wide = (3 + 26 * up) * size + 3
        s = np.clip(1.25 - np.abs(x - middle) / wide - .5 * up + .7 * (noise(h, w, (6 * SS, 7 * SS), int(fx)) - .5), 0, 1) * (y < 166) * np.clip((1.05 - up) * 3, 0, 1)
        img += (np.array([40, 34, 40]) - img) * np.clip(s * 1.6, 0, 1)[..., None]
    land = y > hills
    img[land] = np.array([22, 20, 10])
    img[land & (noise(h, w, (3 * SS, 9 * SS), 9) > .66)] = np.array([70, 58, 20])
    for fx, size in ((30, 1.0), (88, .5), (282, .75)):
        d = np.hypot((x - fx) / 9, (y - 164) / 6) / size
        flame = np.clip(1.3 - d + .6 * (noise(h, w, (3 * SS, 3 * SS), 3) - .5), 0, 1)[..., None]
        img += (np.array([250, 225, 120]) - img) * np.clip(flame * 1.7 - .5, 0, 1) + (np.array([190, 70, 40]) - img) * np.clip(flame * 1.5, 0, 1) * (flame < .55)
    return img


GLYPHS = {                              # on a grid of 10 x 14; strokes are 3 wide
    "S": [[(2, 0), (10, 0), (10, 3), (3, 3), (3, 5.5), (8, 5.5), (10, 7.5), (10, 12), (8, 14), (0, 14), (0, 11), (7, 11), (7, 8.5), (2, 8.5), (0, 6.5), (0, 2)]],
    "T": [[(0, 0), (10, 0), (10, 3), (6.5, 3), (6.5, 14), (3.5, 14), (3.5, 3), (0, 3)]],
    "U": [[(0, 0), (3, 0), (3, 11), (7, 11), (7, 0), (10, 0), (10, 12), (8, 14), (2, 14), (0, 12)]],
    "K": [[(0, 0), (3, 0), (3, 5), (6.5, 0), (10, 0), (5.6, 6.6), (10, 14), (6.6, 14), (3, 8.4), (3, 14), (0, 14)]],
    "A": [[(3, 0), (7, 0), (10, 14), (7, 14), (6.4, 10.8), (3.6, 10.8), (3, 14), (0, 14)], [(4.1, 8), (5.9, 8), (5, 3.4)]],
}


def inside(poly, x, y):
    odd = np.zeros(x.shape, bool)
    for (ax, ay), (bx, by) in zip(poly, poly[1:] + poly[:1]):
        if ay != by:
            odd ^= ((ay > y) != (by > y)) & (x < (bx - ax) * (y - ay) / (by - ay) + ax)
    return odd


def title(img, left, top, size, gap):
    h, w, _ = img.shape
    y, x = np.mgrid[0:h, 0:w] / SS
    mask = np.zeros((h, w), bool)
    for i, c in enumerate("STUKA"):
        gx, gy = (x - left) / size - i * (10 + gap), (y - top) / size
        for k, poly in enumerate(GLYPHS[c]):
            mask = mask & ~inside(poly, gx, gy) if k else mask | inside(poly, gx, gy)
    shadow = np.zeros_like(mask)
    for dx in range(-2, 7):
        for dy in range(-2, 5):
            shadow |= np.roll(mask, (dy * SS // 2 + (dy > 0), dx * SS // 2), (0, 1))
    img[shadow] = (8, 6, 16)
    t = ((y - top) / size / 14)[..., None]
    shade = np.where(t < .5, 255 - t * 60, 200 - (t - .5) * 90)
    img[mask] = (np.array([1., .93, .62]) * shade)[mask]


# ---- to the C64
def convert(img):
    """each cell of 4 x 8 pixels: black and the three colours that fit best"""
    small = img.reshape(H, SS, W // 2, 2 * SS, 3).mean((1, 3))
    bayer = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - .47
    wanted = small + (np.tile(bayer, (H // 4, W // 8))[..., None] * 36)
    weigh = np.array([.55, .75, .4])
    dist = (((wanted[:, :, None] - PEPTO) * weigh) ** 2).sum(-1)
    pixels, screen, colours = np.zeros((H, W // 2), int), np.zeros(1000, int), np.zeros(1000, int)
    out = bytearray()
    for cell in range(1000):
        r, c = divmod(cell, 40)
        d = dist[r * 8:r * 8 + 8, c * 4:c * 4 + 4].reshape(32, 16)
        chosen = []
        for _ in range(3):              # one after the other, whichever helps most
            now = d[:, [0] + chosen].min(1)
            gain = [np.minimum(now, d[:, k]).sum() for k in range(16)]
            chosen.append(int(np.argmin(gain)))
        for _ in range(2):              # and once more, each against the others
            for i in range(3):
                now = d[:, [0] + chosen[:i] + chosen[i + 1:]].min(1)
                chosen[i] = int(np.argmin([np.minimum(now, d[:, k]).sum() for k in range(16)]))
        chosen.sort()                   # similar cells pack better
        if r == 24:                     # the bar's row
            chosen, d = [11, 11, 11], np.full((32, 16), 9.)
            d[:8] = d[24:] = np.eye(16)[0] * -9 + 9
            d[8:24, 11] = 0
        pick = d[:, [0] + chosen].argmin(1)
        screen[cell], colours[cell] = chosen[0] << 4 | chosen[1], chosen[2]
        out += bytes(int("".join("%d%d" % (v >> 1, v & 1) for v in row), 2) for row in pick.reshape(8, 4))
        pixels[r * 8:r * 8 + 8, c * 4:c * 4 + 4] = np.array([0] + chosen)[pick].reshape(8, 4)
    return bytes(out) + bytes(screen.tolist()) + bytes(colours.tolist()) + b"\0", pixels


def main():
    model()
    img = scene()
    aircraft(img, (196 * SS, 92 * SS), 15.2 * SS, 200, 40, -28)
    title(img, 14, 12, 2.6, 2.2)
    data, pixels = convert(img)
    open(sys.argv[1], "wb").write(data)
    if len(sys.argv) > 2:
        from PIL import Image
        Image.fromarray(PEPTO[np.repeat(np.repeat(pixels, 6, 1), 3, 0)].astype(np.uint8)).save(sys.argv[2])
        Image.fromarray(np.clip(img, 0, 255).astype(np.uint8)).save(sys.argv[2].replace(".png", "-full.png"))


if __name__ == "__main__":
    main()
