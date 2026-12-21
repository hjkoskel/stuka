#!/usr/bin/env python3
# Stuka - a side-view dive bomber game.
# Copyright (C) 2026  Stuka authors
# Licensed under the GNU GPL version 3 or later; see COPYING.
"""Render a one-voice MIDI melody as a synthwave track (for "Ich hatt'
einen Kameraden", the music after the pilot is killed).

    python3 tools/mid2synthwave.py ichhatt.mid data/music/kamerad.ogg

The track follows the MIDI file: its melody with its note lengths, its
tempo and its form (one verse, here a one-beat pick-up and twelve bars
of 4/4, looping straight back to the pick-up). The synthwave
accompaniment (chords, bass, arpeggio, drums) is written here for that
tune, in G major. Pure numpy, additive (alias-free) synthesis,
a convolution reverb and ping-pong delays. The track loops seamlessly:
the reverb and delay tails wrap around to its start. Needs numpy and
ffmpeg."""

import subprocess
import sys

import numpy as np

SR = 44100
BPM = 120.0               # replaced by the MIDI file's tempo
BEAT = 60.0 / BPM
TOTAL_BEATS = 48           # the verse: pick-up and twelve bars, minus the
                           # last bar's final beat, where the pick-up comes

# half-bar chords of the tune, in melody beats (bars start at 1 + 4k)
VERSE_CHORDS = [(1, 'G'), (3, 'D'), (5, 'G'), (7, 'D'), (9, 'G'), (11, 'D'), (13, 'G'), (15, 'D'),
                (17, 'G'), (19, 'Em'), (21, 'C'), (23, 'G'), (25, 'Am'), (27, 'D'), (29, 'D'), (31, 'Am'),
                (33, 'G'), (35, 'D'), (37, 'G'), (39, 'D'), (41, 'G'), (43, 'D'), (45, 'G'), (47, 'G')]
# pad voicings (MIDI notes) and bass roots
VOICING = {'G': (55, 59, 62, 69), 'Em': (52, 55, 59, 66), 'C': (52, 55, 60, 62),
           'D': (54, 57, 62, 64), 'Am': (52, 57, 60, 64)}
ROOT = {'G': 43, 'Em': 40, 'C': 36, 'D': 38, 'Am': 45}


def vlq(d, i):
    v = 0
    while True:
        b = d[i]
        i += 1
        v = (v << 7) | (b & 127)
        if b < 128:
            return v, i


def read_midi(path):
    """notes as (start beat, length in beats, MIDI note), and the tempo
    in beats per minute"""
    d = open(path, 'rb').read()
    if d[:4] != b'MThd':
        sys.exit('not a MIDI file: ' + path)
    ppq = int.from_bytes(d[12:14], 'big')
    i, notes, tempo = 14, [], 500000
    while i + 8 <= len(d):
        ln = int.from_bytes(d[i + 4:i + 8], 'big')
        t = d[i + 8:i + 8 + ln]
        i += 8 + ln
        j = tick = st = 0
        on = {}
        while j < len(t):
            dt, j = vlq(t, j)
            tick += dt
            b = t[j]
            if b == 0xff:
                l, k = vlq(t, j + 2)
                if t[j + 1] == 0x51 and l == 3:
                    tempo = int.from_bytes(t[k:k + 3], 'big')
                j = k + l
                continue
            if b in (0xf0, 0xf7):
                l, k = vlq(t, j + 1)
                j = k + l
                continue
            if b >= 0x80:
                st = b
                j += 1
            hi = st & 0xf0
            if hi in (0x80, 0x90):
                n, v = t[j], t[j + 1]
                j += 2
                if hi == 0x90 and v > 0:
                    on[n] = tick
                elif n in on:
                    s = on.pop(n)
                    notes.append((s / ppq, (tick - s) / ppq, n))
            elif hi in (0xc0, 0xd0):
                j += 1
            else:
                j += 2
    return sorted(notes), 60000000.0 / tempo


def hz(n):
    return 440.0 * 2.0 ** ((n - 69) / 12.0)


def env(n, a, r, hold):
    """attack a s, sustain until hold s, release r s; n samples"""
    t = np.arange(n) / SR
    e = np.minimum(1.0, t / max(a, 1e-4))
    rel = np.clip(1.0 - (t - hold) / max(r, 1e-4), 0.0, 1.0)
    return e * np.where(t > hold, rel, 1.0)


