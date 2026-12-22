#!/usr/bin/env python3
"""viewref.py - draws a mission file in Python, independently of the C64
code: the reference for check-view and the previews."""
import struct

import numpy as np


class Mission:
    def __init__(self, data):
        self.b = b = data
        self.ncols, self.top, self.rows = b[1], b[2], b[3]
        self.width = struct.unpack_from("<H", b, 4)[0]
        self.deep, self.nclouds = b[6], b[7]
        self.cloud_cols, self.ground_cols = (b[8], b[9], b[12]), (b[10], b[11], b[12])
        self.zone = struct.unpack_from("<H", b, 14)[0]
        o = struct.unpack_from("<8H", b, 22)
        self.map = np.frombuffer(b, np.uint8, self.width, o[0])
        glyphs = np.frombuffer(b, np.uint8, o[7] * 8, o[1]).reshape(-1, 8)
        self.px = np.stack([(glyphs >> s) & 3 for s in (6, 4, 2, 0)], -1)
        self.px = np.repeat(self.px, 2, 2)
        cols = np.frombuffer(b, np.uint8, self.ncols * self.rows, o[2]).reshape(self.rows, self.ncols)
        self.heights = np.frombuffer(b, np.uint8, self.ncols * 4, o[3]).reshape(4, self.ncols)
        self.grid = np.zeros((128, self.width), np.uint8)
        self.grid[self.top:self.top + self.rows] = cols[:, self.map]
        self.grid[self.top + self.rows:] = self.deep
        for i in range(self.nclouds):
            x = b[o[5] + i] | b[o[5] + self.nclouds + i] << 8
            y, s = b[o[5] + 2 * self.nclouds + i], b[o[5] + 3 * self.nclouds + i]
            at = struct.unpack_from("<H", b, o[6] + 2 * s)[0]
            w, h = b[at], b[at + 1]
            shape = np.frombuffer(b, np.uint8, w * h, at + 2).reshape(h, w)
            part = self.grid[y:y + h, x:x + w]
            part[shape > 0] = shape[shape > 0]
        self.cols, self.objects = cols, []
        at = struct.unpack_from("<H", b, 60)[0]
        ruin = at + 12 * b[59]
        self.vehicles = []
        for i in range(b[59]):
            o = struct.unpack_from("<BBHHBBHBB", b, at + 12 * i)
            if i < b[64]:
                pic = np.frombuffer(b, np.uint8, 24, o[6] + (24 if o[1] & 4 else 0)).reshape(8, 3)
                pic = np.stack([(pic >> s) & 3 for s in (6, 4, 2, 0)], -1).reshape(8, 12)
                self.vehicles.append((o[2], o[3], pic))
            self.objects.append((o, b[ruin:ruin + o[7]]))
            ruin += o[7]
        self.sky = np.zeros(1024, np.uint8)
        for i in range(b[13]):
            y, c = struct.unpack_from("<HB", b, 38 + 3 * i)
            self.sky[y:] = c

    def destroy(self):
        for o, ruin in self.objects:
            for k, c in enumerate(ruin):
                if c != 255:
                    self.grid[self.top:self.top + self.rows, o[6] + k] = self.cols[:, c]

    def draw_vehicles(self, out, x, y):
        """at their start, into a picture from render()"""
        for vx, vy, pic in self.vehicles:
            for (j, i), p in np.ndenumerate(pic):
                a, c = vy + j - y, (vx & ~1) + 2 * i - x
                if p and 0 <= a < out.shape[0] and 0 <= c < out.shape[1] - 1:
                    out[a, c:c + 2] = self.ground_cols[p - 1]

    def render(self, x, y, w, h):
        """C64 colours of world pixels (x, y) .. (x + w, y + h)."""
        ys, xs = np.arange(y, y + h), np.arange(x, x + w)
        ok = xs < self.width * 8
        xc = np.minimum(xs, self.width * 8 - 1)
        v = self.px[self.grid[ys[:, None] >> 3, xc[None] >> 3], ys[:, None] & 7, xc[None] & 7]
        out = np.repeat(self.sky[ys][:, None], w, 1)
        for k in range(3):
            row = np.where(ys < self.zone, self.cloud_cols[k], self.ground_cols[k])[:, None]
            out = np.where(v == k + 1, row, out)
        return np.where(ok[None], out, 0)
