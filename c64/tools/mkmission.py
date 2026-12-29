#!/usr/bin/env python3
"""mkmission.py DUMP OUT_BIN OUT_BRIEFING [OUT_PNG] - a mission file and its
briefing from pcdump's output (C64PORTPLAN.md section 7).

File layout (little-endian; offsets are relative to the file, which loads
at $A000); game/mission64.h has the same table:
   0 version  1 ncols  2 band_top (char row)  3 band_rows  4 width (chars, u16)
   6 deep soil char  7 nclouds  8 cloud $D022  9 cloud $D023
  10 ground $D022  11 ground $D023  12 surface colour (0-7)  13 nbands
  14 zone_y (world y of the cloud/ground split, u16)
  16 start_x (bit 15: facing left)  18 home_x0  20 home_x1  22 map  24 chars  26 cols  28 heights
  30 flags  32 clouds  34 shapes  36 nchars (u16 each)
  38 sky bands: 7 x (u16 y, u8 colour); y & 7 = 4
  59 nobjects  60 objects (u16)  62 first free column (up to ncols: craters)
  63 aircraft (data/tables.c order)  64 nvehicles  65 vehicles (u16)
  67 nsoldiers  68 soldiers (u16)
  70 nevents  71 ngoals  72 scale of the map strip (character = x / 64 * scale / 256)
  73 u16 x 5: the messages of STANDARD below  83 the first water character: from there
     to 115, at most 8, are waves that move (game/effects.s); 116: none
  84 goals (objectives), arrays of 4: type (0 destroy, 1 stop, 2 protect,
     4 land), tag (0-7), count (0 = all), x0 lo, hi, (8 bytes: fighters, below), message
     when done lo, hi, when failed lo, hi
 104 types of fighters  105 their numbers (u16; tools/fighters64.py)
 107 escort: type | number << 2, or 0  108 bare ground under parked aircraft that take
     off (u16): unit, then its columns without it; 255 ends it  110 their set of pictures
 111 the type of the parked aircraft
 128 events, arrays of 16: trigger (0 time, 1 alarm, 2 destroyed, 3 enter), a lo, hi
     (tick, tag or x0), b lo, hi (count or x1), action (0 message, 1 units arrive,
     2 fighters), its argument lo, hi (message, wave, type | number << 2 | from the
     left << 5 | altitude / 2 << 8)
 256 data
cols:    band_rows arrays of ncols chars: cols[row * ncols + col]
heights: 4 arrays of ncols (one per 2 px), surface below the band's top
flags:   surface type per column; bit 7: scenery without collisions
clouds:  parallel arrays: x (chars) lo, x hi, y (rows), shape
objects: vehicles and train cars first, then what is part of the terrain:
         structures, guns, parked aircraft. 12 bytes each: type
         (data/units.txt order), flags (1 target, 2 Soviet, 4 facing left,
         16 a wreck from the start), u16 left, u16 top, w, h (px), u16 first
         char column (vehicles: offset of the pictures), columns (vehicles:
         0), tags (bit 0: target); after them, object by object, the rubble
         column for each of its columns (255: belongs to a neighbour)
vehicles: 8 bytes each: u16 route from, to (left edges), mode (0 none,
         1 one way, 2 patrol; bits 4-7: the wave it arrives with, 0 = from
         the start), leader (255 none), s16 offset from it
messages: ASCII capitals, pages of up to 38 characters, 1 between them, 0 at the end
soldiers: 3 bytes each: u16 x (even), the gun he serves (counted among the
         guns, in object order) or 255; the crew of a gun is in one piece
pictures: 48 bytes: 8 rows of 3 bytes facing right, then facing left
shapes:  4 x u16 offset; a shape is width, height, then chars by row

Briefing file: aircraft, number of goals, their 4 types, then texts that end with 0: title,
date, the map as a line, the goals, and the lines of the briefing; after the last one a 1.
The same way the lines of the chapter that begins here, and the end of the campaign.
"""
import os
import struct
import textwrap
import sys

import numpy as np

sys.path.insert(0, __file__.rsplit("/", 1)[0])
import fighters64  # noqa: E402

MAX_CHARS, CLOUD_FIRST, CLOUD_CHARS, MAX_ROWS = 115, 120, 15, 16
WAVES = {0x0A, 0x28, 0xA0, 0x82}    # a row of waves; it goes round in its byte
MAX_COLS, FREE_COLS = 207, 48       # chars 116-119: smoke; free columns for craters
WINDOW, HEAD = 8192, 256
MARGIN = 8                          # below the window's end: tools/pack.py unpacks in place
MAX_GOALS, MAX_EVENTS, PAGE = 4, 16, 38
STRIP_TOP = 768
MAX_VEHICLES, MAX_UNITS, MAX_MEN, MAX_GUNS = 24, 64, 48, 8
GRASS, RUNWAY, ROAD, WATER, FIELD, RAIL, WHEAT = range(7)

# (ground $D022 dark, ground $D023 light, colour RAM surface)
SEASONS = {0: (9, 15, 5), 1: (9, 8, 5), 2: (9, 12, 1), 3: (9, 15, 7)}
# sky: (world y, colour), from high to low
SKIES = {0: [(0, 6), (420, 14), (780, 3)],
         1: [(0, 6), (300, 4), (620, 10)],
         2: [(0, 6), (260, 4), (560, 8), (800, 10)]}
