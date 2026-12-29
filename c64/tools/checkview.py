#!/usr/bin/env python3
"""checkview.py [--part K/N] PRG LABELS MISSION_BIN - puts the camera at
many places in VICE and compares every pixel of the view, the gap and the
HUD with viewref.py. All 64 fine-scroll offsets are covered at each of
the interesting heights (clouds, sky bands, colour split, ground)."""
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive  # noqa: E402
import viewref  # noqa: E402

COL0 = vicedrive.PIC_X
VIEW, HUD = 55, 227


def cameras(m):
    maxx, maxy = m.width * 8 - 312, 1024 - 160
    bands = [i for i in range(1, 1024) if m.sky[i] != m.sky[i - 1]] + [m.zone]
    ys = [0, 200, 440, m.zone - 80, m.top * 8 - 100, maxy - 7] + [b - 150 for b in bands] + [b - 7 for b in bands]
    out = []
    for f in range(64):
        y = min(maxy, max(0, (ys[f % len(ys)] & ~7) + (f >> 3)))
        x = min(maxx, (f * 1237 % maxx & ~7) + (f & 7))
        out.append((x, y))
    # a colour change on every line of the view, also next to the gap
    out += [(100 + i, bands[-1] - i) for i in range(1, 160, 1) if bands[-1] - i <= maxy]
    return out


def waves(m, shown):
    """The river moves (game/effects.s, waves): each of its characters must be in
    one of four positions; draws the reference with that one. Returns which."""
    chars, first, at = struct.unpack_from("<H", m.b, 24)[0], m.b[83], []
    for c in range(first, 116):
        rows, now = m.b[chars + 8 * c:chars + 8 * c + 8], shown[8 * (c - 108):8 * (c - 107)]
        for k in range(4):
            turn = [(2 * k if y & 2 else 8 - 2 * k) & 7 if y & 1 else 0 for y in range(8)]
            if bytes((r << t | r >> (8 - t)) & 255 for r, t in zip(rows, turn)) == now:
                break
        else:
            sys.exit("check-view: character %d is no wave: %s, from %s" % (c, now.hex(), rows.hex()))
        at.append(k)
        bits = np.frombuffer(now, np.uint8)
        m.px[c] = np.repeat(np.stack([(bits >> s) & 3 for s in (6, 4, 2, 0)], -1), 2, 1)
    return at


def main():
    args = sys.argv[1:]
    part, parts = 0, 1
    if args[0] == "--part":
        part, parts = map(int, args[1].split("/"))
        args = args[2:]
    prg, labels, mission = args
    lab, m = vicedrive.load_labels(labels), viewref.Mission(open(mission, "rb").read())
    vice = vicedrive.Vice(os.path.abspath(prg))
    bad, moved = 0, set()
    cams = cameras(m)[part::parts]
    try:
        vice.load_mission(lab, os.path.abspath(prg), mission)
        vice.breakpoint(lab["_game_world"])     # a tick begins, at the start of a frame if in time
        vice.run()
        vice.breakpoint(lab["_view_draw"])
        font = np.unpackbits(np.frombuffer(vice.read(0xF800, 512), np.uint8)).reshape(64, 8, 8)
        for cx, cy in cams:
            seen = 0
            # drawn, shown, whole frame out; a late tick starts in the middle of one
            while seen < 3 or vice.pc == lab["_view_draw"] or not 252 <= vice.registers()["LIN"] < 290:
                if vice.run() == lab["_view_draw"]:
                    vice.write(lab["_view_x"], bytes([cx & 255, cx >> 8, cy & 255, cy >> 8]))
                else:
                    seen += 1               # a crashed aircraft: no sprites
                    vice.write(lab["_pl_dead"], b"\1")
                    for name in ("_so_n", "_gn_n"):         # nor soldiers and gun barrels
                        vice.write(lab[name], b"\0")
                    vice.write(lab["_flag_x"], b"\0\x7f")   # nor the flag, off the map
                    for name in ("_in_bits", "_in_presses", "_in_keys"):
                        vice.write(lab[name], b"\0")
            pic = vice.picture()
            moved.update(enumerate(waves(m, vice.read(0xC800 + 8 * 108, 64))))
            want = np.zeros((196, 304), np.uint8)
            want[:160] = m.render(cx, cy, 304, 160)
            screen = np.frombuffer(vice.read(0xC000 + 840, 120), np.uint8).reshape(3, 40) & 63
            colour = np.frombuffer(vice.colour_ram(), np.uint8)[840:960].reshape(3, 40) & 15
            text = font[screen].transpose(0, 2, 1, 3).reshape(24, 320)
            ink = np.repeat(np.repeat(colour, 8, 0), 8, 1)
            want[HUD - VIEW:] = np.where(text, ink, 0)[:, 7:311]
            got = pic[VIEW:VIEW + 196, COL0 + 7:COL0 + 311]
            ok = got == want
            border = pic[VIEW:VIEW + 196, [COL0 + 6, COL0 + 311]]
            if not ok.all() or border.any():
                bad += 1
                lines = sorted(set((np.nonzero(~ok)[0] + VIEW).tolist()))
                if bad <= 5:
                    print("camera %d,%d: %d pixels wrong, lines %s" % (cx, cy, (~ok).sum(), lines[:12]))
        print("check-view part %d/%d: %d cameras, %d wrong, %d waves in %d positions"
              % (part, parts, len(cams), bad, 116 - m.b[83], len(moved)))
        bad += len(moved) != 4 * (116 - m.b[83])        # they must move
    finally:
        vice.quit()
    sys.exit(bad != 0)


if __name__ == "__main__":
    main()
