#!/usr/bin/env python3
# Stuka - a side-view dive bomber game.
# Copyright (C) 2026  Stuka authors
# Licensed under the GNU GPL version 3 or later; see COPYING.
#
# Generates data/gfx/sprites.spr (ASCII-art sprites). The output file is
# the real asset and may be edited by hand; this script is a convenient
# starting point for the programmer art.

import sys

LEGEND = [
    # char, palette index, tag
    ('k', 136, ''), ('G', 128, ''), ('g', 129, ''), ('h', 141, ''),
    ('u', 130, ''), ('U', 131, ''), ('s', 143, ''), ('c', 132, ''),
    ('f', 133, ''), ('y', 134, ''), ('w', 135, ''), ('p', 137, ''),
    ('m', 138, ''), ('e', 140, ''),
    ('o', 139, 'bomb'), ('b', 138, 'bomb'), ('O', 139, 'wingbomb'), ('B', 138, 'brake'),
    ('N', 133, 'brake'),
    ('X', 136, 'bomb'), ('Z', 136, 'wingbomb'),
    ('Q', 138, 'gun'), ('q', 136, 'gun'),
    # retractable undercarriage of the fighters, on the brake layer (they
    # have no dive brakes): tyres and legs
    ('J', 136, 'brake'), ('K', 138, 'brake'),
    # buildings and props
    ('1', 152, ''), ('2', 154, ''), ('3', 156, ''), ('4', 158, ''),   # wood
    ('5', 160, ''), ('6', 162, ''), ('7', 164, ''), ('8', 166, ''),   # concrete
    ('r', 169, ''), ('R', 172, ''),                                   # reds
    ('v', 144, ''), ('V', 147, ''), ('W', 150, ''),                   # soviet olive
    ('t', 176, ''), ('T', 179, ''), ('Y', 182, ''),                   # metal
    ('d', 3, ''), ('D', 2, ''),                                       # ui greys
    ('n', 151, ''),                                                   # darkest olive
    ('a', 181, ''), ('A', 183, ''),                                   # track links (animated)
    ('j', 150, ''),
    ('x', 1, ''),
    # German 1943 dark yellow (dunkelgelb): the wheat ramp, which no
    # season changes
    ('i', 185, ''), ('I', 187, ''), ('l', 189, ''), ('L', 191, ''),
]