PEPTO = [(0, 0, 0), (255, 255, 255), (104, 55, 43), (112, 164, 178), (111, 61, 134), (88, 141, 67),
         (53, 40, 121), (184, 199, 111), (111, 79, 37), (67, 57, 0), (154, 103, 89), (68, 68, 68),
         (108, 108, 108), (154, 210, 132), (108, 94, 181), (149, 149, 149)]


def read_dump(path):
    b = open(path, "rb").read()
    head, b = b.split(b"\n", 1)
    f = head.split()
    if f[0] != b"STUKADUMP":
        sys.exit("mkmission.py: not a dump: " + path)
    d = dict(zip("w season light start_x home_x0 home_x1 horizon ncl".split(), map(int, f[1:9])))
    d["plane"] = f[9].decode()
    w, p = d["w"], 0
    for k in ("strip", "solid", "wrecked"):
        d[k] = np.frombuffer(b, np.uint8, 256 * w, p).reshape(256, w)
        p += 256 * w
    d["surface"] = np.frombuffer(b, "<i2", w, p).astype(int)
    p += 2 * w
    t = np.frombuffer(b, np.uint8, w, p)
    d["type"], d["scenery"] = t & 7, t >> 7
    p += w
    d["clouds"] = []
    for _ in range(d["ncl"]):
        x, y, cw, ch = struct.unpack_from("<4h", b, p)
        d["clouds"].append((x, y, np.frombuffer(b, np.uint8, cw * ch, p + 8).reshape(ch, cw)))
        p += 8 + cw * ch
    d["objects"] = []
    n = struct.unpack_from("<h", b, p)[0]
    for i in range(n):
        f = struct.unpack_from("<16s6h", b, p + 2 + 28 * i)
        d["objects"].append((f[0].split(b"\0")[0].decode(),) + f[1:])
    p += 2 + 28 * n
    d["units"] = []
    for i in range(struct.unpack_from("<h", b, p)[0]):
        f = struct.unpack_from("<16s11h", b, p + 2 + 38 * i)
        d["units"].append(dict(zip("x flags kind mode r0 r1 leader alive pcw tags wave".split(), f[1:]),
                               type=f[0].split(b"\0")[0].decode()))
    p += 2 + 38 * len(d["units"])
    n = struct.unpack_from("<h", b, p)[0]
    d["men"] = [struct.unpack_from("<2h", b, p + 2 + 4 * i) for i in range(n)]
    p += 2 + 4 * n

    def text(f):
        return f.split(b"\0")[0].decode()
    n = struct.unpack_from("<h", b, p)[0]
    d["goals"] = [struct.unpack_from("<5h56s", b, p + 2 + 66 * i) for i in range(n)]
    d["goals"] = [f[:5] + (text(f[5]),) for f in d["goals"]]
    p += 2 + 66 * n
    n = struct.unpack_from("<h", b, p)[0]
    d["events"] = [struct.unpack_from("<6h160s", b, p + 2 + 172 * i) for i in range(n)]
    d["events"] = [f[:6] + (text(f[6]),) for f in d["events"]]
    p += 2 + 172 * n
    d["title"], d["date"], d["briefing"], d["escort"] = map(text, struct.unpack_from("<48s32s2048s32s", b, p))
    return d


def our_words(d, name):
    """the PC's keys and marks become ours (data/text64.txt)"""
    for s in open("data/text64.txt"):
        f = [w.strip() for w in s.split(" | ")]
        if s[0] == "#" or f[0] != name:
            continue
        n = d["briefing"].count(f[1]) + sum(e[6].count(f[1]) for e in d["events"])
        if n != 1:
            sys.exit("mkmission.py: '%s' is there %d times" % (f[1], n))
        d["briefing"] = d["briefing"].replace(f[1], f[2])
        d["events"] = [e[:6] + (e[6].replace(f[1], f[2]),) for e in d["events"]]


STANDARD = ["FULL THROTTLE (+), THEN PULL BACK TO TAKE OFF", "OBJECTIVES COMPLETE - RETURN TO BASE AND LAND",
            "MISSION ACCOMPLISHED - PRESS FIRE", "MISSION FAILED: AIRCRAFT LOST         FIRE: FLY ANOTHER ONE   Q: END",
            "OBJECTIVES COMPLETE - AIRCRAFT LOST   FIRE: FLY ANOTHER ONE   Q: END"]
GOAL_DESTROY, GOAL_STOP, GOAL_PROTECT, GOAL_REACH, GOAL_LAND = range(5)     # OBJ_* on the PC


FLIES = {"i16": "i16"}              # parked aircraft that take off: their fighter ("flies" in units.txt)


