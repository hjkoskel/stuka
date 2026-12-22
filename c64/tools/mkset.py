#!/usr/bin/env python3
"""mkset.py N FIGHTERS_DIR OUT - the pictures of the enemies' types, set N
(from 1; tools/fighters64.py), for the game disk. They belong at $E000, where
the start-up code of a mission still is when they are loaded. So they are
packed as two halves, of 2048 bytes each:

    $C400  the length of the first half
    $C402  the first half, at most 838 bytes: it waits in the hidden screen
    ...    the second half: flow_split (game/disk.s) moves it to the end of
           the sprites' memory, behind the start-up code. Without its last
           8 bytes, which are 0

fighters_load unpacks them when the start-up code has done its work."""
import sys

sys.path.insert(0, __file__.rsplit("/", 1)[0])
import fighters64  # noqa: E402
import pack  # noqa: E402

HALF, FIRST, SECOND = 2048, 0xC747 - 0xC402, 0x380      # SECOND and SPARE: see disk.s, too
SPARE = 8
kind, types = fighters64.SETS[int(sys.argv[1]) - 1]
data = b"".join(open("%s/%s%02d.bin" % (sys.argv[2], kind, t), "rb").read() for t in types)
halves = [data[i:i + HALF] for i in range(0, len(data), HALF)]
if len(halves) > 1:             # to unpack it in place takes some bytes more: the last are 0
    halves[1], rest = halves[1][:-SPARE], halves[1][-SPARE:]
    if any(rest):
        sys.exit("mkset.py: the last picture does not end with zeros")
packed = [pack.encode(h, pack.parse(h)) for h in halves] + [b""]
if len(data) > 4096 or len(packed[0]) > FIRST or len(packed[1]) > SECOND:
    sys.exit("mkset.py: set %s: %d bytes, packed %d + %d" % (sys.argv[1], len(data), len(packed[0]), len(packed[1])))
if pack.decode(packed[0], 0xE000, 0x10000) != halves[0] or \
        len(halves) > 1 and pack.decode(packed[1], 0xE800, 0xF000 - len(packed[1])) != halves[1]:
    sys.exit("mkset.py: wrong result")
word = lambda v: bytes([v & 255, v >> 8])  # noqa: E731
open(sys.argv[3], "wb").write(word(0xC400) + word(len(packed[0])) + packed[0] + packed[1])
