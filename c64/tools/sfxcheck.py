#!/usr/bin/env python3
"""sfxcheck.py D64 LABELS DIR - records every effect of game/sfx.s from VICE's SID
(DIR/sfx.wav, one second and a half each, in the order of sound64.h) and puts its length,
loudness and brightness beside the PC's recordings."""
import os
import re
import struct
import sys
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

disk, lab, where = os.path.abspath(sys.argv[1]), vd.load_labels(sys.argv[2]), sys.argv[3]
names = re.findall(r"#define SFX_(\w+)\s+\d+", open("game/sound64.h").read())
PC = dict(MG="konsu", CANNON="itexpl1", RELEASE="hit2", BRAKES="hit3", HIT="hit1", SPLASH="spla1", EXPLO_SMALL="bomb2",
          EXPLO_BIG="bomb1", EXPLO_HUGE="bomb3", CRASH="crash1", AA_MG="kk", AA_GUN="it", FLAK="itexpl2", RIFLE="konsu1", DIE="aargh2")
STUB, TICKS = 0x0700, 38            # 1.52 s each
path = os.path.abspath(where + "/sfx.wav")
if not os.environ.get("AGAIN"):
    v = vd.Vice(disk, extra=["-sounddev", "wav", "-soundarg", path], warp=False)
    try:
        for stop in ("_flow_menu", "_music_start"):
            v.breakpoint(lab[stop])
            while v.run() != lab[stop]:
                pass
        v.set_a(0xFF)                           # no music
        v.breakpoint(lab["tick_input_done"])
        v.run()
        v.breakpoint(STUB + 6)
        for reg, x in (3, 8), (10, 8), (17, 4), (23, 0xF4), (24, 0x1F):     # as sfx_init does
            v.write(0xD400 + reg, bytes([x]))
        for k in range(len(names)):
            back = v.pc
            v.write(STUB, bytes([0xA9, k, 0x20]) + struct.pack("<H", lab["_sfx"]) + b"\xEA\xEA")
            v.jump(STUB)
            while v.run() != STUB + 6:
                pass
            v.jump(back)
            for _ in range(TICKS):
                v.run()
    finally:
        v.quit()


def measure(x, sr):
    n = sr // 100
    e = np.sqrt(np.array([(x[i:i + n] ** 2).mean() for i in range(0, len(x) - n, n)]))
    loud = np.where(e > e.max() * 0.12)[0]
    a, b = loud[0] * n, (loud[-1] + 1) * n
    s = np.abs(np.fft.rfft(x[a:b] * np.hanning(b - a)))
    f = np.arange(len(s)) * sr / (b - a)
    use = f < 5500
    return (b - a) / sr, e.max(), (s * f)[use].sum() / s[use].sum()


w = wave.open(path)
sr, ch = w.getframerate(), w.getnchannels()
x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float)[::ch]
one = int(sr * TICKS / 25.0627)
x = x[-one * len(names) - int(0.02 * sr):]
print("%-12s %21s   %21s" % ("", "C64", "PC"))
for k, name in enumerate(names):
    c = measure(x[k * one:(k + 1) * one] - x[k * one:(k + 1) * one].mean(), sr)
    p = wave.open("../data/sfx/%s.wav" % PC[name])
    d = p.readframes(p.getnframes())
    y = np.frombuffer(d, np.uint8).astype(float) - 128 if p.getsampwidth() == 1 else np.frombuffer(d, np.int16) / 256.0
    q = measure(y, p.getframerate())
    print("%-12s %.2f s %5d %5d Hz   %.2f s %5d %5d Hz" % ((name,) + c + (q[0], q[1] * 100, q[2])))
