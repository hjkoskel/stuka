#!/usr/bin/env python3
# Stuka - a side-view dive bomber game.
# Copyright (C) 2026  Stuka authors
# Licensed under the GNU GPL version 3 or later; see COPYING.
"""Turn a recording into a 4-channel ProTracker MOD (M.K.) for raylib.

A MOD cannot hold a recording as such, only 8-bit samples of at most
128 KiB triggered by patterns. So the recording is cut into up to 31
consecutive chunks, one sample each, and the patterns trigger them one
after the other, on all four channels at once (centred and loud).

The cut points follow the arithmetic of raylib's MOD player (jar_mod.h)
exactly, so the chunks join without gaps:
  - it renders at 48000 Hz;
  - a row lasts speed * (48000*5 // (2*bpm)) + 2 output samples;
  - a channel steps (3546894 // 48000 << 10) // period / 1024 sample
    frames per output sample (the period is used as it is, finetune 0);
  - a sample is at most 65534 bytes: jar_mod keeps a sample's length in
    bytes in 16 bits, so a longer one wraps round.
The finest sample rate whose 31 samples still hold the recording is
chosen; for 2.5 minutes that is about 12.5 kHz, the sound of an old
record.
The song has no jump or pattern break at its end: jar_mod measures a
song's length by playing it until the order list wraps, and a jump back
to the start never counts as a wrap, so such a MOD hangs the loader.

Usage: tools/audio2mod.py INPUT OUTPUT.mod [--title TEXT] [--period P]
(--period forces a sample rate: 48000 * (73*1024 // P) / 1024 Hz)
Needs ffmpeg and numpy.
"""

import argparse
import math
import subprocess
import sys

import numpy as np

PLAYRATE = 48000
PAL_CLOCK = 3546894
MAX_SAMPLE = 65534           # bytes: the format allows 131070, but jar_mod
                             # keeps the doubled length in 16 bits
SPEED = 6
ROWS_PER_PATTERN = 64


def row_out_samples(bpm):
    return SPEED * ((PLAYRATE * 5) // (2 * bpm)) + 2


def decode(path, rate):
    cmd = ["ffmpeg", "-v", "fatal", "-i", path, "-vn", "-ac", "1", "-ar", str(rate),
           "-f", "f32le", "-"]
    raw = subprocess.run(cmd, check=True, stdout=subprocess.PIPE).stdout
    return np.frombuffer(raw, dtype="<f4").astype(np.float64)


def to_8bit(x, seed=1941):
    # level: the loud passages near full scale, rare peaks rounded off
    ref = np.percentile(np.abs(x), 99.97)
    if ref <= 0:
        ref = 1.0
    y = np.tanh(x / ref * 1.1) / math.tanh(1.1)
    # short fades so the loop does not click
    n = min(len(y) // 4, 2000)
    y[:n] *= np.linspace(0.0, 1.0, n)
    y[-n:] *= np.linspace(1.0, 0.0, n)
    # triangular dither of one step, then 8 bits signed
    rng = np.random.default_rng(seed)
    d = rng.random(len(y)) - rng.random(len(y))
    q = np.clip(np.round(y * 126.0 + d), -127, 127)
    return q.astype(np.int8)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("input")
    ap.add_argument("output")
    ap.add_argument("--title", default="stuka")
    ap.add_argument("--period", type=int, default=0)
    a = ap.parse_args()

    # the length, to choose the rate
    probe = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of",
                            "default=nw=1:nk=1", a.input], check=True, stdout=subprocess.PIPE)
    duration = float(probe.stdout)
    if not a.period:
        a.period = 113
        while PLAYRATE * (((PAL_CLOCK // PLAYRATE) << 10) // a.period) / 1024.0 * (duration + 1.0) > \
                30 * (MAX_SAMPLE - 512):
            a.period += 1

    step = ((PAL_CLOCK // PLAYRATE) << 10) // a.period     # 1/1024 frames per output sample
    rate = PLAYRATE * step / 1024.0                        # frames per second, exact
    pcm = to_8bit(decode(a.input, int(round(rate))))
    seconds = len(pcm) / rate

    # the tempo: whole patterns that just cover the recording
    best = None
    for bpm in range(32, 256):
        row_s = row_out_samples(bpm) / PLAYRATE
        rows = math.ceil(seconds / row_s)
        pats = math.ceil(rows / ROWS_PER_PATTERN)
        tail = pats * ROWS_PER_PATTERN * row_s - seconds
        per_row = row_out_samples(bpm) * step / 1024.0
        chunk_rows = int((MAX_SAMPLE - 8) // per_row)
        chunks = math.ceil(rows / chunk_rows)
        if chunks <= 31 and pats <= 64 and (best is None or tail < best[0]):
            best = (tail, bpm, rows, pats, chunk_rows, chunks, per_row)
    if best is None:
        sys.exit("audio2mod: too long for 31 samples at this rate; raise --period")
    tail, bpm, rows, pats, chunk_rows, chunks, per_row = best

    samples = []
    for k in range(chunks):
        start = int(math.floor(k * chunk_rows * per_row))
        end = int(math.ceil((k + 1) * chunk_rows * per_row)) + 4
        s = pcm[start:min(end, len(pcm))]
        if len(s) & 1:
            s = np.append(s, np.int8(0))
        samples.append(s.tobytes())
    assert all(2 <= len(s) <= MAX_SAMPLE for s in samples)

    out = bytearray()
    out += a.title.encode("ascii", "replace")[:20].ljust(20, b"\0")
    for i in range(31):
        if i < len(samples):
            name = ("part %d" % (i + 1)).encode().ljust(22, b"\0")
            out += name + (len(samples[i]) // 2).to_bytes(2, "big") + bytes([0, 64]) + \
                (0).to_bytes(2, "big") + (1).to_bytes(2, "big")
        else:
            out += bytes(22) + bytes([0, 0, 0, 64, 0, 0, 0, 1])
    out += bytes([pats, 127])
    out += bytes(range(pats)) + bytes(128 - pats)
    out += b"M.K."

    def cell(sample, period, effect, param):
        return bytes([(sample & 0xF0) | (period >> 8), period & 0xFF,
                      ((sample & 0x0F) << 4) | effect, param])

    for p in range(pats):
        for r in range(ROWS_PER_PATTERN):
            row = p * ROWS_PER_PATTERN + r
            for c in range(4):
                eff, par = 0, 0
                if row == 0 and c == 0:
                    eff, par = 0xF, SPEED
                elif row == 0 and c == 1:
                    eff, par = 0xF, bpm
                if row % chunk_rows == 0 and row // chunk_rows < chunks:
                    out += cell(row // chunk_rows + 1, a.period, eff, par)
                else:
                    out += cell(0, 0, eff, par)
    for s in samples:
        out += s

    with open(a.output, "wb") as f:
        f.write(out)
    print("%s: %.1f s, period %d, %d Hz, %d samples of %d rows, %d patterns at %d bpm, %.2f s of silence "
          "at the end, %d bytes" % (a.output, seconds, a.period, round(rate), chunks, chunk_rows, pats, bpm,
                                    tail, len(out)))


if __name__ == "__main__":
    main()