class Grid:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.g = [['.'] * w for _ in range(h)]

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.g[y][x] = c

    def rect(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.put(x, y, c)

    def hline(self, x0, x1, y, c):
        self.rect(x0, y, x1, y, c)

    def line(self, x0, y0, x1, y1, c):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for i in range(n + 1):
            self.put(int(round(x0 + (x1 - x0) * i / n)), int(round(y0 + (y1 - y0) * i / n)), c)

    def vline(self, x, y0, y1, c):
        self.rect(x, y0, x, y1, c)

    def poly(self, pts, c):
        # scanline fill, pixel centres
        ys = [p[1] for p in pts]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            yc = y + 0.5
            xs = []
            n = len(pts)
            for i in range(n):
                (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
                if (y0 <= yc < y1) or (y1 <= yc < y0):
                    xs.append(x0 + (yc - y0) * (x1 - x0) / (y1 - y0))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for x in range(int(round(xs[i])), int(round(xs[i + 1]))):
                    self.put(x, y, c)

    def outline(self, c='k'):
        # Dark outline on transparent pixels next to the shape. The outline
        # of a tagged part (bomb, wing bombs) gets the same tag, so it
        # disappears with the part; untagged neighbours win.
        tagged = {'o': 'X', 'b': 'X', 'O': 'Z'}
        add = []
        for y in range(self.h):
            for x in range(self.w):
                if self.g[y][x] != '.':
                    continue
                best = None
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    xx, yy = x + dx, y + dy
                    if not (0 <= xx < self.w and 0 <= yy < self.h):
                        continue
                    n = self.g[yy][xx]
                    if n in '.pNBXZJK':
                        continue
                    if n in tagged:
                        if best is None:
                            best = tagged[n]
                    else:
                        best = c
                if best:
                    add.append((x, y, best))
        for x, y, ch in add:
            self.g[y][x] = ch

    def rows(self):
        return [''.join(r) for r in self.g]


def ju87(gun_pods=False, d_series=False):
    """Ju 87 side view facing right, pivot near the wing root.
    d_series: the Ju 87D, with its 20 mm wing cannon (Ju 87D-5)."""
    g = Grid(40, 17)
    # fin and rudder
    g.poly([(2, 8), (2, 3), (3, 1.5), (6, 1.5), (8, 4), (9, 7.5)], 'g')
    g.vline(3, 2, 7, 'G')
    g.vline(6, 3, 6, 'h')
    # fuselage
    g.poly([(2, 7.5), (12, 6.5), (28, 6), (34, 6.2), (37, 7), (38.5, 8.5), (37, 10),
            (33, 10.5), (27, 10.5), (14, 10), (2, 9)], 'g')
    for x in range(3, 34):
        if (x // 4) % 2 == 0:
            g.put(x, 7, 'G')
        if (x // 5) % 2 == 1:
            g.put(x, 8, 'G')
    # underside light blue
    g.poly([(2, 8.5), (14, 9.2), (27, 9.6), (36, 9.4), (37, 10), (33, 10.5), (27, 10.5),
            (14, 10), (2, 9)], 'u')
    # engine cowling, exhaust stubs
    g.rect(30, 7, 36, 8, 'G')
    g.hline(29, 35, 6, 'h')
    for x in (31, 33, 35):
        g.put(x, 8, 'e')
    # chin radiator
    g.poly([(29, 10.2), (35, 10), (34.5, 12), (30, 12)], 'G')
    g.hline(30, 34, 11, 'k')
    # spinner and propeller blur
    g.rect(38, 8, 38, 9, 'm')
    for y in range(0, 17):
        if y % 2 == 0 or 6 <= y <= 11:
            g.put(39, y, 'p')
    # canopy greenhouse
    g.poly([(13, 6.6), (15, 4), (26, 4), (28, 6.3)], 'c')
    for x in (17, 20, 23):
        g.vline(x, 4, 6, 'f')
    g.hline(15, 26, 4, 'f')
    # Balkenkreuz
    g.rect(9, 6, 11, 10, 'w')
    g.rect(8, 7, 12, 9, 'w')
    g.vline(10, 6, 10, 'k')
    g.hline(8, 12, 8, 'k')
    # yellow fuselage band (Eastern Front)
    g.vline(6, 7, 8, 'y')
    # horizontal stabiliser (edge on) and strut
    g.hline(0, 8, 8, 'h')
    g.put(4, 9, 'm')
    # tail wheel
    g.put(4, 10, 'k')
    # wing seen edge-on: the inverted gull root sits low
    g.hline(15, 31, 10, 'G')
    g.hline(16, 30, 11, 'u')
    # big trousered undercarriage, canted forward
    g.poly([(23, 10.5), (27, 10.5), (29.5, 15), (28.5, 16), (24.5, 16), (23, 13)], 'g')
    g.vline(26, 11, 14, 'h')
    g.hline(24, 28, 15, 'G')
    g.hline(25, 28, 16, 'k')
    # dive brakes (shown when extended) hang under the outer wing
    g.vline(19, 12, 14, 'B')
    g.vline(21, 12, 14, 'B')
    g.hline(19, 21, 12, 'N')
    if d_series:
        # MG 151/20 barrels ahead of the wing's leading edge
        g.hline(31, 34, 11, 'k')
        # the D's longer, sloping rear canopy
        g.poly([(11, 6.8), (13, 5), (15, 4), (16, 6.6)], 'c')
    if gun_pods:
        # BK 3.7 gun pods under the wings, barrels well past the nose
        g.rect(15, 12, 27, 13, 'Q')
        g.hline(27, 37, 12, 'q')
        g.hline(15, 26, 13, 'q')
    else:
        # wing bombs
        g.rect(14, 12, 17, 12, 'O')
        # centre bomb on its crutch
        g.poly([(10, 11), (20, 11), (21.5, 12), (20, 13), (10, 13)], 'o')
        g.hline(11, 19, 11, 'b')
        g.vline(9, 10, 14, 'o')
        g.put(15, 10, 'o')
    g.outline('k')
    return g, 20, 9


def _cross(g, x, y):
    """a small Balkenkreuz centred on (x, y)"""
    g.rect(x - 1, y - 1, x + 1, y + 1, 'w')
    g.vline(x, y - 1, y + 1, 'k')
    g.hline(x - 1, x + 1, y, 'k')


def _prop(g, x):
    for y in range(0, g.h):
        if y % 2 == 0 or 4 <= y <= 9:
            g.put(x, y, 'p')


def bf109(variant):
    """Bf 109 E, F, G or K side view facing right; the gear on the brake
    layer, an SC 250 on the centre bomb layer."""
    grey = variant in 'fg'
    top, mot = ('T', 'Y') if grey else ('g', 'G')
    g = Grid(36, 14)
    # fin and rudder: square-ish on the E, rounded later
    if variant == 'e':
        g.poly([(1, 6), (1, 2), (2, 1), (5, 1), (6, 3.5), (6.5, 6)], top)
    else:
        g.poly([(1, 6), (1, 2.5), (2.5, 1), (4.5, 1), (5.8, 3), (6.5, 6)], top)
    g.vline(4, 2, 5, mot)
    # fuselage, slim, the cowling up to the spinner
    g.poly([(1, 5.5), (8, 5), (16, 4.3), (24, 4.0), (29, 4.3), (32, 5.2), (33.5, 6.5), (32, 8.2),
            (24, 8.6), (14, 8.3), (6, 7.4), (1, 6.8)], top)
    for x in range(3, 30, 5):                      # mottle
        g.put(x, 5 if x % 2 else 6, mot)
    g.poly([(1, 6.6), (14, 7.6), (24, 8.0), (32, 7.8), (32, 8.2), (24, 8.6), (14, 8.3), (6, 7.4),
            (1, 6.8)], 'u')
    # canopy: the E's heavy frames, a clearer hood on the G and K
    g.poly([(15, 4.4), (16.5, 2.4), (21.5, 2.4), (22.5, 4.2)], 'c')
    g.hline(16, 21, 2, 'f')
    for x in ((17, 19, 21) if variant in 'ef' else (17,)):
        g.vline(x, 2, 4, 'f')
    # cowling and exhausts
    g.hline(25, 31, 4, mot)
    for x in (26, 28, 30):
        g.put(x, 5, 'e')
    if variant in 'gk':
        g.put(26, 3, top)                          # the Beulen over the MG 131s
        g.put(27, 3, mot)
    # spinner: blunt on the E, long and pointed later
    if variant == 'e':
        g.rect(33, 5, 34, 7, 'm')
    else:
        g.poly([(33, 5), (34, 5.5), (35.2, 6.5), (34, 7.5), (33, 8)], 'm')
    _prop(g, 35)
    # tailplane (strut-braced on the E) and markings
    g.hline(0, 6, 5, 'h')
    if variant == 'e':
        g.put(3, 6, 'm')
    g.vline(6, 5, 7, 'y')                          # Eastern Front band
    _cross(g, 10, 6)
    # low wing edge-on, radiators under it
    g.hline(13, 24, 8, mot)
    g.hline(14, 23, 9, 'u')
    g.hline(16, 19, 10 if variant == 'e' else 9, mot)
    # SC 250 on the ETC rack
    g.poly([(12, 10), (18, 10), (19.5, 10.8), (18, 11.6), (12, 11.6)], 'o')
    g.vline(11, 9, 12, 'o')
    g.hline(13, 17, 10, 'b')
    # undercarriage (shown on the ground): narrow track, legs splayed
    g.line(22, 9, 21, 11, 'K')
    g.rect(20, 11, 22, 12, 'J')
    g.put(3, 7, 'K')
    g.put(3, 8, 'J')
    g.outline('k')
    return g, 17, 6


def fw190(variant):
    """Fw 190 A, F (bombs) or D (the long nose)."""
    longnose = variant == 'd'
    n = 4 if longnose else 0                       # nose extension
    grey = variant in 'af'
    top, mot = ('T', 'Y') if grey else ('g', 'G')
    g = Grid(36 + n, 14)
    g.poly([(1, 6), (1, 2.5), (2.5, 1.2), (5, 1.5), (6, 4), (6.5, 6)], top)
    g.vline(4, 2, 5, mot)
    if longnose:
        # in-line Jumo 213: a slimmer, longer cowling with the annular
        # radiator ring at the front
        g.poly([(1, 5.5), (10, 4.8), (18, 4.2), (26, 3.8), (34, 3.8), (36, 4.4), (36, 8.8),
                (34, 9.2), (24, 9.0), (14, 8.5), (6, 7.6), (1, 6.8)], top)
        g.vline(35, 4, 8, 'k')
        for x in range(27, 34, 2):
            g.put(x, 7, 'e')
    else:
        # the BMW 801 radial: a big round cowling
        g.poly([(1, 5.5), (10, 4.8), (18, 4.2), (25, 3.6), (31, 3.4), (32.5, 4), (32.5, 9),
                (31, 9.4), (24, 9.0), (14, 8.5), (6, 7.6), (1, 6.8)], top)
        g.vline(32, 4, 8, 'k')
        g.rect(26, 4, 30, 4, mot)
        g.put(25, 8, 'e')
        g.put(26, 8, 'e')
    for x in range(3, 26, 5):
        g.put(x, 5 if x % 2 else 6, mot)
    g.poly([(1, 6.6), (14, 7.8), (24, 8.4), (31 + n, 8.6), (31 + n, 9.2), (24, 9.0), (14, 8.5), (6, 7.6),
            (1, 6.8)], 'u')
    # bubble canopy
    g.poly([(14, 4.5), (15.5, 2.4), (20, 2.2), (22.5, 3.8), (23, 4.2)], 'c')
    g.hline(16, 20, 2, 'f')
    g.vline(21, 3, 4, 'f')
    # spinner and propeller
    sx = 32.5 + n
    g.poly([(sx, 5), (sx + 1.5, 6.3), (sx + 1.5, 6.8), (sx, 8)], 'm')
    _prop(g, int(sx) + 2)
    g.hline(0, 6, 5, 'h')
    g.vline(7, 5, 7, 'y')
    _cross(g, 10, 6)
    # wing
    g.hline(12, 25, 8, mot)
    g.hline(13, 24, 9, 'u')
    if variant == 'f':
        # SC 500 under the fuselage, SC 50s under the wings
        g.poly([(12, 10), (20, 10), (21.5, 10.9), (20, 11.8), (12, 11.8)], 'o')
        g.vline(11, 9, 12, 'o')
        g.hline(14, 19, 10, 'b')
        g.rect(16, 10, 18, 10, 'O')
    # wide-track undercarriage at the wing's leading edge
    g.line(25, 9, 24, 11, 'K')
    g.rect(23, 11, 25, 12, 'J')
    g.put(3, 7, 'K')
    g.put(3, 8, 'J')
    g.outline('k')
    return g, 17, 6


def me262(bomber):
    """Me 262: the shark-like fuselage, a Jumo 004 under each wing; the
    A-2a carries two SC 250 under the nose (the wing bomb layer)."""
    g = Grid(41, 14)
    g.poly([(1, 6.5), (2, 2.5), (3.5, 1), (6, 1.2), (7, 4), (8, 6)], 'g')   # swept fin
    g.vline(4, 2, 5, 'G')
    g.poly([(2, 6), (12, 5), (22, 4.2), (30, 4.5), (36, 5.5), (39, 6.8), (36, 8), (28, 8.6), (16, 8.4),
            (6, 7.5), (2, 7)], 'g')
    for x in range(4, 34, 4):
        g.put(x, 5 if x % 3 else 6, 'G')
    g.poly([(2, 6.8), (16, 7.8), (28, 8.0), (36, 7.6), (36, 8), (28, 8.6), (16, 8.4), (6, 7.5),
            (2, 7)], 'u')
    g.poly([(17, 4.4), (18.5, 2.6), (23, 2.6), (25, 4.3)], 'c')
    g.hline(19, 23, 2, 'f')
    g.vline(21, 2, 4, 'f')
    g.hline(0, 6, 4, 'h')                          # tailplane, high on the fin
    g.vline(8, 6, 7, 'y')
    _cross(g, 12, 6)
    # wing and the engine nacelle under it
    g.hline(14, 28, 8, 'G')
    g.poly([(13, 9), (27, 9), (29.5, 9.6), (29.5, 11.4), (27, 11.8), (15, 11.8), (13, 11)], 'G')
    g.hline(15, 27, 9, 'g')
    g.vline(30, 10, 11, 'k')                       # intake
    g.rect(11, 10, 12, 10, 'm')                    # exhaust cone
    if bomber:
        g.poly([(30, 9), (35, 9), (36.5, 9.6), (35, 10.4), (30, 10.4)], 'O')
        g.vline(29, 8, 11, 'O')
    # tricycle undercarriage: the nose wheel, the main wheels behind the nacelle
    g.line(37, 8, 37, 11, 'K')
    g.rect(36, 11, 38, 12, 'J')
    g.rect(20, 12, 22, 12, 'J')
    g.outline('k')
    return g, 20, 6


def bomb(big):
    if big:
        g = Grid(11, 5)
        g.rect(2, 1, 9, 3, 'o')
        g.put(10, 2, 'o')
        g.hline(3, 8, 1, 'h')
        g.vline(0, 0, 4, 'k')
        g.vline(1, 1, 3, 'k')
        return g, 5, 2
    g = Grid(6, 3)
    g.rect(1, 0, 5, 2, 'o')
    g.vline(0, 0, 2, 'k')
    return g, 3, 1


def building(kind):
    if kind == 'hangar':
        g = Grid(44, 20)
        # curved wooden roof
        g.poly([(1, 19), (1, 9), (6, 4), (14, 1), (30, 1), (38, 4), (43, 9), (43, 19)], '2')
        for x in range(2, 42, 3):
            g.vline(x, 3, 18, '3')
        g.hline(4, 40, 4, '1')
        g.rect(9, 10, 34, 19, '4')        # dark door opening
        g.rect(9, 10, 34, 10, '3')
        g.vline(21, 11, 19, '3')
        # red star
        g.rect(20, 5, 23, 6, 'r')
        g.rect(21, 4, 22, 7, 'r')
        return g, 22, 19
    if kind == 'barracks':
        g = Grid(34, 15)
        g.poly([(0, 6), (6, 0), (28, 0), (34, 6)], 'R')
        g.rect(2, 6, 31, 14, '2')
        for x in range(4, 30, 6):
            g.rect(x, 8, x + 2, 10, 'c')
        g.rect(15, 9, 18, 14, '4')
        return g, 17, 14
    if kind == 'fueltank':
        g = Grid(22, 16)
        g.rect(1, 3, 20, 15, '6')
        g.poly([(1, 3), (5, 0), (16, 0), (20, 3)], '5')
        g.rect(1, 6, 20, 7, '7')
        g.vline(16, 3, 15, '7')
        g.rect(3, 9, 8, 11, 'r')
        return g, 11, 15
    if kind == 'bunker':
        g = Grid(26, 10)
        g.poly([(0, 9), (4, 2), (22, 2), (26, 9)], '7')
        g.hline(4, 21, 2, '5')
        g.rect(9, 5, 17, 6, 'x')
        return g, 13, 9
    if kind == 'depot':
        g = Grid(30, 12)
        for i, x in enumerate(range(0, 30, 6)):
            h = 5 + (i * 3) % 4
            g.rect(x, 11 - h, x + 5, 11, 'v' if i % 2 else 'V')
            g.hline(x, x + 5, 11 - h, 'W')
        g.rect(12, 2, 17, 11, '1')
        g.hline(12, 17, 2, '3')
        return g, 15, 11
    raise ValueError(kind)


def circle(g, cx, cy, r, c):
    for y in range(int(cy - r) - 1, int(cy + r) + 2):
        for x in range(int(cx - r) - 1, int(cx + r) + 2):
            if (x - cx) ** 2 + (y - cy) ** 2 <= r * r + 0.3:
                g.put(x, y, c)


def tracks(g, x0, x1, y0, y1, wheels, r):
    """Track run with road wheels; links alternate for the animation."""
    g.rect(x0 + 1, y0, x1 - 1, y1, 'x')
    g.vline(x0, y0 + 1, y1 - 1, 'x')
    g.vline(x1, y0 + 1, y1 - 1, 'x')
    for x in range(x0 + 1, x1):
        c = 'a' if x % 2 else 'A'
        g.put(x, y0, c)
        g.put(x, y1, c)
    for wx in wheels:
        circle(g, wx, (y0 + y1) / 2.0, r, 'T')
        g.put(int(wx), int((y0 + y1) / 2.0 + 0.5), 'Y')


def tank(kind):
    if kind == 't34':
        g = Grid(28, 11)
        tracks(g, 1, 22, 7, 10, [4, 8, 12, 16, 20], 1.4)
        g.poly([(1, 7.5), (3, 4), (18, 4), (23.5, 6.8), (23, 7.5)], 'V')
        g.hline(3, 18, 4, 'v')
        g.poly([(9, 4), (10, 1), (16, 1), (18, 4)], 'V')
        g.hline(10, 16, 1, 'v')
        g.put(12, 0, 'n')
        g.put(13, 0, 'n')
        g.hline(18, 27, 2, 'n')
        g.put(14, 2, 'r')
        return g, 12, 10
    if kind == 'kv1':
        g = Grid(28, 13)
        tracks(g, 1, 24, 9, 12, [4, 8, 12, 16, 20], 1.4)
        g.rect(2, 5, 24, 8, 'V')
        g.hline(2, 24, 5, 'v')
        g.poly([(24, 5), (26, 7), (25, 9), (24, 9)], 'V')
        g.rect(7, 1, 17, 4, 'V')
        g.hline(7, 17, 1, 'v')
        g.vline(17, 1, 4, 'W')
        g.hline(18, 23, 3, 'n')
        g.put(11, 0, 'n')
        g.put(12, 0, 'n')
        g.put(12, 3, 'r')
        return g, 13, 12
    if kind == 't70':
        # light tank: low hull, small one-man turret set to the left
        g = Grid(22, 9)
        tracks(g, 1, 17, 6, 8, [3.5, 7, 10.5, 14], 1.0)
        g.poly([(1, 6.5), (2, 3), (15, 3), (18, 5.5), (17, 6.5)], 'V')
        g.hline(2, 15, 3, 'v')
        g.rect(6, 1, 11, 2, 'V')
        g.hline(6, 11, 1, 'v')
        g.hline(12, 17, 1, 'n')
        g.put(8, 0, 'n')
        return g, 9, 8
    if kind == 'su122':
        # assault gun: a T-34 chassis with a fixed casemate and a stubby
        # 122 mm howitzer in a big mantlet
        g = Grid(28, 11)
        tracks(g, 1, 22, 7, 10, [4, 8, 12, 16, 20], 1.4)
        g.poly([(1, 7.5), (3, 4), (12, 2), (20, 2), (23.5, 6.8), (23, 7.5)], 'V')
        g.hline(12, 20, 2, 'v')
        g.line(3, 4, 12, 2, 'v')
        g.poly([(20, 2), (22, 2), (23, 5), (21, 5)], 'n')
        g.rect(22, 3, 26, 4, 'n')
        g.put(9, 1, 'n')
        g.put(10, 1, 'n')
        g.put(15, 4, 'r')
        return g, 12, 10
    if kind == 't26':
        g = Grid(20, 9)
        tracks(g, 1, 16, 6, 8, [3.5, 6.5, 9.5, 12.5], 0.9)
        g.rect(2, 3, 16, 5, 'V')
        g.hline(2, 16, 3, 'v')
        g.rect(8, 1, 13, 3, 'V')
        g.hline(8, 13, 1, 'v')
        g.hline(14, 19, 2, 'n')
        return g, 9, 8
    raise ValueError(kind)


def german_tank(kind):
    """Panzer IV H and StuG III G, 1943: dark yellow, side skirts, a white
    cross, and the red air-recognition panel on the rear deck."""
    if kind == 'pz4':
        g = Grid(32, 12)
        tracks(g, 1, 22, 8, 11, [3, 5.5, 8, 10.5, 13, 15.5, 18, 20.5], 0.9)
        g.poly([(1, 8.5), (1, 5), (23, 5), (24.5, 7.5), (23, 8.5)], 'I')
        g.hline(1, 23, 5, 'i')
        g.rect(3, 6, 21, 8, 'I')                  # Schuerzen over the tracks
        for x in (7, 11, 15, 19):
            g.vline(x, 6, 8, 'l')
        g.hline(3, 21, 8, 'l')
        g.poly([(8, 5), (9, 2), (17, 2), (18.5, 5)], 'I')   # turret
        g.hline(9, 17, 2, 'i')
        g.rect(7, 3, 8, 4, 'l')                   # turret skirt
        g.rect(9, 1, 10, 1, 'L')                  # cupola
        g.hline(18, 30, 3, 'Y')                   # long 7.5 cm KwK 40
        g.vline(31, 2, 4, 'Y')                    # muzzle brake
        g.hline(2, 5, 4, 'r')                     # air recognition panel
        _cross(g, 13, 7)
        return g, 12, 11
    if kind == 'stug3':
        g = Grid(30, 10)
        tracks(g, 1, 20, 6, 9, [3, 5.5, 8, 10.5, 13, 15.5, 18], 0.9)
        g.poly([(1, 6.5), (1, 4), (21, 4), (22.5, 5.5), (21, 6.5)], 'I')
        g.rect(3, 5, 19, 6, 'I')
        for x in (7, 11, 15):
            g.vline(x, 5, 6, 'l')
        g.poly([(5, 4), (7, 1), (16, 1), (18.5, 4)], 'I')   # the low casemate
        g.hline(7, 16, 1, 'i')
        g.rect(17, 2, 18, 4, 'l')                 # Saukopf mantlet
        g.hline(19, 28, 3, 'Y')
        g.vline(29, 2, 4, 'Y')
        g.hline(2, 4, 3, 'r')
        _cross(g, 11, 5)
        return g, 11, 9
    raise ValueError(kind)


def zis3():
    """ZiS-3 76 mm divisional gun: low shield, long barrel, split trail."""
    g = Grid(22, 9)
    g.line(1, 8, 9, 5, 'W')                       # trail
    g.line(2, 8, 9, 6, 'V')
    g.poly([(9, 2), (12, 1), (12, 7), (9, 7)], 'V')   # shield
    g.vline(9, 2, 7, 'W')
    g.hline(12, 20, 3, 'n')                       # barrel
    g.vline(21, 2, 4, 'n')                        # muzzle brake
    circle(g, 11, 7, 1.5, 'x')                    # wheel
    g.put(11, 7, 't')
    return g, 10, 8


def truck(bowser):
    g = Grid(21, 11)
    g.hline(1, 19, 7, 'n')                  # chassis
    if bowser:
        g.rect(1, 3, 12, 6, 'Y')
        g.hline(2, 11, 3, 't')
        g.vline(1, 4, 5, 'T')
        g.vline(12, 4, 5, 'T')
        g.rect(5, 2, 6, 2, 'T')
    else:
        g.rect(1, 3, 12, 6, '2')
        g.hline(1, 12, 3, '1')
        g.hline(1, 12, 5, '3')
    g.rect(13, 1, 17, 6, 'V')               # cab
    g.hline(13, 17, 1, 'v')
    g.rect(15, 2, 16, 3, 'c')
    g.poly([(17, 3.5), (20, 4), (20, 7), (17, 7)], 'V')   # hood
    g.put(20, 6, 'x')
    for wx in (4, 9, 16):
        circle(g, wx, 8.5, 1.5, 'x')
        g.put(wx, 8, 't')
    return g, 10, 10


def loco():
    g = Grid(31, 15)
    g.rect(10, 4, 27, 9, 'x')               # boiler
    g.hline(10, 27, 4, 'D')
    g.hline(10, 27, 5, 'D')
    for x in (14, 20, 25):
        g.vline(x, 4, 9, 'd')
    g.rect(26, 3, 28, 9, 'x')               # smokebox
    g.put(28, 6, 'r')
    g.rect(24, 0, 26, 3, 'x')               # chimney
    g.hline(23, 27, 0, 'x')
    g.rect(18, 2, 20, 3, 'x')               # dome
    g.rect(2, 1, 9, 9, 'x')                 # cab
    g.hline(1, 10, 0, 'D')
    g.rect(4, 3, 7, 5, 'c')
    g.hline(1, 29, 10, 'r')                 # frame
    g.poly([(28, 10), (30, 10), (30, 13), (27, 13)], 'D')  # pilot
    for wx in (12, 17, 22):
        circle(g, wx, 12, 2.2, 'R')
        g.put(wx, 12, 'x')
    for wx in (4, 8):
        circle(g, wx, 12.5, 1.4, 'R')
    g.hline(12, 22, 12, 'D')                # coupling rod
    return g, 15, 14


def wagon(kind):
    g = Grid(24, 13)
    if kind == 'tankcar':
        g.rect(2, 3, 21, 8, 'D')
        g.hline(3, 20, 3, 'd')
        g.vline(1, 4, 7, 'D')
        g.vline(22, 4, 7, 'D')
        g.rect(10, 1, 13, 2, 'D')
        g.hline(4, 19, 6, 'x')
    else:
        body = 'V' if kind == 'ammocar' else '2'
        g.rect(1, 1, 22, 9, body)
        g.hline(1, 22, 0, '1' if body == '2' else 'v')
        for x in range(3, 22, 3):
            g.vline(x, 1, 9, '3' if body == '2' else 'W')
        g.rect(9, 2, 14, 9, '4' if body == '2' else 'n')
        if kind == 'ammocar':
            g.hline(1, 22, 4, 'r')
            g.rect(4, 6, 6, 7, 'r')
            g.rect(17, 6, 19, 7, 'r')
    g.hline(1, 22, 10, 'x')
    for wx in (4, 7, 16, 19):
        circle(g, wx, 11.5, 1.2, 'x')
        g.put(wx, 11, 't')
    return g, 12, 12


def from_rows(rows, px, py):
    """A sprite drawn directly as legend characters ('.' or ' ' = clear)."""
    w = max(len(r) for r in rows)
    g = Grid(w, len(rows))
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch not in ' .':
                g.put(x, y, ch)
    return g, px, py


def sandbags(g, x0, x1, y0, y1):
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            g.put(x, y, '3' if (x + (y % 2) * 2) % 4 else '4')


def aa_gun(kind):
    """Gun mounts; the barrel is drawn by the game at the gun's elevation."""
    if kind == 'dshk':
        g = Grid(15, 7)
        sandbags(g, 0, 2, 3, 6)
        sandbags(g, 12, 14, 3, 6)
        g.hline(1, 13, 6, '4')
        g.line(7, 2, 4, 6, 'x')            # tripod
        g.line(7, 2, 10, 6, 'x')
        g.vline(7, 2, 6, 'x')
        g.rect(6, 0, 8, 1, 'V')            # receiver
        return g, 7, 6
    if kind == 'k61':
        g = Grid(21, 9)
        g.hline(1, 19, 8, 'x')             # outriggers
        g.hline(0, 3, 7, 'x')
        g.hline(17, 20, 7, 'x')
        g.rect(6, 4, 14, 7, 'V')           # carriage
        g.hline(6, 14, 4, 'v')
        circle(g, 5, 7.5, 1.3, 'x')
        circle(g, 15, 7.5, 1.3, 'x')
        g.rect(8, 1, 12, 3, 'V')           # cradle
        g.poly([(12, 0), (14, 0), (14, 4), (12, 4)], 'W')   # shield
        g.put(10, 2, 'n')
        return g, 10, 8
    if kind == 'k52':
        g = Grid(27, 11)
        g.hline(0, 26, 10, 'x')            # cruciform platform
        g.hline(2, 24, 9, 'W')
        g.rect(9, 5, 17, 8, 'V')           # pedestal
        g.hline(9, 17, 5, 'v')
        g.rect(10, 1, 16, 4, 'V')          # cradle and breech
        g.hline(10, 16, 1, 'v')
        g.poly([(16, 0), (19, 1), (19, 6), (16, 6)], 'W')   # shield
        g.rect(4, 6, 6, 8, 'n')            # recuperator / seats
        g.rect(20, 6, 22, 8, 'n')
        g.put(13, 3, 'n')
        return g, 13, 10
    raise ValueError(kind)


def i16():
    """Polikarpov I-16 parked, tail down, facing right."""
    g = Grid(26, 11)
    # fuselage: stubby, sloping from the big cowling down to the tail
    g.poly([(2, 5), (6, 3.5), (19, 2), (22, 2.5), (22, 6.5), (19, 7), (6, 6.5), (2, 6)], 'V')
    g.poly([(6, 6.5), (19, 7), (19, 7.6), (6, 7.2)], '6')     # light underside
    g.hline(7, 18, 2, 'v')
    g.rect(21, 1, 24, 7, 'W')                                  # radial cowling
    g.vline(25, 3, 5, 'x')                                     # spinner
    g.vline(24, 0, 8, 'D')                                     # propeller blade
    g.rect(14, 1, 16, 2, 'c')                                  # canopy
    g.poly([(0, 1), (3, 1), (5, 4.5), (1, 5)], 'V')            # fin and rudder
    g.put(1, 3, 'r')                                           # red star on the fin
    g.put(2, 2, 'r')
    g.hline(11, 20, 5, 'W')                                    # wing root
    g.line(17, 7, 16, 9, 'x')                                  # main gear
    circle(g, 16, 9.3, 1.2, 'x')
    g.put(2, 7, 'x')                                           # tail skid
    g.put(3, 6, 'x')
    return g, 13, 10


def station():
    """A small brick station building with a platform roof."""
    g = Grid(46, 22)
    g.rect(4, 8, 33, 21, 'R')                                  # brick walls
    for y in range(9, 21, 2):
        for x in range(4 + (y % 4), 33, 4):
            g.put(x, y, 'r')
    g.poly([(2, 8), (18, 1), (35, 8)], '7')                    # roof
    g.hline(2, 35, 8, '8')
    for x in (8, 14, 23, 29):
        g.rect(x, 11, x + 2, 15, 'c')                          # windows
    g.rect(17, 14, 20, 21, '4')                                # door
    g.rect(34, 9, 45, 10, '6')                                 # platform canopy
    g.vline(44, 11, 21, '8')
    g.vline(36, 11, 21, '8')
    g.rect(16, 0, 18, 3, 'R')                                  # chimney
    return g, 23, 21


def watertower():
    g = Grid(16, 26)
    g.rect(2, 2, 13, 11, '2')                                  # wooden tank
    for x in range(3, 13, 3):
        g.vline(x, 2, 11, '3')
    g.poly([(1, 2), (8, -1), (14, 2)], '7')
    g.rect(5, 12, 10, 25, '6')                                 # brick base
    g.vline(5, 12, 25, '8')
    g.rect(7, 19, 8, 25, '4')
    return g, 8, 25


def factory():
    """A brick workshop hall with a sawtooth roof and tall windows."""
    g = Grid(58, 26)
    g.rect(1, 9, 56, 25, 'R')                                  # brick walls
    for y in range(10, 25, 2):
        for x in range(1 + (y % 4), 56, 4):
            g.put(x, y, 'r')
    for i, x in enumerate(range(1, 55, 11)):                   # sawtooth roof
        g.poly([(x, 9), (x, 3), (x + 11, 9)], '7')
        g.vline(x, 3, 9, '5')                                  # north glazing
        g.vline(x + 1, 4, 9, 'c')
    g.hline(1, 56, 9, '8')
    for x in range(5, 52, 9):
        g.rect(x, 12, x + 4, 20, 'c')                          # windows
        g.vline(x + 2, 12, 20, '8')
    g.rect(24, 17, 32, 25, '4')                                # gate
    g.vline(28, 17, 25, '3')
    return g, 28, 25


def chimney():
    g = Grid(10, 44)
    g.poly([(2, 43), (3, 2), (7, 2), (8, 43)], 'R')
    for y in range(4, 43, 3):
        g.hline(3, 7, y, 'r')
    g.rect(2, 0, 8, 2, '8')
    g.rect(1, 40, 9, 43, '6')
    return g, 5, 43


def barge():
    """A river barge with troops aboard, pushed by a small tug."""
    g = Grid(46, 12)
    g.poly([(0, 6), (34, 6), (32, 11), (3, 11)], '4')          # barge hull
    g.hline(0, 34, 6, '3')
    for x in range(3, 32, 3):                                  # soldiers
        g.vline(x, 3, 5, 'n')
        g.put(x, 2, 'V')
    g.poly([(35, 7), (45, 7), (43, 11), (36, 11)], 'x')        # tug hull
    g.rect(38, 2, 43, 6, '6')                                  # wheelhouse
    g.rect(39, 3, 40, 4, 'c')
    g.rect(41, 0, 42, 2, 'x')                                  # funnel
    return g, 23, 9


def howitzer():
    """A Soviet 152 mm gun-howitzer (ML-20) dug in, facing right."""
    g = Grid(30, 11)
    sandbags(g, 0, 3, 5, 10)                                   # parapet
    g.hline(0, 29, 10, '4')
    g.poly([(12, 4), (20, 4), (22, 8), (10, 8)], 'V')          # carriage
    g.hline(12, 20, 4, 'v')
    circle(g, 15, 8, 2.3, 'x')                                 # wheel
    g.put(15, 8, 'W')
    g.line(20, 8, 29, 10, 'V')                                 # split trail
    g.line(20, 7, 28, 9, 'n')
    g.rect(11, 1, 18, 3, 'V')                                  # cradle, recuperator
    g.hline(11, 18, 1, 'v')
    g.line(11, 2, 3, 0, 'n')                                   # barrel, elevated
    g.line(11, 3, 3, 1, 'V')
    g.rect(1, 0, 3, 1, 'x')                                    # muzzle brake
    g.rect(9, 3, 11, 7, 'W')                                   # shield
    g.g = [row[::-1] for row in g.g]                           # face right
    return g, 14, 10


def assault_boat():
    """A wooden assault boat with a squad aboard, crossing a river."""
    g = Grid(22, 8)
    g.poly([(0, 4), (21, 4), (19, 7), (2, 7)], '3')            # hull
    g.hline(0, 21, 4, '1')
    g.hline(3, 18, 6, '4')
    for x in range(3, 18, 3):                                  # soldiers
        g.vline(x, 1, 3, 'n')
        g.put(x, 0, 'V')
    g.rect(19, 2, 21, 3, 'x')                                  # outboard motor
    g.vline(21, 4, 7, 'x')
    g.g = [row[::-1] for row in g.g]                           # face right
    return g, 10, 6


def fighter(kind):
    """Soviet fighters in flight, facing right: green above, pale below."""
    if kind == 'i16f':
        g = Grid(24, 9)
        g.poly([(1, 3.5), (5, 2.5), (17, 1.5), (20, 2), (20, 6.5), (17, 7), (5, 5.5), (1, 4.5)], 'V')
        g.poly([(5, 5.2), (17, 6.6), (17, 7.3), (5, 5.8)], '6')
        g.hline(6, 16, 1, 'v')
        g.rect(19, 1, 21, 7, 'W')           # radial cowling
        g.put(22, 4, 'x')                    # spinner
        g.vline(23, 0, 8, '7')               # propeller disc
        g.rect(12, 0, 14, 1, 'c')            # canopy
        g.poly([(0, 0), (2, 0), (4, 3.5), (0, 4)], 'V')
        g.put(1, 2, 'r')
        g.hline(10, 17, 4, 'W')              # wing
        g.put(13, 4, 'r')
        return g, 11, 4
    if kind == 'yak1':
        g = Grid(28, 8)
        g.poly([(1, 3.5), (6, 2.5), (22, 2), (27, 3.5), (27, 4.5), (22, 6), (6, 5.5), (1, 4.5)], 'V')
        g.poly([(6, 5.2), (22, 5.8), (22, 6.3), (6, 5.8)], '6')
        g.hline(7, 21, 2, 'v')
        g.rect(13, 0, 16, 1, 'c')
        g.hline(12, 17, 0, 'v')
        g.poly([(0, 0), (2, 0), (5, 3), (0, 3.5)], 'V')
        g.put(1, 2, 'r')
        g.hline(11, 19, 4, 'W')
        g.put(15, 4, 'r')
        g.vline(27, 1, 6, '7')               # propeller disc
        g.put(25, 5, 'x')                    # radiator intake
        return g, 13, 4
    if kind == 'la5':
        g = Grid(28, 9)
        g.poly([(1, 3.5), (6, 2.5), (21, 1.5), (25, 2), (25, 6.5), (21, 7), (6, 5.5), (1, 4.5)], 'V')
        g.poly([(6, 5.2), (21, 6.6), (21, 7.3), (6, 5.8)], '6')
        g.hline(7, 20, 1, 'v')
        g.rect(23, 1, 25, 7, 'W')            # radial cowling
        g.put(26, 4, 'x')
        g.vline(27, 0, 8, '7')
        g.rect(14, 0, 17, 1, 'c')
        g.poly([(0, 0), (2, 0), (5, 3.5), (0, 4)], 'V')
        g.put(1, 2, 'r')
        g.hline(12, 20, 4, 'W')
        g.put(16, 4, 'r')
        return g, 13, 4
    if kind == 'la7':
        # the La-5's cleaner successor: the oil cooler moved under the
        # wing root, a slimmer cowling
        g = Grid(29, 9)
        g.poly([(1, 3.5), (6, 2.5), (21, 1.7), (25.5, 2.2), (25.5, 6.3), (21, 6.8), (6, 5.5), (1, 4.5)], 'V')
        g.poly([(6, 5.2), (21, 6.4), (21, 7.0), (6, 5.8)], '6')
        g.hline(7, 20, 1, 'v')
        g.rect(23, 2, 25, 6, 'W')            # radial cowling
        g.put(26, 4, 'x')
        g.vline(28, 0, 8, '7')
        g.rect(14, 0, 17, 1, 'c')
        g.poly([(0, 0.5), (2, 0.5), (5, 3.5), (0, 4)], 'V')
        g.put(1, 2, 'r')
        g.hline(12, 20, 4, 'W')
        g.rect(14, 6, 16, 7, 'W')            # the oil cooler under the wing root
        g.put(16, 4, 'r')
        g.put(9, 3, 'r')                     # the star on the fuselage
        return g, 13, 4
    if kind == 'yak3':
        # small and short, the radiator under the belly
        g = Grid(25, 8)
        g.poly([(1, 3.5), (5, 2.6), (19, 2.1), (23.5, 3.5), (23.5, 4.5), (19, 5.6), (5, 5.3), (1, 4.5)], 'V')
        g.poly([(5, 5.0), (19, 5.4), (19, 5.9), (5, 5.6)], '6')
        g.hline(6, 18, 2, 'v')
        g.rect(11, 0, 14, 1, 'c')
        g.hline(10, 15, 0, 'v')
        g.poly([(0, 0.5), (2, 0.5), (4, 3), (0, 3.5)], 'V')
        g.put(1, 2, 'r')
        g.hline(10, 17, 4, 'W')
        g.rect(11, 6, 14, 6, 'W')            # belly radiator
        g.put(14, 4, 'r')
        g.vline(24, 1, 6, '7')
        return g, 11, 4
    if kind == 'il2':
        # Il-2M3: two crew under a long canopy, the gunner's 12.7 mm
        # pointing back, the armoured nose, bombs under the wing
        g = Grid(34, 11)
        g.poly([(1, 4), (7, 3), (20, 2), (29, 2.5), (31, 3.5), (31, 6.5), (29, 7.5), (20, 7.5), (7, 6), (1, 5)], 'V')
        g.poly([(7, 5.6), (20, 7.0), (29, 7.0), (29, 7.6), (20, 7.6), (7, 6.2)], '6')
        g.hline(8, 28, 2, 'v')
        for x in (10, 16, 22, 27):
            g.put(x, 3, 'n')                 # the dark green camouflage
            g.put(x + 1, 4, 'n')
        g.rect(14, 0, 21, 1, 'c')            # the long canopy
        g.vline(17, 0, 1, 'f')
        g.hline(9, 13, 1, 'k')               # the gunner's gun, pointing back
        g.rect(27, 3, 30, 6, 'W')            # armoured engine cowling
        g.put(32, 5, 'x')
        g.vline(33, 1, 9, '7')
        g.poly([(0, 0.5), (3, 0.5), (6, 4), (0, 4.5)], 'V')
        g.put(2, 2, 'r')
        g.hline(13, 25, 6, 'W')              # the wing
        g.put(19, 6, 'r')
        g.rect(21, 8, 22, 9, 'Y')            # undercarriage fairing
        for bx in (15, 18):                   # FAB-100s under the wing
            g.rect(bx, 8, bx + 2, 8, 'O')
        g.put(5, 4, 'R')
        return g, 16, 5
    raise ValueError(kind)


def airfield(kind):
    """Airfield scenery (src/airfield.c): towers and hangars beside the
    runways, drawn behind the ground units."""
    if kind == 'tower_de':
        # Luftwaffe concrete flight-control building with a glass cab
        g = Grid(22, 36)
        g.rect(0, 18, 21, 35, '6')
        g.vline(21, 18, 35, '7')
        g.hline(0, 21, 18, '5')
        for x in (2, 7, 14, 18):
            g.rect(x, 21, x + 1, 23, 'c')
            g.rect(x, 27, x + 1, 29, 'c')
        g.rect(9, 29, 12, 35, '8')           # door
        g.rect(6, 9, 15, 17, '5')            # tower shaft
        g.vline(15, 9, 17, '7')
        g.rect(8, 11, 9, 13, 'c')
        g.rect(3, 3, 18, 8, '7')             # the glass cab
        g.rect(4, 4, 17, 7, 'c')
        for x in (7, 11, 14):
            g.vline(x, 4, 7, '7')
        g.hline(2, 19, 2, '8')               # roof slab
        g.hline(1, 20, 9, '7')               # balcony and railing
        g.vline(19, 0, 1, 'k')               # wind vane mast
        g.put(18, 0, 'k')
        return g, 11, 35
    if kind == 'tower_su':
        # wooden watchtower of a Soviet field airstrip
        g = Grid(20, 34)
        g.line(2, 33, 5, 13, '3')
        g.line(17, 33, 14, 13, '3')
        g.line(3, 27, 16, 19, '2')
        g.line(16, 27, 3, 19, '2')
        g.hline(4, 15, 23, '2')
        for y in range(14, 33, 2):           # ladder
            g.put(10, y, '1')
        g.vline(9, 14, 33, '4')
        g.vline(11, 14, 33, '4')
        g.hline(1, 18, 13, '1')              # platform
        g.rect(3, 6, 16, 12, '2')            # hut
        g.rect(5, 8, 14, 9, 'x')             # lookout slit
        g.vline(16, 6, 12, '4')
        g.poly([(1, 6), (9, 1), (10, 1), (18, 6)], '4')
        g.hline(1, 18, 6, '3')
        return g, 10, 33
    if kind == 'hangar_de':
        # steel-framed hangar, gable roof, sliding doors
        g = Grid(50, 22)
        g.poly([(0, 7), (25, 0), (50, 7)], '7')
        g.hline(0, 49, 7, '8')
        g.rect(1, 8, 48, 21, '6')
        g.vline(48, 8, 21, '7')
        g.rect(6, 11, 43, 21, '5')           # doors
        for x in range(6, 44, 6):
            g.vline(x, 11, 21, '7')
        g.hline(6, 43, 11, '7')
        for x in range(9, 42, 6):
            g.rect(x, 13, x + 2, 14, 'c')    # door windows
        return g, 25, 21
    if kind == 'hangar_su':
        # canvas tent hangar on a wooden frame
        g = Grid(42, 18)
        g.poly([(0, 17), (2, 8), (8, 3), (16, 0), (26, 0), (34, 3), (40, 8), (42, 17)], 'V')
        for x in (6, 13, 21, 29, 36):
            g.line(x, 2 if 8 < x < 34 else 5, x, 17, 'W')
        g.hline(3, 38, 8, 'W')
        g.rect(11, 9, 31, 17, 'n')           # the open front
        g.vline(21, 9, 17, '3')
        return g, 21, 17
    raise ValueError(kind)


SWASTIKA = ['k.kkk', 'k.k..', 'kkkkk', '..k.k', 'kkk.k']
HAMMER_SICKLE = ['..yy.', '....y', 'y.y.y', '.y.y.', 'y.y..']


def flag(kind, frame):
    """15x9 flag, hoist on the left; in the second frame the free end
    flutters down a pixel (a row of headroom for it)"""
    g = Grid(15, 10)
    flat = Grid(15, 9)
    flat.rect(0, 0, 14, 8, 'r')
    if kind == 'de':
        # red field, white disc, black hooked cross
        for y in range(9):
            for x in range(15):
                if (x - 7) ** 2 + (y - 4) ** 2 <= 4.4 ** 2:
                    flat.put(x, y, 'w')
        for y, row in enumerate(SWASTIKA):
            for x, c in enumerate(row):
                if c != '.':
                    flat.put(5 + x, 2 + y, c)
    else:
        # red field, gold hammer and sickle under a star in the upper hoist
        flat.put(3, 0, 'y')
        for y, row in enumerate(HAMMER_SICKLE):
            for x, c in enumerate(row):
                if c != '.':
                    flat.put(1 + x, 2 + y, c)
    for x in range(15):
        dy = 1 if frame and x >= 12 else 0
        for y in range(9):
            g.put(x, y + dy, flat.g[y][x])
    return g, 0, 0


SOLDIER = {
    'inf_stand': ['.WW..', '.W1..', '.VV..', 'VVVx.', '.VVx.', '.nn..', '.n.n.', '.x.x.'],
    'inf_walk':  ['.WW..', '.W1..', '.VV..', '.VVV.', 'xVV..', '.nn..', 'n..n.', 'x...x'],
    'inf_run':   ['..WW.', '..W1.', '.VV..', 'VVVV.', '.VV..', '.nn..', 'n...n', 'x....'],
    'inf_aim':   ['....x', '.WWx.', '.W1V.', '.VVV.', '.VV..', '.nn..', '.n.n.', '.x.x.'],
    'inf_dead':  ['.......', '.......', '.......', '.......', '.......', '...x...', 'xnnVVW1', 'xnnVVWW'],
}


def main(path):
    out = ['# Stuka sprites. Generated by tools/mksprites.py, then free to edit.',
           '# legend <char> <palette index> [tag]; sprite <name> <pivot x> <pivot y>', '']
    for ch, idx, tag in LEGEND:
        out.append(('legend %s %d %s' % (ch, idx, tag)).rstrip())
    out.append('')

    def emit(name, gp):
        g, px, py = gp
        out.append('sprite %s %d %d' % (name, px, py))
        out.extend(g.rows())
        out.append('end')
        out.append('')

    emit('ju87b', ju87(False))
    emit('ju87g', ju87(True))
    emit('sc50', bomb(False))
    emit('sc500', bomb(True))
    for k in ('hangar', 'barracks', 'fueltank', 'bunker', 'depot'):
        emit(k, building(k))
    for k in ('t34', 'kv1', 't26', 't70', 'su122'):
        emit(k, tank(k))
    emit('truck', truck(False))
    emit('bowser', truck(True))
    emit('loco', loco())
    for k in ('boxcar', 'ammocar', 'tankcar'):
        emit(k, wagon(k))
    for k in ('dshk', 'k61', 'k52'):
        emit(k, aa_gun(k))
    emit('i16', i16())
    for k in ('i16f', 'yak1', 'la5'):
        emit(k, fighter(k))
    for k in ('la7', 'yak3', 'il2'):
        emit(k, fighter(k))
    emit('station', station())
    emit('factory', factory())
    emit('chimney', chimney())
    emit('barge', barge())
    emit('watertower', watertower())
    emit('ju87d', ju87(False, True))
    emit('howitzer', howitzer())
    emit('aboat', assault_boat())
    for v in 'efgk':
        emit('bf109' + v, bf109(v))
    for v in 'afd':
        emit('fw190' + v, fw190(v))
    emit('me262a', me262(False))
    emit('me262b', me262(True))
    emit('pz4', german_tank('pz4'))
    emit('stug3', german_tank('stug3'))
    emit('zis3', zis3())
    for k in ('tower_de', 'tower_su', 'hangar_de', 'hangar_su'):
        emit(k, airfield(k))
    for k in ('de', 'su'):
        for fr in (0, 1):
            emit('flag_%s%d' % (k, fr), flag(k, fr))
    for k, rows in SOLDIER.items():
        emit(k, from_rows(rows, 2, 7))
    with open(path, 'w') as f:
        f.write('\n'.join(out))


if __name__ == '__main__':
    main(sys.argv[1] if len(sys.argv) > 1 else 'data/gfx/sprites.spr')