def rules(d, at, bare=0):
    """goals, events, messages and the types of fighters, which lie from offset
    at on; returns the bytes 70-255 of the header, those texts and tables, what
    gives a unit its tags, the waves, and the fighters' types"""
    texts, where = b"", {}

    def message(s):
        nonlocal texts
        s = s.upper()
        if s not in where:
            where[s] = at + len(texts)
            texts += b"\1".join(l.encode() for l in textwrap.wrap(s, PAGE)) + b"\0"
        return where[s]
    bits = {1: 0}                               # the PC's tag bits -> ours

    def tag(pc):
        assert pc and not pc & (pc - 1), pc
        return bits.setdefault(pc, len(bits))
    goals, events, waves, types = [], [], {}, []

    def fighter(t):
        if t not in types:
            types.append(t)
        return types.index(t)
    parked = [fighter(FLIES[u["type"]]) for u in d["units"] if u["type"] in FLIES]
    std = [message(s) for s in STANDARD]
    for kind, tags, count, x0, x1, text in d["goals"]:
        assert kind != GOAL_REACH, "no mission has this one: rules.s does not know it"
        t = 0 if kind == GOAL_LAND else tag(tags)
        if kind == GOAL_STOP:
            assert sum(g[0] == GOAL_STOP for g in d["goals"]) == 1
            assert all(u["x"] > x0 for u in d["units"] if u["tags"] & tags), "they come from the left"
        done = 0 if kind in (GOAL_PROTECT, GOAL_LAND) else message("COMPLETE: " + text)
        failed = message("MISSION FAILED: %s - Q: END" % text) if kind in (GOAL_STOP, GOAL_PROTECT) else 0
        goals.append((kind, t, count, x0 & 255, x0 >> 8, x1 & 255, x1 >> 8, done & 255, done >> 8,
                      failed & 255, failed >> 8))
    for i, (trigger, secs, tags, count, x0, x1, action) in enumerate(d["events"]):
        what, _, rest = action.partition(" ")
        a, b = {0: (secs * 25, 0), 1: (0, 0), 2: (tag(tags) if trigger == 2 else 0, count), 3: (x0, x1)}[trigger]
        if what == "message":
            act, arg = 0, message(rest)
        elif what == "spawn":
            act, arg = 1, waves.setdefault(i + 1, len(waves) + 1)
        elif what == "fighters":
            t, n, side, alt = (rest.split() + ["1", "right", "300"][len(rest.split()) - 1:])[:4]
            act, arg = 2, fighter(t) | int(n) << 2 | (side == "left") << 5 | min(255, int(alt) // 2) << 8
        else:
            sys.exit("mkmission.py: event '%s'" % action)
        events.append((trigger, a & 255, a >> 8, b & 255, b >> 8, act, arg & 255, arg >> 8))
    if len(goals) > MAX_GOALS or len(events) > MAX_EVENTS or len(bits) > 8 or len(waves) > 15:
        sys.exit("mkmission.py: %d goals, %d events, %d tags, %d waves" % (len(goals), len(events), len(bits), len(waves)))
    esc = d["escort"].split()
    escort = fighter(esc[0]) | int(esc[1] if len(esc) > 1 else 1) << 2 if esc else 0
    if len(types) > 4 or len(set(parked)) > 1:
        sys.exit("mkmission.py: types of fighters: " + " ".join(types))
    recs = [fighters64.record(t, message) for t in types]
    records = b"".join(recs)
    width = d["w"] // 8 * 8
    head = bytes([len(events), len(goals), min(255, 38 * 16384 // width)]) + struct.pack("<5H", *std) + b"\0"
    for table, size in ((goals, MAX_GOALS), (events, MAX_EVENTS)):
        for k in range(11 if table is goals else 8):
            if table is goals and k in (5, 6):          # no goal needs its x1
                head += struct.pack("<BHB", len(types), at + len(texts), escort) if k == 5 else \
                    struct.pack("<H2B", bare, fighters64.set_of([r[0] for r in recs]) if recs else 0,
                                parked[0] if parked else 0)
                continue
            head += bytes(r[k] for r in table).ljust(size, b"\0")
    assert len(head) == 256 - 70
    return head, texts + records, lambda pc: sum(1 << b for t, b in bits.items() if pc & t), waves, types


def wrap(paragraphs):
    return [l for i, p in enumerate(paragraphs) for l in ([""] if i else []) + textwrap.wrap(" ".join(p.split()), PAGE)]


def strip(d, data):
    """the map: as the panel's, before anything moves (game/strip.s)"""
    cell = [0] * 38
    at = lambda x: min(37, (x >> 6) * data[72] >> 8)  # noqa: E731
    n, objects, movers, table = data[59], data[60] | data[61] << 8, data[64], data[65] | data[66] << 8
    for i in range(n):
        kind, flags, x, _y, _w, _h, _a, _n, bits = struct.unpack_from("<BBHHBBHBB", data, objects + 12 * i)
        later = i < movers and data[table + 8 * i + 4] > 15
        if not flags & 0x10 and not later:              # a wreck
            cell[at(x)] = max(cell[at(x)], 2 if bits & 1 else 1 if 16 <= kind < 19 else 0)
    for c in range(at(d["home_x0"]), at(d["home_x1"]) + 1):
        cell[c] = 3
    return "".join("-_]@"[c] for c in cell)


def campaign(name):
    """what is told before the first mission of a chapter, and after the last one"""
    intro, ending, chapter, last = {}, [], [], None
    for line in open("../data/campaign.txt"):
        k, _, v = [s.strip() for s in line.partition("=")]
        if line.startswith("[chapter"):
            chapter = []
        elif k in ("title", "date"):
            chapter.append(v)
        elif k == "intro":
            chapter += [""] + wrap([v])
        elif k == "missions":
            intro[v.split()[0]], last = chapter, v.split()[-1]
        elif k == "ending":
            ending += ([""] if ending else []) + wrap([v])
    return intro.get(name, []), ending if name == last else []


def briefing(d, plane, data, name):
    out = [d["title"], d["date"], strip(d, data)] + [g[5] for g in d["goals"]] + wrap(d["briefing"].split("\n\n"))
    texts = lambda lines: b"".join(s.upper().encode("ascii") + b"\0" for s in lines) + b"\1"  # noqa: E731
    return bytes([plane, len(d["goals"])] + ([g[0] for g in d["goals"]] + [0] * 4)[:4]) + texts(out) + b"".join(map(texts, campaign(name)))


def read_art(path):
    """name -> rows x width roles, facing right"""
    art, cur = {}, None
    for s in open(path):
        s = s.rstrip("\n")
        if s.startswith("# ") or not s:
            cur = None
        elif cur is None:
            cur = art.setdefault(s, [])
        else:
            cur.append([".#og".index(c) for c in s])
    for k, v in art.items():
        w = max(map(len, v))
        art[k] = np.array([r + [0] * (w - len(r)) for r in v], np.uint8)
        assert art[k].shape[0] <= 8 and art[k].shape[1] <= 12, k
    return art


def place_small(d, art, heights):
    """Guns and parked aircraft become part of the terrain, on whole
    characters so that they share them. Returns (px y, mc x, picture)."""
    hh, out = heights.reshape(-1), []
    for u in d["units"]:
        if u["kind"] < 3:
            continue
        a = art[u["type"]]
        if u["flags"] & 4:
            a = a[:, ::-1]
        h, w = a.shape
        left = (u["x"] - w + 4) // 8 * 8
        top = int(hh[left // 2 + w // 2]) - h + 1
        out.append((top - STRIP_TOP, left // 2, a))
        u["middle"], u["half"] = left + w, w
        d["objects"].append((u["type"], left, top, 2 * w, h, u["flags"], u["tags"]))
    return out


def stamp_small(px, cells, small, wreck):
    for y, x, a in small:
        h, w = a.shape
        if wreck:                                       # burnt out: the lower part, dark
            a = np.where((np.arange(h) >= h - h * 3 // 5)[:, None] & (a > 0), 1, 0)
        part = px[y:y + h, x:x + w]
        part[a > 0] = a[a > 0]
        cells[x // 4:(x + w - 1) // 4 + 1, y // 8:(y + h - 1) // 8 + 1] = True


def vehicles(d, art, heights, waves):
    """object entries, table entries and pictures of everything that moves"""
    hh, vs = heights.reshape(-1), [u for u in d["units"] if u["kind"] < 3]
    index = {id(u): i for i, u in enumerate(vs)}
    types = sorted({u["type"] for u in vs}, key=[u["type"] for u in vs].index)
    pics = b""
    for t in types:
        for a in (art[t], art[t][:, ::-1]):
            full = np.zeros((8, 12), np.uint8)
            full[:a.shape[0], :a.shape[1]] = a
            pics += b"".join(to_bytes(r.reshape(3, 4)) for r in full)
    objs, table, last = [], b"", {}
    for u in vs:
        h, w = art[u["type"]].shape
        left, lead, off = u["x"] - w, 255, 0
        if u["leader"] >= 0:                            # a coupling every w + 1 px
            boss = d["units"][u["leader"]]
            lead = index[id(boss)]
            at, bw = last.get(lead, (boss["left"], 2 * art[boss["type"]].shape[1]))
            left = at - 2 * w - 2 if u["x"] < boss["x"] else at + bw + 2
            last[lead] = (left, 2 * w)
            off = left - boss["left"]
        u["left"] = left
        top = int(hh[min((left + w) // 2, len(hh) - 1)]) - h + 1        # some arrive over the edge
        objs.append((u["type"], left, top, 2 * w, h, u["flags"] | (0 if u["alive"] else 16),
                     48 * types.index(u["type"]), u["tags"]))
        table += struct.pack("<2H2Bh", max(0, u["r0"] - w), max(0, u["r1"] - w),
                             u["mode"] | (waves[u["wave"]] << 4 if u["wave"] else 0), lead, off)
    if len(vs) > MAX_VEHICLES:
        sys.exit("mkmission.py: %d vehicles, limit %d" % (len(vs), MAX_VEHICLES))
    return objs, table, pics


def soldiers(d):
    """the crews stand closer to their guns, which are smaller here"""
    guns = [i for i, u in enumerate(d["units"]) if u["kind"] == 3]
    out, crew = b"", {}
    for x, gun in sorted(d["men"], key=lambda m: (guns.index(m[1]) if m[1] >= 0 else 99)):
        if gun >= 0:
            u, k = d["units"][gun], crew.get(gun, 0)
            crew[gun] = k + 1
            side = u["half"] + 2 + k // 2 * 4
            x = u["middle"] + (side if k & 1 else -side)
        out += struct.pack("<HB", x & ~1, guns.index(gun) if gun >= 0 else 255)
    if len(d["men"]) > MAX_MEN or len(guns) > MAX_GUNS:
        sys.exit("mkmission.py: %d soldiers, %d guns" % (len(d["men"]), len(guns)))
    return out


def role(p, mx, y):
    """Palette index of a structure or tree -> 0 none, 1 dark, 2 light, 3 surface colour."""
    odd = (mx + y) & 1
    if p == 0:
        return 0
    if 112 <= p < 120:                                  # trees
        return 3 if p < 116 or odd else 1
    if 144 <= p < 152:                                  # olive
        return 3 if p < 148 else 1
    if 152 <= p < 160:                                  # wood
        return 2 if p < 155 and odd else 1
    if 160 <= p < 168 or 176 <= p < 184:                # concrete, metal
        return 2 if p % 8 < 4 else (2 if odd and p % 8 < 6 else 1)
    if 72 <= p < 96 or 120 <= p < 128 or p in (1, 2, 9, 11, 128, 133, 136, 139, 140):
        return 2 if 88 <= p < 90 else 1
    if 96 <= p < 104:
        return 0
    return 2                                            # white, red, yellow, ...


def ground_pixel(t, d, mx, y):
    """Colour role d px below the surface: periodic, so that chars repeat."""
    odd = (mx + y) & 1
    if t == RUNWAY and d < 3:
        return 2
    if t == ROAD and d < 2:
        return 2 if d == 0 or odd else 1
    if t == RAIL and d < 4:
        return 2 if d == 0 or (d > 1 and odd) else 1
    if t == FIELD and d < 3:
        return 2 if mx & 1 and d < 2 else 1
    if t == WHEAT and d < 2:
        return 2
    if t == GRASS and d < 5:
        return 3 if d < 3 or odd else 1
    if d >= 8 and (mx % 4, y % 8) in ((1, 2), (3, 6)):  # stones
        return 2
    return 1


def smooth_heights(surface, types, solid_cols):
    """One height per 2 px; cells become straight ramps with few slopes."""
    h = surface[: len(surface) // 8 * 8].reshape(-1, 8)
    out = np.zeros((len(h), 4), int)
    ramps = [np.array(r) for r in ((0, 0, 0, 0), (0, 0, 1, 1), (1, 1, 0, 0), (0, 1, 2, 3), (3, 2, 1, 0))]
    for c in range(len(h)):
        v = h[c][::2]
        if types[c * 8 + 4] == RUNWAY:
            out[c] = int(np.median(v))
            continue
        best = None
        for r in ramps:
            o = int(round(float(np.mean(v - r))))
            e = np.abs(v - r - o).sum()
            if best is None or e < best[0]:
                best = (e, r + o)
        # keep real holes (craters, trenches, river banks)
        out[c] = best[1] if best[0] <= 5 else v
    return out


def terrain_pixels(d, layer="solid"):
    """MC pixels (256 x width/2) of roles, and heights per 2 px."""
    w = d["w"] // 8 * 8
    heights = smooth_heights(d["surface"], d["type"], None)
    hh = heights.reshape(-1)
    px = np.zeros((256, w // 2), np.uint8)
    strip, solid, types = d["strip"], d[layer], d["type"]
    for mx in range(w // 2):
        t, top = types[mx * 2], hh[mx] - STRIP_TOP
        if t == WATER:
            rows = np.nonzero((strip[:, mx * 2] >= 96) & (strip[:, mx * 2] < 104))[0]
            if len(rows):
                wtop, top = rows[0], rows[-1] + 1
                for y in range(wtop, top):
                    px[y, mx] = 2 if y == wtop or ((y & 1) and (mx + (y >> 1)) % 4 < 2) else 0
                hh[mx] = wtop + STRIP_TOP
        for y in range(top, 256):
            px[y, mx] = ground_pixel(t, y - top, mx, y)
        old = d["surface"][mx * 2] - STRIP_TOP
        for y in range(max(0, old - 24), old):          # trees and wheat
            for x in (mx * 2, mx * 2 + 1):
                p = strip[y, x]
                yy = y + top - old
                if yy < top and p and not (96 <= p < 104):
                    r = 2 if 184 <= p < 192 else role(p, mx, y)
                    if d["season"] == 2 and 114 <= p < 120:    # firs under snow
                        r = 1
                    if r and (px[yy, mx] == 0 or r == 3):
                        px[yy, mx] = r
        for y in np.nonzero(solid[:, mx * 2] | solid[:, mx * 2 + 1])[0]:
            p = max(solid[y, mx * 2], solid[y, mx * 2 + 1])
            px[y, mx] = role(int(p), mx, int(y))
    # cells of structures keep their shape: they count more in clustering
    s = solid[:, : w].reshape(32, 8, w // 8, 8).any(axis=(1, 3))
    return px, hh.reshape(-1, 4), s.T


# cost of showing role b where a belongs: shape before colour
COST = np.array([[0, 4, 4, 4], [4, 0, 2, 1], [4, 2, 0, 2], [4, 1, 2, 0]], np.int32)


def cluster(items, weight, limit, dist):
    """Merges the cheapest pairs until at most limit items are left.
    items: list, weight: uses. Returns index -> representative."""
    n = len(items)
    rep = np.arange(n)
    if n <= limit:
        return rep
    D = dist(items).astype(float)
    W = np.array(weight, float)
    alive = np.ones(n, bool)
    np.fill_diagonal(D, np.inf)
    for _ in range(n - limit):
        cost = D * np.minimum(W[:, None], W[None, :])
        i, j = np.unravel_index(np.argmin(cost), cost.shape)
        if W[i] < W[j]:
            i, j = j, i
        W[i] += W[j]
        alive[j] = False
        D[j, :] = D[:, j] = np.inf
        rep[rep == j] = i
    return rep


def char_dist(chars):
    a = np.array(chars).reshape(len(chars), -1)
    n = len(a)
    D = np.zeros((n, n), np.int32)
    for i in range(n):
        D[i] = COST[a[i][None, :], a].sum(1)
    return D


def to_bytes(cell):
    return bytes(int(r[0]) << 6 | int(r[1]) << 4 | int(r[2]) << 2 | int(r[3]) for r in cell)


def rubble_columns(objects, width):
    """Char column ranges; each column of the rubble has one owner."""
    owner, out = {}, []
    for i, (_t, x, _y, w, _h, _f, _g) in enumerate(objects):
        for c in range(max(0, x >> 3), min(width - 1, (x + w - 1) >> 3) + 1):
            part = min(x + w, c * 8 + 8) - max(x, c * 8)
            if part > owner.get(c, (0, 0))[0]:
                owner[c] = (part, i)
        out.append((max(0, x >> 3), min(width - 1, (x + w - 1) >> 3)))
    return [(a, [c if owner[c][1] == i else None for c in range(a, b + 1)]) for i, (a, b) in enumerate(out)]


def water_last(chars, cols):
    """Gives the characters of waves the last codes. Only those that no other
    ground uses, and whose other rows look the same when they go round."""
    wet, land = {}, set()
    for codes, _h, t in cols:
        for c in codes:
            if t & 7 == WATER:
                wet[c] = wet.get(c, 0) + 1
            else:
                land.add(c)
    waves = []
    for c in sorted(wet, key=lambda c: (-wet[c], c)):
        rows = set(to_bytes(chars[c]))
        if c > 1 and c not in land and rows & WAVES and rows <= WAVES | {0, 0x55, 0xAA, 0xFF}:
            waves.append(c)
    waves = waves[:8]
    order = [c for c in range(len(chars)) if c not in waves]
    order += [None] * (MAX_CHARS + 1 - len(chars)) + waves
    new = {c: i for i, c in enumerate(order) if c is not None}
    chars = [np.zeros((8, 4), np.uint8) if c is None else chars[c] for c in order]
    return chars, [(tuple(new[c] for c in codes), h, t) for codes, h, t in cols], MAX_CHARS + 1 - len(waves)


def make_columns(px, heights, types, struct_cells, scenery, px2, rubble, px3, bare, max_cols):
    w = px.shape[1] // 4
    extra = [c for _a, cs in rubble for c in cs if c is not None]
    cells = np.concatenate([p.reshape(32, 8, w, 4).transpose(2, 0, 1, 3) for p in (px, px2, px3)])   # col, row, y, x
    cells = cells[list(range(w)) + [w + c for c in extra] + [2 * w + c for c in bare]]
    where = list(range(w)) + extra + bare                       # its column in the world
    struct_cells = struct_cells[where]
    everything = cells
    deep = cells[:, 31].reshape(len(cells), -1)
    deep = np.array([np.bincount(deep[:, i]).argmax() for i in range(32)]).reshape(8, 4)
    sky_row = np.array([not cells[:, r].any() for r in range(32)])
    deep_row = np.array([(cells[:, r] == deep).all() for r in range(32)])
    top = int(np.argmin(sky_row))
    bottom = 32 - int(np.argmin(deep_row[::-1]))
    # room for a crater of an SC500 in the lowest ground, if possible
    crater = (int(heights.max()) - STRIP_TOP + 8) // 8 + 1
    bottom = max(bottom, min(crater, top + MAX_ROWS, 32))
    rows = bottom - top
    if rows > MAX_ROWS:
        sys.exit("mkmission.py: the band has %d rows, limit %d" % (rows, MAX_ROWS))
    # characters: 0 = sky, 1 = deep soil
    count = {}
    for c, s in zip(cells[:, top:bottom].reshape(-1, 8, 4), struct_cells[:, top:bottom].reshape(-1)):
        k = c.tobytes()
        count[k] = count.get(k, 0) + (8 if s else 1)
    zero, dk = np.zeros((8, 4), np.uint8).tobytes(), deep.astype(np.uint8).tobytes()
    count.pop(zero, None)
    count.pop(dk, None)
    keys = [dk] + sorted(count, key=lambda k: -count[k])
    arr = [np.frombuffer(k, np.uint8).reshape(8, 4) for k in keys]
    raw_chars = len(keys)
    rep = cluster(arr, [1 << 20] + [count[k] for k in keys[1:]], MAX_CHARS, char_dist)
    used = sorted(set(rep.tolist()))
    code = {zero: 0}
    for i, k in enumerate(keys):
        code[k] = 1 + used.index(rep[i])
    chars = [np.zeros((8, 4), np.uint8)] + [arr[i] for i in used]
    # columns
    h = np.clip(heights - (STRIP_TOP + top * 8), 0, 255)
    cols, cmap, n = {}, [], []
    for i, x in enumerate(where):
        key = (tuple(code[c.tobytes()] for c in everything[i, top:bottom]), tuple(h[x]), int(types[x * 8 + 4]) | (128 if scenery[x * 8:x * 8 + 8].any() else 0))
        if key not in cols:
            cols[key] = len(cols)
            n.append(0)
        n[cols[key]] += 1 if not struct_cells[i].any() else 8 if i < w else 3
        cmap.append(cols[key])
    keys = list(cols)
    raw_cols = len(keys)

    def col_dist(ks):
        cd = char_dist(chars)
        a = np.array([k[0] for k in ks])
        hs = np.array([k[1] for k in ks])
        ty = np.array([k[2] for k in ks])
        D = np.zeros((len(ks), len(ks)), np.int32)
        for i in range(len(ks)):
            D[i] = cd[a[i][None, :], a].sum(1) + 6 * np.abs(hs[i] - hs).sum(1) + 400 * (ty[i] != ty)
        return D
    rep = cluster(keys, n, max_cols, col_dist)
    used = sorted(set(rep.tolist()))
    index = {u: i for i, u in enumerate(used)}
    cmap = [index[rep[c]] for c in cmap]
    ruin, at = [], w
    for _a, cs in rubble:
        for c in cs:
            ruin.append(255 if c is None else cmap[at])
            at += c is not None
    field = dict(zip(bare, cmap[at:]))
    cmap = cmap[:w]
    n_chars = len(chars)
    chars, cols, water = water_last(chars, [keys[u] for u in used])
    return dict(ruin=ruin, bare=field, top=96 + top, rows=rows, chars=chars, cols=cols, map=cmap,
                n_chars=n_chars, water=water, raw_chars=raw_chars, raw_cols=raw_cols)


def make_clouds(d):
    """Cloud images -> char shapes. The first four images serve all clouds."""
    imgs = []
    for _x, _y, im in d["clouds"][:4]:
        h, w = (im.shape[0] + 4) // 8 * 8, (im.shape[1] + 4) // 8 * 8
        full = np.zeros((h, w), np.uint8)
        full[: min(h, im.shape[0]), : min(w, im.shape[1])] = im[:h, :w]
        a, b = full[:, ::2], full[:, 1::2]
        m = np.maximum(a, b)
        out = np.zeros_like(m)
        for (y, x), p in np.ndenumerate(m):
            if a[y, x] and b[y, x]:
                out[y, x] = 2 if p < 51 or (p < 53 and (x + y) & 1) else 1
        imgs.append(out)
    keys, count = {}, []
    grids = []
    for im in imgs:
        ch, cw = im.shape[0] // 8, im.shape[1] // 4
        g = []
        for c in im.reshape(ch, 8, cw, 4).transpose(0, 2, 1, 3).reshape(-1, 8, 4):
            k = c.tobytes()
            if np.count_nonzero(c) < 4:     # nothing, or a crumb
                g.append(-1)
                continue
            if k not in keys:
                keys[k] = len(keys)
                count.append(0)
            count[keys[k]] += 1
            g.append(keys[k])
        grids.append((cw, ch, g))
    arr = [np.frombuffer(k, np.uint8).reshape(8, 4) for k in keys]
    rep = cluster(arr, count, CLOUD_CHARS, char_dist)
    used = sorted(set(rep.tolist()))
    shapes = [bytes([cw, ch]) + bytes(0 if c < 0 else CLOUD_FIRST + used.index(rep[c]) for c in g)
              for cw, ch, g in grids]
    clouds = [((x + 4) // 8, (y + 4) // 8, i % max(1, len(shapes)))
              for i, (x, y, _im) in enumerate(d["clouds"])]
    clouds = [c for c in clouds if c[0] + shapes[c[2]][0] <= d["w"] // 8]
    clouds.sort()
    return [arr[u] for u in used], shapes, clouds


def main():
    d = read_dump(sys.argv[1])
    our_words(d, sys.argv[1].split("/")[-1].rsplit(".", 1)[0])
    px, heights, struct_cells = terrain_pixels(d)
    px2 = terrain_pixels(d, "wrecked")[0]
    # game/setup.s hangs the flag's sprites on the pole beyond the home runway
    pole = d["home_x1"] + 9
    rows = np.nonzero(d["solid"][:, pole])[0]
    if len(rows) != 30 or abs(rows[0] + STRIP_TOP - (int(heights.reshape(-1)[pole // 2]) - 29)) > 1:
        sys.exit("mkmission.py: no flagpole at x = %d" % pole)
    art = read_art("data/units64.txt")
    small = place_small(d, art, heights)
    stamp_small(px, struct_cells, small, False)
    stamp_small(px2, struct_cells, small, True)
    waves = rules(d, 0)[3]
    px3 = px.copy()                                     # as if they had taken off
    pristine = terrain_pixels(d)[0]
    for (y, x, a), u in zip(small, [u for u in d["units"] if u["kind"] >= 3]):
        if u["type"] in FLIES:
            px3[y:y + a.shape[0], x:x + a.shape[1]] = pristine[y:y + a.shape[0], x:x + a.shape[1]]
    veh, veh_table, pics = vehicles(d, art, heights, waves)
    rubble = rubble_columns(d["objects"], px.shape[1] // 4)
    flyers = [(len(veh) + i, a, len(cs)) for i, (o, (a, cs)) in enumerate(zip(d["objects"], rubble)) if o[0] in FLIES]
    bare = sorted({a + k for _i, a, n in flyers for k in range(n)})

    def assemble(max_cols):
        t = make_columns(px, heights, d["type"], struct_cells, d["scenery"], px2, rubble, px3, bare, max_cols)
        cloud_chars, shapes, clouds = make_clouds(d)
        dark, light, surf = SEASONS[d["season"]]
        sky = [(y & ~7 | 4 if y else 0, c) for y, c in SKIES[d["light"]]]
        if d["season"] == 2 and d["light"] == 0:
            sky = [(0, 6), (300, 14), (700, 15)]
            sky = [(y & ~7 | 4 if y else 0, c) for y, c in sky]
        cloud_bottom = max([(c[1] + shapes[c[2]][1]) * 8 for c in clouds] or [0])
        zone = ((cloud_bottom + t["top"] * 8) // 2) & ~7 | 4
        if t["top"] * 8 - cloud_bottom < 176:
            sys.exit("mkmission.py: clouds and ground are too close: %d px" % (t["top"] * 8 - cloud_bottom))

        if len(t["map"]) > 72 * 16:                         # game/view.s: lead, game/ground.s: map_lo
            sys.exit("mkmission.py: %d characters are too wide" % len(t["map"]))
        used, nr = len(t["cols"]), t["rows"]
        terrain_cols = t["cols"]
        types = [s.strip()[1:-1] for s in open("../data/units.txt") if s.startswith("[")]
        parts = {"pics": pics, "map": bytes(t["map"])}
        bits = rules(d, 0)[2]
        codes = t["chars"] + [np.zeros((8, 4), np.uint8)] * (CLOUD_FIRST - len(t["chars"])) + cloud_chars
        parts["chars"] = b"".join(to_bytes(c) for c in codes)
        parts["clouds"] = (bytes(c[0] & 255 for c in clouds) + bytes(c[0] >> 8 for c in clouds)
                           + bytes(c[1] for c in clouds) + bytes(c[2] for c in clouds))
        parts["objects"] = b"".join(
            struct.pack("<BBHHBBHBB", types.index(o[0]), o[5], o[1], o[2], o[3], o[4], HEAD + o[6], 0, bits(o[7]))
            for o in veh) + b"".join(
            struct.pack("<BBHHBBHBB", types.index(o[0]), o[5], o[1], o[2], o[3], o[4], a, len(cs), bits(o[6]))
            for o, (a, cs) in zip(d["objects"], rubble)) + bytes(t["ruin"])
        parts["vehicles"], parts["men"] = veh_table, soldiers(d)
        parts["bare"] = b"".join(bytes([i] + [t["bare"][a + k] for k in range(n)]) for i, a, n in flyers) + b"\xff"
        # as many free columns for craters as fit
        fixed = sum(map(len, parts.values())) + sum(map(len, shapes)) + 8 + len(rules(d, 0)[1])
        free = min(FREE_COLS, (WINDOW - MARGIN - HEAD - fixed) // (nr + 5) - used)
        if free < FREE_COLS and max_cols == MAX_COLS:       # share the loss: fewer kinds of terrain
            return assemble(MAX_COLS - (FREE_COLS - free) // 2)
        ncols = used + free
        cols = terrain_cols + [((0,) * nr, (0,) * 4, 0)] * free
        parts["cols"] = bytes(cols[c][0][r] for r in range(nr) for c in range(ncols))
        parts["heights"] = bytes(int(cols[c][1][i]) for i in range(4) for c in range(ncols))
        parts["flags"] = bytes(c[2] for c in cols)
        off, body = {}, b""
        for k in ("pics", "map", "chars", "cols", "heights", "flags", "clouds", "objects", "vehicles", "men", "bare"):
            off[k] = HEAD + len(body)
            body += parts[k]
        off["shapes"] = HEAD + len(body)
        at, table, blob = off["shapes"] + 8, b"", b""
        for i in range(4):
            table += struct.pack("<H", at + len(blob) if i < len(shapes) else 0)
            blob += shapes[i] if i < len(shapes) else b""
        body += table + blob
        tail, texts = rules(d, HEAD + len(body), off["bare"])[:2]
        body += texts
        head = bytes([1, ncols, t["top"], nr]) + struct.pack("<H", len(t["map"]))
        head += bytes([1, len(clouds), 15, 1, dark, light, surf, len(sky)]) + struct.pack("<H", zone)
        head += struct.pack("<3H", d["start_x"], d["home_x0"], d["home_x1"])
        head += struct.pack("<8H", *[off[k] for k in "map chars cols heights flags clouds shapes".split()], len(codes))
        for y, c in sky:
            head += struct.pack("<HB", y, c)
        assert len(head) <= 59
        plane = open("data/tables.c").read().split("plane_data[N_PLANES] = {")[1].split("/* ")
        plane = [p.split(" ")[0] for p in plane[1:]].index(d["plane"])
        nobj = len(veh) + len(d["objects"])
        if nobj > MAX_UNITS:
            sys.exit("mkmission.py: %d units, limit %d" % (nobj, MAX_UNITS))
        data = (head.ljust(59, b"\0") + struct.pack("<BHBBBHBH", nobj, off["objects"], used, plane, len(veh), off["vehicles"],
                                                     len(d["men"]), off["men"])) + tail + body
        assert data[83] == 0
        data = data[:83] + bytes([t["water"]]) + data[84:]
        assert len(data) == HEAD + len(body)
        info = ("%d bytes, %d chars wide, band rows %d-%d, chars %d (from %d, %d are waves), columns %d (from %d), %d clouds, %d objects, %d vehicles, %d soldiers, %d free columns, %d bytes of messages and fighters"
                % (len(data), len(t["map"]), t["top"], t["top"] + nr - 1, t["n_chars"], t["raw_chars"], MAX_CHARS + 1 - t["water"],
                 used, t["raw_cols"], len(clouds), nobj, len(veh), len(d["men"]), free, len(texts)))
        return data, plane, info

    data, plane, info = assemble(MAX_COLS)
    print("%s: %s" % (sys.argv[2], info))
    if len(data) > WINDOW:
        sys.exit("mkmission.py: larger than the %d byte window" % WINDOW)
    open(sys.argv[2], "wb").write(data)
    open(sys.argv[3], "wb").write(briefing(d, plane, data, os.path.basename(sys.argv[3])[:-4]))

    if len(sys.argv) > 4:
        from PIL import Image
        sys.path.insert(0, __file__.rsplit("/", 1)[0])
        import viewref
        m = viewref.Mission(data)
        rows, W = [], 1600
        y0 = 1024 - 190
        for x in range(0, m.width * 8, W):
            rows.append(m.render(x, y0, W, 190))
            m.draw_vehicles(rows[-1], x, y0)
        m.destroy()
        for o in d["objects"]:              # and every structure in ruins
            if len(rows) < 12:
                rows.append(m.render(max(0, min(o[1] - 700, m.width * 8 - W)), y0, W, 190))
        Image.fromarray(np.array(PEPTO, np.uint8)[np.vstack(rows)]).save(sys.argv[4])


if __name__ == "__main__":
    main()
