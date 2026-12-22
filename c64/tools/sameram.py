#!/usr/bin/env python3
"""sameram.py HOST VICE MISSION_BIN - compares two --screen dumps: $C000 to
$CFFF (screens, characters) and the mission memory at $A000, as far as the
mission file goes. Names the first addresses that differ."""
import sys

a, b = (open(p, "rb").read() for p in sys.argv[1:3])
size = 4096 + len(open(sys.argv[3], "rb").read())
if len(a) < size or len(b) < size:
    sys.exit("sameram.py: dumps of %d and %d bytes, expected %d" % (len(a), len(b), size))
bad = [i for i in range(size) if a[i] != b[i]]
# overlay characters no cell uses keep old contents: they may differ
shown = set(a[:1000]) | set(a[1024:2024])
bad = [i for i in bad if not (2048 + 176 * 8 <= i < 4096 and (i - 2048) // 8 not in shown)]
for i in bad[:8]:
    at = 0xC000 + i if i < 4096 else 0xA000 + i - 4096
    print("$%04X: host $%02X, C64 $%02X" % (at, a[i], b[i]))
if bad:
    sys.exit("sameram.py: %d bytes differ" % len(bad))
