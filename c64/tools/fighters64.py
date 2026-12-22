"""The numbers of a fighter for a mission file (game/fighters.h), from the
PC's data/planes.txt. 25 Hz; a fighter turns and accelerates every 2nd tick
(2.4 PC ticks) and fires at most every 4th."""
import configparser
import struct

from gentables_list import FIGHTERS

SPEEDS, STEP = 42, 2.4              # one entry per 128 units of speed; accelerations / 2
FT_SIZE = 16 + 3 * SPEEDS
cp = configparser.ConfigParser(comment_prefixes=("#",), strict=True, interpolation=None)
cp.read(__file__.rsplit("/", 1)[0] + "/../../data/planes.txt")

# The pictures: one file per set of types, in the order of their pictures.
# Two types have 32 headings each, four 16. tools/mkset.py makes the files
SETS = (("e", (0,)), ("e", (1,)), ("e", (2, 1)), ("e", (2, 5)), ("f", (2, 1, 5, 8)))


def set_of(files):
    """a mission's header byte: the first set that begins with these types,
    from 1; bit 7: 16 headings"""
    for i, (kind, types) in enumerate(SETS):
        if types[:len(files)] == tuple(files):
            return i + 1 | (0x80 if kind == "f" else 0)
    raise SystemExit("fighters64.py: no set of pictures for types %s" % (files,))


def name(t):
    return cp[t]["name"].split("#")[0].strip().upper()


def record(t, message):
    """message(text) puts a text into the mission file and gives its offset"""
    d = cp[t]
    num = lambda k: int(d.get(k, "0").split("#")[0])  # noqa: E731
    parts = lambda k: [v.strip() for v in d.get(k, "").split("#")[0].split(",")]  # noqa: E731
    german = FIGHTERS.index(t) >= 6
    gun, wings = parts("gun"), parts("wings")
    bombs = int(wings[1]) if d.get("tactic", "").strip() == "ground" else 0
    mass = num("mass") + num("fuel") / 1000 + 10 * bombs
    full, drag, rate = [], [], []
    for i in range(SPEEDS):
        v = i * 128 + 64
        dr = v * v * num("cd") / 65536
        th = num("power") * max(0, 1 - v / num("vprop"))
        full.append(round((th - dr) / mass * STEP / 2))
        drag.append(round(-dr / mass * STEP / 2))
        r = num("turn") * min(1, max(0, v - num("vstall")) / 900) * (num("mass") + 150) / (mass + 150)
        rate.append(round(min(r, 7 * 256 * 2009 / v) * STEP / 256))
    out = struct.pack("<6BH2B3H", FIGHTERS.index(t), num("hp_airframe"), num("points"),
                      ["turn", "boom", "ground"].index(d.get("tactic", "turn").split("#")[0].strip()),
                      min(255, round(int(gun[1]) * int(gun[2]) / 8 * .6)), round(num("gun_damage") / .6),
                      num("vstall"), bombs, german,
                      0 if german else message(name(t) + " SHOT DOWN"),
                      message(name(t) + " IS DOWN" if german else "ESCORT GOT A " + name(t)), 0)
    assert len(out) == 16 and max(map(abs, full + drag)) < 128
    return out + bytes(v & 255 for v in full + drag) + bytes(rate)