def saw(freq, n, cut, decay=0.0, vib=0.0, odd=False, phase=0.0):
    """band-limited saw (or square with odd=True); harmonics above cut
    are left out, and with decay each harmonic k dies at exp(-decay*k*t),
    a closing filter"""
    t = np.arange(n) / SR
    f = np.full(n, freq)
    if vib:
        f = f * (1.0 + vib * np.clip(t - 0.25, 0, 0.4) / 0.4 * np.sin(2 * np.pi * 5.2 * t))
    ph = 2 * np.pi * np.cumsum(f) / SR + phase
    out = np.zeros(n)
    k = 1
    while k * freq < min(cut, 16000.0):
        if not odd or k % 2:
            a = 1.0 / k
            if decay:
                a = a * np.exp(-decay * k * t)
            out += a * np.sin(k * ph)
        k += 1
    return out


def add(buf, start, sig, pan=0.0):
    s = int(start * SR)
    if s < 0:
        sig = sig[-s:]
        s = 0
    e = min(len(buf), s + len(sig))
    if e <= s:
        return
    gl, gr = np.cos((pan + 1) * np.pi / 4), np.sin((pan + 1) * np.pi / 4)
    buf[s:e, 0] += sig[:e - s] * gl * 1.414
    buf[s:e, 1] += sig[:e - s] * gr * 1.414


def chord_at(beat):
    """the chord sounding at a beat of the verse (the pick-up, beat 0,
    sounds over the last bar's G)"""
    cur = VERSE_CHORDS[-1][1]
    for st, c in VERSE_CHORDS:
        if beat % TOTAL_BEATS >= st:
            cur = c
    return cur


def bar_beat(beat):
    """0..3: where a beat falls in its bar (bars start at beat 1)"""
    return int(beat - 1) % 4


