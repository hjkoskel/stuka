#!/usr/bin/env python3
"""loadtest.py D64 LABELS DISK_DIR [DRIVE_TYPE...] - every file of the disk
through the game's own loader (raw in game/load.s), on each of these drives
(1541 1542 1570 1571 1581; 1542 is VICE's name for the 1541-II), compared with
what was written. A 1581 needs a .d81; it only shows that the game notices."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

disk, lab, files = os.path.abspath(sys.argv[1]), vd.load_labels(sys.argv[2]), sys.argv[3]
STUB = 0x0700
NAME = 0x0780
bad = 0
for drive in sys.argv[4:] or ["1541", "1542", "1571"]:
    v = vd.Vice(disk, extra=["-drive8type", drive, "-drive8truedrive"] + os.environ.get("VICE_EXTRA", "").split())
    try:
        v.breakpoint(lab["tick_input_done"])
        v.run()
        fast = v.read(lab["_disk_fast"], 1)[0]
        only = os.environ.get("ONLY", "").split()
        slow, total, secs = os.environ.get("SLOW"), 0, 0.0
        if slow:                        # as if the drive could not do it
            v.breakpoint(STUB + 3)
            v.write(STUB, b"\x20" + struct.pack("<H", lab["_drive_stop"]) + b"\x4C" + struct.pack("<H", STUB + 3))
            v.jump(STUB)
            v.run()
            v.write(lab["_disk_fast"], b"\0")
        print("drive %s: %s" % (drive, "the fast loader runs" if fast == 1 else "the KERNAL loads"), flush=True)
        v.breakpoint(STUB + 7)
        v.write(STUB, bytes([0xA9, NAME & 255, 0xA2, NAME >> 8, 0x20]) + struct.pack("<H", lab["raw"]) + b"\x4C" +
                struct.pack("<H", STUB + 7))
        for name in sorted(os.listdir(files)) + ["nofile"]:
            if only and name not in only or name in ("game", "pic"):       # tools/boottest.py
                continue
            data = open(os.path.join(files, name), "rb").read() if name != "nofile" else None
            v.write(NAME, name.upper().encode().ljust(8, b"\0"))
            v.write(lab["_music_on"], b"\0")        # menu2 comes over the player
            v.write(0xDD0E, bytes([v.read(0xDD0E, 1)[0] | 0x80]))
            for reg in (0xDD0B, 0xDD0A, 0xDD09, 0xDD08):
                v.write(reg, b"\0")
            v.jump(STUB)
            v.run()
            r = v.registers()
            tod = v.read(0xDD08, 3)
            t = (tod[2] >> 4) * 600 + (tod[2] & 15) * 60 + (tod[1] >> 4) * 10 + (tod[1] & 15) + tod[0] / 10
            if data is None:
                ok = r["A"] != 0
            else:
                at, ram = struct.unpack("<H", data[:2])[0], v.bank("ram")
                there = b"".join(v.request(1, struct.pack("<BHHBH", 0, at + i, at + min(i + 1024, len(data) - 2) - 1, 0, ram))[2:]
                                 for i in range(0, len(data) - 2, 1024))
                ok = r["A"] == 0 and there == data[2:] and struct.unpack("<H", v.read(lab["ptr1"], 2))[0] == at + len(data) - 2
                total, secs = total + len(data), secs + t
            if not ok or os.environ.get("VERBOSE"):
                print("  %-7s %5d bytes %5.1f s%s" % (name, len(data or b""), t, "" if ok else "  WRONG, error %d" % r["A"]))
            bad += not ok
        print("  %d bytes in %.1f s: %.0f per second" % (total, secs, total / max(secs, .1)), flush=True)
    finally:
        v.quit()
sys.exit(1 if bad else 0)
