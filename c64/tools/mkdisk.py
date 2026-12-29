#!/usr/bin/env python3
"""mkdisk.py OUT_D64 PROGRAM FILE... - the game disk (C64PORTPLAN.md section
14.3). The files keep their names; the program, "stuka64", is the first.

It writes the image itself, because the distance between the sectors of a file
decides how fast the fast loader (game/drive.s) is: the next sector has to come
by just when the last one has been sent. c1541 only checks the result."""
import math
import os
import subprocess
import sys

GAP = float(os.environ.get("GAP", 125))         # ms from a sector of a file to the next
DIR_GAP = float(os.environ.get("DIR_GAP", 50))  # the same in the directory
DIR = 18


def sectors(track):
    return 21 if track < 18 else 19 if track < 25 else 18 if track < 31 else 17


def number(name):
    """hash in game/drive.s"""
    low = high = 0
    for c in reversed(name.upper().encode()[:6].ljust(6, b"\xa0")):
        low = (low << 1 & 255 | low >> 7) ^ c
        high = high + low & 255
    return low, high


class Disk:
    def __init__(self, name, ident):
        self.data = {(t, s): bytearray(256) for t in range(1, 36) for s in range(sectors(t))}
        self.free = {t: set(range(sectors(t))) for t in range(1, 36)}
        self.name, self.ident, self.entries = name, ident, []
        self.free[DIR].clear()
        # near the directory first, as the DOS does
        self.order = [t for d in range(1, 18) for t in (DIR - d, DIR + d) if 1 <= t <= 35]

    def next(self, t, s, ms):
        """the first free sector that comes by that much later"""
        s = s + math.ceil(ms * sectors(t) / 200) if s is not None else 0        # 200 ms: once around
        while s % sectors(t) not in self.free[t]:
            s += 1
        self.free[t].remove(s % sectors(t))
        return t, s % sectors(t)

    def file(self, name, content, order=None):
        """on one track if it can be, near the directory"""
        parts = [content[i:i + 254] for i in range(0, len(content), 254)]
        order, places = order or self.order, []
        whole = [t for t in order if len(self.free[t]) >= len(parts)]
        for _ in parts:
            t = whole[0] if whole else next((t for t in order if self.free[t]), None)
            if t is None:
                sys.exit("mkdisk.py: the disk is full")
            s = places[-1][1] if places and places[-1][0] == t else None
            places.append(self.next(t, s, GAP))
        for i, (p, at) in enumerate(zip(parts, places)):
            link = places[i + 1] if i + 1 < len(parts) else (0, len(p) + 1)
            self.data[at][:] = bytes(link) + p.ljust(254, b"\0")
        self.entries.append((name, places[0], len(parts)))

    def image(self):
        pad = lambda s, n: s.upper().encode().ljust(n, b"\xa0")  # noqa: E731
        s, used = 1, [1]
        for n in range((len(self.entries) + 7) // 8):
            sec = self.data[DIR, s]
            for k, (name, at, size) in enumerate(self.entries[n * 8:n * 8 + 8]):
                sec[k * 32 + 2:k * 32 + 21] = bytes([0x82, *at]) + pad(name, 16)
                sec[k * 32 + 30:k * 32 + 32] = size.to_bytes(2, "little")
            if (n + 1) * 8 < len(self.entries):
                s = (s + math.ceil(DIR_GAP * sectors(DIR) / 200)) % sectors(DIR)
                while s in used + [0]:
                    s = (s + 1) % sectors(DIR)
                used.append(s)
                sec[0:2] = bytes([DIR, s])
            else:
                sec[0:2] = b"\0\xff"
        self.free[DIR] = set(range(1, sectors(DIR))) - set(used)
        bam = self.data[DIR, 0]
        bam[0:4] = bytes([DIR, 1, 0x41, 0])
        for t in range(1, 36):
            bits = sum(1 << s for s in self.free[t])
            bam[t * 4:t * 4 + 4] = bytes([len(self.free[t])]) + bits.to_bytes(3, "little")
        bam[0x90:0xAB] = pad(self.name, 16) + b"\xa0\xa0" + pad(self.ident, 2) + b"\xa02A" + b"\xa0" * 4
        return b"".join(bytes(self.data[t, s]) for t in range(1, 36) for s in range(sectors(t)))


def main():
    out, files = sys.argv[1], [(sys.argv[2], "stuka64")] + [(f, os.path.basename(f)) for f in sys.argv[3:]]
    disk = Disk("stuka64", "s6")
    # what is read once goes far away from the directory. Then the files that
    # are read for every sortie, then the long ones, while there are tracks
    # for them
    for path, name in files:
        if name in ("stuka64", "game", "pic"):
            disk.file(name, open(path, "rb").read(), disk.order[::-1])
    size = {f: (os.path.getsize(f) + 253) // 254 for f, _n in files}
    for path, name in sorted((f for f in files if f[1] not in ("stuka64", "game", "pic")), key=lambda f: (f[1] not in ("menu", "menu2", "menu3", "start"), -size[f[0]])):
        disk.file(name, open(path, "rb").read())
    disk.entries.sort(key=lambda e: [n for _f, n in files].index(e[0]))
    numbers = {}
    for name in [n for _f, n in files]:
        other = numbers.setdefault(number(name), name)
        if other != name:
            sys.exit("mkdisk.py: %s and %s are the same for game/drive.s" % (name, other))
    open(out, "wb").write(disk.image())
    c1541 = lambda *a: subprocess.run(["c1541", "-attach", out, *a], capture_output=True)  # noqa: E731
    said = c1541("-validate").stdout.decode("latin1") + c1541("-list").stdout.decode("latin1")
    bad = [n for p, n in files if '"%s"' % n not in said or c1541("-read", n, out + ".tmp").returncode
           or open(out + ".tmp", "rb").read() != open(p, "rb").read()]
    if os.path.exists(out + ".tmp"):
        os.remove(out + ".tmp")
    blocks = sum(e[2] for e in disk.entries)
    if bad or "%d blocks free" % (664 - blocks) not in said:
        os.remove(out)
        sys.exit("mkdisk.py: %d blocks, wrong: %s\n%s" % (blocks, bad, said[-800:]))
    print("%s: %d files, %d of 664 blocks" % (out, len(files), blocks))


if __name__ == "__main__":
    main()