def render(melody):
    tail = 4.0
    n = int((TOTAL_BEATS * BEAT + tail) * SR)
    dry, wet, dly = (np.zeros((n, 2)) for _ in range(3))   # dry, to reverb, to delay
    rng = np.random.default_rng(1941)

    def at(beat):
        return int(beat * BEAT * SR)

    # kick on the first and third beat of every bar; everything but the
    # drums ducks after it
    kicks = [b for b in range(TOTAL_BEATS) if bar_beat(b) in (0, 2)]
    duck = np.ones(n)
    for kb in kicks:
        s = at(kb)
        m = min(n - s, int(0.3 * SR))
        t = np.arange(m) / SR
        duck[s:s + m] = np.minimum(duck[s:s + m], 1.0 - 0.5 * np.exp(-t / 0.09))
    pads = np.zeros((n, 2))
    bass = np.zeros((n, 2))

    # pads: one chord per change, three detuned saws per note
    b = 0
    while b < TOTAL_BEATS:
        c = chord_at(b)
        e = b + 1
        while e < TOTAL_BEATS and chord_at(e) == c:
            e += 1
        dur = (e - b) * BEAT
        m = int((dur + 0.7) * SR)
        for note in VOICING[c]:
            for dt, pan in ((-9, -0.6), (0, 0.0), (9, 0.6)):
                sig = saw(hz(note) * 2 ** (dt / 1200.0), m, 1700.0, phase=rng.uniform(0, 6.28))
                sig *= env(m, 0.12, 0.6, dur) * 0.028
                add(pads, b * BEAT, sig, pan)
        b = e

    # bass: eighth notes on the root, a plucked saw and a sub sine
    for e8 in range(TOTAL_BEATS * 2):
        beat = e8 / 2.0
        r = ROOT[chord_at(beat)]
        m = int(BEAT / 2 * SR)
        sig = saw(hz(r), m, 2500.0, decay=9.0) * 0.20
        sig += np.sin(2 * np.pi * hz(r) * np.arange(m) / SR) * 0.16
        sig *= env(m, 0.004, 0.04, BEAT / 2 - 0.045)
        add(bass, beat * BEAT, sig)
    dry += (pads + bass) * duck[:, None]
    wet += pads * duck[:, None] * 0.5

    # arpeggio: eighths up and down the chord, an octave up, pinging
    pat = (0, 1, 2, 3, 2, 1, 2, 3)
    for e8 in range(TOTAL_BEATS * 2):
        beat = e8 / 2.0
        v = VOICING[chord_at(beat)]
        note = v[pat[e8 % 8]] + 12
        m = int(BEAT / 2 * SR * 1.4)
        sig = saw(hz(note), m, 5000.0, decay=4.0, odd=True) * env(m, 0.002, 0.08, BEAT / 2) * 0.04
        add(dry, beat * BEAT, sig * duck[at(beat)], 0.25)
        add(dly, beat * BEAT, sig * 0.7, 0.25)

    # lead: the tune as the MIDI file plays it, note for note and length
    # for length
    for st, l, note in melody:
        hold = l * BEAT
        m = int((hold + 0.4) * SR)
        sig = np.zeros(m)
        for dt in (-7, 7):
            sig += saw(hz(note) * 2 ** (dt / 1200.0), m, 3200.0, vib=0.005)
        sig *= env(m, 0.015, 0.25, hold) * 0.055
        add(dry, st * BEAT, sig, -0.1)
        add(wet, st * BEAT, sig * 0.6)
        add(dly, st * BEAT, sig * 0.4)

    # drums: kick, gated-reverb snare on two and four, eighth hi-hats
    for kb in kicks:
        m = int(0.4 * SR)
        t = np.arange(m) / SR
        f = 45.0 + 110.0 * np.exp(-t / 0.03)
        sig = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.15) * 0.55
        add(dry, kb * BEAT, sig)
    for b in range(TOTAL_BEATS):
        if bar_beat(b) in (1, 3):
            m = int(0.3 * SR)
            t = np.arange(m) / SR
            nz = rng.standard_normal(m)
            nz = nz - np.convolve(nz, np.ones(4) / 4, 'same')
            sig = (nz * 0.20 * np.exp(-t / 0.08) + np.sin(2 * np.pi * 185 * t) * 0.18 * np.exp(-t / 0.045))
            add(dry, b * BEAT, sig)
            add(wet, b * BEAT, sig * 2.2)          # the big gated room
        for h in (0.0, 0.5):
            m = int(0.05 * SR)
            t = np.arange(m) / SR
            nz = np.diff(rng.standard_normal(m + 1))
            acc = 0.035 if h else 0.025
            add(dry, (b + h) * BEAT, nz * acc * np.exp(-t / 0.015), 0.3 if h else -0.3)
    # a crash where the verse begins (bar 1), heard again on every loop
    m = int(2.5 * SR)
    t = np.arange(m) / SR
    nz = np.diff(rng.standard_normal(m + 1)) * np.exp(-t / 0.8) * 0.04
    add(dry, 1 * BEAT, nz, 0.2)
    add(wet, 1 * BEAT, nz)

    # ping-pong delay, dotted eighth
    d = int(BEAT * 0.75 * SR)
    for i in range(1, 5):
        g = 0.5 ** i
        ch = i % 2
        dry[d * i:, ch] += dly[:n - d * i, 0] * g + dly[:n - d * i, 1] * g
    # reverb: convolution with a decaying, darkening stereo noise tail
    ir_n = int(2.4 * SR)
    t = np.arange(ir_n) / SR
    out = dry.copy()
    for ch in range(2):
        ir = rng.standard_normal(ir_n) * np.exp(-t / 0.6)
        spec = np.fft.rfft(ir)
        spec *= 1.0 / (1.0 + (np.fft.rfftfreq(ir_n, 1 / SR) / 3500.0) ** 2)
        ir = np.fft.irfft(spec, ir_n)
        ir /= np.sqrt(np.sum(ir ** 2))
        size = 1 << int(np.ceil(np.log2(n + ir_n)))
        rv = np.fft.irfft(np.fft.rfft(wet[:, ch], size) * np.fft.rfft(ir, size), size)[:n]
        out[:, ch] += rv * 0.35

    # loop: fold the tail back onto the start
    L = int(TOTAL_BEATS * BEAT * SR)
    out[:n - L] += out[L:]
    out = out[:L]
    out = np.tanh(out * 1.1)
    out *= 0.52 / np.max(np.abs(out))     # about as loud as the other tracks
    return out


def main():
    if len(sys.argv) != 3:
        sys.exit('usage: mid2synthwave.py tune.mid out.ogg')
    global BPM, BEAT
    melody, BPM = read_midi(sys.argv[1])
    BEAT = 60.0 / BPM
    if not melody:
        sys.exit('no notes in ' + sys.argv[1])
    pcm = (render(melody) * 32767).astype('<i2')
    p = subprocess.run(['ffmpeg', '-v', 'fatal', '-y', '-f', 's16le', '-ar', str(SR), '-ac', '2', '-i', '-',
                        '-c:a', 'libvorbis', '-q:a', '5', sys.argv[2]], input=pcm.tobytes())
    if p.returncode:
        sys.exit('ffmpeg failed')
    print('%s: %.1f s at %.0f bpm' % (sys.argv[2], len(pcm) / SR, BPM))


if __name__ == '__main__':
    main()
