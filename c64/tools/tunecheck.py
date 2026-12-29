#!/usr/bin/env python3
"""tunecheck.py D64 LABELS DIR [TUNE...] - records the three tunes from VICE's
SID (DIR/stuka.wav, hymn.wav, kamerad.wav), and looks for the notes that
mktunes.py wrote (DIR/tune-*.txt) in what is heard. Each note's own pitch must be
louder than the ones a semitone beside it. The short chords of the Stuka-Lied
drown in the drum and the melody; SOLO=2 plays that voice alone."""
import os
import struct
import sys
import wave

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

disk, labels, where = os.path.abspath(sys.argv[1]), sys.argv[2], sys.argv[3]
lab = vd.load_labels(labels)
TUNES = [("stuka", 120.2), ("hymn", 75.9), ("kamerad", 100)]
# the player's own names; sfx.s has some of them, too
mine = {}
for line in open(labels):
    a, n = line.split()[1:3]
    if 0xC800 <= int(a, 16) < 0xD000:
        mine[n.lstrip(".")] = int(a, 16)
SOLO = os.environ.get("SOLO")
UNIT = 8
REPEAT = 1.1                    # a little of the second round, too


def record(k, name, bpm):
    path = os.path.abspath("%s/%s.wav" % (where, name))
    voices = [[tuple(map(int, e.split(":"))) for e in line.split()] for line in open("%s/tune-%s.txt" % (where, name))]
    seconds = sum(n for _, n in voices[0]) / UNIT * 60 / bpm
    if os.environ.get("AGAIN"):                 # only listen to the last recording
        return path, voices
    v = vd.Vice(disk, extra=["-sounddev", "wav", "-soundarg", path], warp=False)
    try:
        for stop in ("_flow_menu", "_music_start"):     # the title wants its tune
            v.breakpoint(lab[stop])
            while v.run() != lab[stop]:
                pass
        v.set_a(k)
        v.breakpoint(lab["tick_input_done"])
        v.run()
        if SOLO:                                # the others hide the chords
            v.write(mine["drums"], b"\0")
            for i in range(3):
                if str(i + 1) != SOLO:
                    v.write(mine["ad"] + i, b"\0")
                    v.write(mine["sr"] + i, b"\0")
        for _ in range(int((seconds * REPEAT + 1) * 25)):
            v.run()
    finally:
        v.quit()
    return path, voices


def listen(path, voices, bpm):
    w = wave.open(path)
    sr, ch = w.getframerate(), w.getnchannels()
    x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float)[::ch]
    first = np.argmax(abs(x - x[0]) > 200)
    x = x[first:]
    print("  %.1f s recorded, loudest %d, average %d" % (len(x) / sr, abs(x).max(), np.sqrt((x ** 2).mean())))
    unit = 60 / bpm / UNIT

    def check(offset):
        out = []
        for v, voice in enumerate(voices):
            n = 8192 if not v else 12288
            win = np.hanning(n)
            harmonics = (1, 2, 3) if not v else range(1, 8)     # of a low note only the higher ones differ enough
            at = good = all_ = 0
            for note, d in voice:
                i = int((offset + at * unit) * sr) if v else int((offset + (at + d * 0.45) * unit) * sr) - n // 2
                at += d
                if note == 255 or d < 4 or i < 0 or i + n > len(x):
                    continue
                m = np.abs(np.fft.rfft(x[i:i + n] * win, 4 * n))

                def loud(k):
                    f = 440 * 2 ** ((k + 24 - 69) / 12) * 4 * n / sr
                    return sum(m[int(f * h * 0.99):int(f * h * 1.01) + 2].max() / (h if not v else 1) for h in harmonics)
                k = note & 63
                all_ += 1
                good += loud(k) > (1.5 if not v else 1.1) * max(loud(k - 1), loud(k + 1))
            out.append(good / max(all_, 1))
        return out
    best = max((check(o), o) for o in np.arange(-0.1, 0.3, 0.02))
    print("  notes heard: " + ", ".join("voice %d: %d %%" % (i + 1, round(100 * g)) for i, g in enumerate(best[0])), "(begins at %.2f s)" % best[1])
    return best[0]


bad = False
for k, (name, bpm) in enumerate(TUNES):
    if len(sys.argv) > 4 and name not in sys.argv[4:]:
        continue
    print(name, flush=True)
    path, voices = record(k, name, bpm)
    heard = listen(path, voices, bpm)
    bad |= min(heard) < 0.85 and not (name == "stuka" and heard[1] == min(heard))
sys.exit(int(bad))
