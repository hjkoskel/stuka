#!/usr/bin/env python3
"""mktext.py IN OUT - a text for the menu (game/menu.c): lines that end with
0, after the last one a 1. Lines with # are not part of it."""
import sys

lines = [s.rstrip("\n") for s in open(sys.argv[1]) if not s.startswith("#")]
assert all(len(s) <= 39 for s in lines), max(lines, key=len)
open(sys.argv[2], "wb").write(b"".join(s.encode("ascii") + b"\0" for s in lines) + b"\1")
