#!/usr/bin/env python3
"""ptrcheck.py FILE.c.s... - finds a fault of cc65 2.18's optimizer.

For an address like (u8 *)0xA000 + n the low byte of ptr1 is stored before a
loop and taken as known inside it, although the loop itself changes ptr1.
From the second round on it reads from a wrong place. The sign of it: the high
byte of a pointer is stored, but between that and the last store of its low
byte there is a label which a later line jumps back to."""
import re
import sys

STORE = re.compile(r"\tst[axy]\s+(ptr[1-4]|sreg|regsave)(\+1)?$")
JUMP = re.compile(r"\t(?:j|b)\w\w\s+(L[0-9A-F]{4})$")
LABEL = re.compile(r"(L[0-9A-F]{4}):")


def low_follows(lines, n, ptr):
    """the low byte is stored after the high one, before anything else uses
    the pointer or the program goes elsewhere: that is in order"""
    for line in lines[n + 1:n + 8]:
        m = STORE.search(line)
        if m and m.group(1) == ptr and not m.group(2):
            return True
        if ptr in line or LABEL.match(line) or JUMP.search(line) or "\tjsr" in line or "\trts" in line:
            return False
    return False


wrong = files = 0
for path in sys.argv[1:]:
    files += 1
    lines = open(path).read().split("\n")
    heads = {}                          # label -> last line that jumps to it
    for n, line in enumerate(lines):
        m = JUMP.search(line)
        if m:
            heads[m.group(1)] = n
    low, loop, func = {}, 0, "?"
    for n, line in enumerate(lines):
        if line.startswith(".proc"):
            func, low, loop = line.split()[1].rstrip(":"), {}, n
        m = LABEL.match(line)
        if m and heads.get(m.group(1), -1) > n:
            loop = n
        m = STORE.search(line)
        if not m:
            continue
        if not m.group(2):
            low[m.group(1)] = n
        elif low.get(m.group(1), n) < loop and not low_follows(lines, n, m.group(1)):
            print("%s:%d: %s: the low byte of %s is from before the loop" % (path, n + 1, func, m.group(1)))
            wrong += 1
print("ptrcheck: %d files, %d problems" % (files, wrong))
sys.exit(1 if wrong else 0)
