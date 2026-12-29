#!/usr/bin/env python3
"""boottest.py D64 DIR - starts the disk as a person would and looks at the
way to the menu: the picture, the music, the bar, the times, and whether the game
in memory is the one in DIR/stuka64.prg. Then without a fast loader, as on an
unknown drive, and on an NTSC machine, which gets a message."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

disk, where = os.path.abspath(sys.argv[1]), sys.argv[2]
game, boot = vd.load_labels(where + "/stuka64.lbl"), vd.load_labels(where + "/boot.lbl")
prg = open(where + "/stuka64.prg", "rb").read()[2:]
pic = open(where + "/pic.bin", "rb").read()
# music.s's: other files have a label of that name, too
NOW = next(int(f[1], 16) for f in map(str.split, open(where + "/stuka64.lbl")) if f[2] == ".now" and 0xC800 <= int(f[1], 16) < 0xD000)
START, DOWN = 0x080D, boot["load_game"]


def fail(what):
    sys.exit("boottest: " + what)


def seconds(v):
    t = v.read(0xDD08, 3)
    return (t[2] >> 4) * 600 + (t[2] & 15) * 60 + (t[1] >> 4) * 10 + (t[1] & 15) + t[0] / 10


def ram(v, at, size):
    bank = v.bank("ram")
    return b"".join(v.request(1, struct.pack("<BHHBH", 0, at + i, at + min(i + 1024, size) - 1, 0, bank))[2:] for i in range(0, size, 1024))


def go(v, *at):
    for _ in range(100000):
        if v.run() in at:
            return v.pc
    fail("does not come to $%04x" % at[0])


def way(fast):
    v = vd.Vice(disk)
    try:
        v.breakpoint(START)
        go(v, START)
        v.write(0xDD0E, bytes([v.read(0xDD0E, 1)[0] | 0x80]))
        for reg in (0xDD0B, 0xDD0A, 0xDD09, 0xDD08):
            v.write(reg, b"\0")
        v.breakpoint(DOWN)
        if not fast:                    # as if the ROM of the drive were another one
            v.breakpoint(boot["start"])
            go(v, boot["start"])
            at = v.read(0x0801, 0x400).index(b"\xBA\x86\x49")
            v.write(0x0801 + at, b"\0")
        go(v, DOWN)
        t = [seconds(v)]
        if v.read(boot["_disk_fast"], 1)[0] != fast:
            fail("fast loader: %d" % v.read(boot["_disk_fast"], 1)[0])
        if ram(v, 0xE000, 8000) != pic[:8000] or ram(v, 0xC000, 1000) != pic[8000:9000]:
            fail("the picture is not there")
        if bytes(c & 15 for c in v.colour_ram()) != pic[9000:10000]:
            fail("the picture's colours are not there")
        if v.read(boot["_music_on"], 1)[0] != fast:
            fail("music: %d" % v.read(boot["_music_on"], 1)[0])
        v.screenshot(where + "/boot-picture.png")
        v.breakpoint(boot["load_game"] + 3)
        # its last instruction: jmp GAME
        code = v.read(DOWN, 128)
        end = DOWN + code.index(b"\x4C\x0D\x08")
        v.breakpoint(end)
        go(v, end)
        t.append(seconds(v))
        filled = sum(c == 0x77 for c in v.read(0xC000 + 960, 40))
        if fast and filled != 40:
            fail("the bar ends at %d" % filled)
        there = bytearray(ram(v, 0x0801, len(prg)))
        for name in ("_disk_fast", "_music_on", "_menu_there"):     # what the boot program leaves
            there[game[name] - 0x0801] = prg[game[name] - 0x0801]
        if bytes(there) != prg:
            k = next(i for i in range(len(prg)) if there[i] != prg[i])
            fail("the game differs at $%04x" % (0x0801 + k))
        # menu3 waits at $0400; the game's start puts it at $9D00 (looked at below)
        for part, at in ((".menu", 0xA000), (".menu2", 0xC800), (".menu3", 0x0400)):
            menu = open(where + "/stuka64.prg" + part, "rb").read()
            if part != ".menu2" and ram(v, at, len(menu)) != menu:      # 2: the music's variables
                fail("stuka64%s is not there" % part)
        now = v.read(NOW, 1)
        v.breakpoint(game["_menu_main"])
        go(v, game["_menu_main"])
        if ram(v, 0x9D00, len(menu)) != menu:
            fail("stuka64.menu3 is not in its place in the menu")
        t.append(seconds(v))
        if v.read(game["_menu_there"], 1) != b"\0" or v.read(game["_disk_fast"], 1)[0] != fast:
            fail("the menu begins wrong")
        v.breakpoint(game["tick_input_done"])
        for _ in range(10):
            go(v, game["tick_input_done"])
        if v.read(NOW, 1) != b"\0" or fast and now != b"\0":
            fail("no music in the menu")
        v.screenshot(where + "/boot-menu.png")
        print("boottest: %s: picture%s after %.1f s, all loaded after %.1f s, menu after %.1f s" % (
            "fast loader" if fast else "KERNAL", " and music" if fast else "", *t), flush=True)
    finally:
        v.quit()


way(1)
way(0)
v = vd.Vice(disk, machine="-ntsc")
try:
    v.breakpoint(START)
    go(v, START)
    v.breakpoint(0xE386)                    # BASIC: READY.
    v.breakpoint(boot["start"])
    v.breakpoint(0xA474)
    if go(v, 0xE386, 0xA474, boot["start"]) == boot["start"]:
        fail("it starts on an NTSC machine")
    screen = v.read(0x0400, 1000)
    text = "".join(chr(c + 64) if 0 < c < 32 else chr(c) if 32 <= c < 64 else "." for c in screen)
    if "STUKA64 NEEDS A PAL C64" not in text:
        fail("no message on an NTSC machine")
    print("boottest: NTSC: a message, and back to BASIC")
finally:
    v.quit()
print("boottest: ok")
