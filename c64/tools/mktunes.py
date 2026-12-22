#!/usr/bin/env python3
"""mktunes.py STUKALIED.TXT GERMANY.MID ICHHATT.MID OUT.s DIR - the three
tunes for game/music.s; their notes for tools/tunecheck.py go to DIR.

A tune is three streams of events, one byte each: the note's index in the
stream's own list (0-14) in the high nibble, the length's index in the tune's
list in the low one; $FF: from the beginning. The unit of time is 1/8 beat. A
note in the list: semitones above C-1, and in bits 6-7 an arpeggio (0: none, 1-3:
every other two frames 3, 4 or 5 semitones higher); $FF = a rest.

  Stuka-Lied: the melody of data/stukalied64.txt; bass and chords in turn
  Haydn's hymn: the trumpet, the highest horn and the tuba of GERMANY.MID
  Ich hatt' einen Kameraden: the melody of ichhatt.mid and the chords of
      the PC's tools/mid2synthwave.py"""
import struct
import sys

NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
UNIT = 8                        # per beat
REST = 0xFF
LOWEST = 24                     # MIDI's C-1


def midi(path):
    """{channel: [(start, end, note)]} in beats"""
    d = open(path, "rb").read()
    div, p, tracks = struct.unpack(">H", d[12:14])[0], 14, {}
    while p + 8 <= len(d):
        n = struct.unpack(">I", d[p + 4:p + 8])[0]
        t, p = d[p + 8:p + 8 + n], p + 8 + n
        i = now = st = 0
        on = {}

        def var(i):
            v = 0
            while True:
                v, i = v << 7 | t[i] & 127, i + 1
                if t[i - 1] < 128:
                    return v, i
        while i < len(t):
            dt, i = var(i)
            now += dt
            if t[i] >= 128:
                st, i = t[i], i + 1
            if st == 0xFF:
                n, i = var(i + 1)
                i += n
            elif st in (0xF0, 0xF7):
                n, i = var(i)
                i += n
            elif st >> 4 in (12, 13):
                i += 1
            else:
                a, b, i = t[i], t[i + 1], i + 2
                key = (st & 15, a)
                if st >> 4 in (8, 9) and key in on:
                    tracks.setdefault(st & 15, []).append((on.pop(key) / div, now / div, a))
                if st >> 4 == 9 and b:
                    on[key] = now
    return {c: sorted(v) for c, v in tracks.items()}


def one_voice(notes, grid, beats, shift=0, start=0.0, top=True):
    """[(note or REST, length in units)]: on a grid, one at a time"""
    at = {}
    for s, e, n in notes:
        k = round((s - start) * grid)
        if 0 <= k < beats * grid and (k not in at or (n > at[k][0]) == top):
            at[k] = (n, max(1, round((e - s) * grid)))
    out, ks = [], sorted(at)
    if ks[0]:
        out.append((REST, ks[0] * UNIT // grid))
    for k, nxt in zip(ks, ks[1:] + [beats * grid]):
        n, held = at[k]
        held = nxt - k if nxt - k - held <= grid // 2 else held      # a breath is no rest
        held = min(held, nxt - k)
        out.append((n + shift - LOWEST, held * UNIT // grid))
        if held < nxt - k:
            out.append((REST, (nxt - k - held) * UNIT // grid))
    return out


def chord(name):
    """the bass and the third with the rest of the triad on top"""
    minor = name.endswith("m")
    r = NAMES.index(name.rstrip("m"))
    return r, r + (3 if minor else 4), 2 if minor else 1


def accompany(chords, half):
    """the bass on 1, the chord on 2 (each half of a bar: one chord)"""
    bass, stab, last = [], [(REST, half // 2)], None
    for name in chords:
        r, third, arp = chord(name)
        low = r + 12 if r >= 4 else r + 24          # E-1 to D#2 (counted from C-1)
        if name == last:                            # the same again: its fifth
            low = low - 5 if low - 5 >= 4 else low + 7
            last = None
        else:
            last = name
        bass.append((low - 0, half))
        up = third + (24 if third >= 6 else 36)     # around C-3 and higher
        stab.append((up | arp << 6, half))
    stab[-1] = (stab[-1][0], half // 2)
    return stab, bass


def stukalied(path):
    lead, chords = [], []
    for line in open(path):
        if line.startswith("#") or not line.strip():
            continue
        tune, harmony = line.split("|")
        assert len(tune.split()) == 8 and len(harmony.split()) == 2, line
        for t in tune.split():
            if t == ".":
                lead[-1][1] += UNIT // 2
            else:
                n = REST if t == "-" else NAMES.index(t[:-1]) + 12 * int(t[-1])      # an octave higher
                lead.append([n, UNIT // 2])
        chords += harmony.split()
    stab, bass = accompany(chords, 2 * UNIT)
    return [[tuple(e) for e in lead], stab, bass]


def kameraden(path):
    chords = ["G", "D", "G", "D", "G", "D", "G", "D", "G", "Em", "C", "G", "Am", "D", "D", "Am",
              "G", "D", "G", "D", "G", "D", "G", "G"]       # tools/mid2synthwave.py, from beat 1
    notes = midi(path)[0]
    beats = 48
    lead = one_voice(notes, 2, beats)
    third, bass = [(REST, UNIT)], [(REST, UNIT)]
    for k, name in enumerate(chords):
        r, t, arp = chord(name)
        n = 2 * UNIT if k < len(chords) - 1 else UNIT
        third.append((t + (24 if t >= 6 else 36) | arp << 6, n))
        bass.append((r + 12 if r >= 4 else r + 24, n))
    return [lead, third, bass]


def hymn(path):
    ch = midi(path)
    beats = 67
    return [one_voice(ch[0], 4, beats), one_voice(ch[1], 4, beats), one_voice(ch[3], 4, beats, 12, top=False)]


#       beats a minute, drums, per voice: waveform, AD, SR, pulse width, its speed, when to
#       let go (0: 1 unit before the next note, 1: after half the length)
TUNES = [
    ("stuka", stukalied, 120.2, 1, ((0x41, 0x19, 0xB7, 0x05, 0x14, 0), (0x41, 0x07, 0x40, 0x08, 0x00, 1), (0x41, 0x09, 0x85, 0x03, 0x08, 1))),
    ("hymn", hymn, 75.9, 0, ((0x41, 0x3A, 0xBA, 0x06, 0x0A, 0), (0x41, 0x4A, 0x89, 0x04, 0x07, 0), (0x41, 0x3A, 0x99, 0x03, 0x05, 0))),
    ("kamerad", kameraden, 100, 0, ((0x11, 0x3A, 0xCA, 0x08, 0x00, 0), (0x41, 0x6A, 0x5A, 0x02, 0x05, 0), (0x11, 0x3A, 0xAA, 0x08, 0x00, 0))),
]


def main():
    out = ["; made by tools/mktunes.py, do not edit", "        .export tunes", '.segment "MENU2"', "tunes:"]
    data, total = [], 0
    for (name, make, bpm, drums, sound), path in zip(TUNES, sys.argv[1:4]):
        voices = make(path)
        size = [sum(n for _, n in v) for v in voices]
        assert len(set(size)) == 1, (name, size)
        lengths = sorted({n for v in voices for _, n in v})
        assert len(lengths) <= 16, (name, lengths)
        out.append("        .word %s" % name)
        head = ["%s:  .byte %d, %d" % (name, round(256 * bpm * UNIT / 60 / 50.125), drums),
                "        .word %s_len" % name]
        body = ["%s_len: .byte %s" % (name, ", ".join(map(str, lengths)))]
        here = 4 + len(lengths)
        for k, v in enumerate(voices):
            notes = sorted({n for n, _ in v})
            assert len(notes) <= 15, (name, k, len(notes))
            assert all(n == REST or 0 <= (n & 63) < 60 for n in notes), (name, k, notes)
            ev = [notes.index(n) << 4 | lengths.index(d) for n, d in v] + [0xFF]
            head.append("        .word %s_%d, %s_%dn" % (name, k, name, k))
            body.append("%s_%dn: .byte %s" % (name, k, ", ".join("$%02X" % n for n in notes)))
            for i in range(0, len(ev), 20):
                body.append(("%s_%d:  " % (name, k) if not i else "        ") + ".byte " + ", ".join("$%02X" % b for b in ev[i:i + 20]))
            here += 4 + len(notes) + len(ev)
        for field in range(6):
            head.append("        .byte " + ", ".join("$%02X" % s[field] for s in sound))
        here += 18
        total += here
        data += head + body
        print("%s: %.1f s, %s events, %d bytes" % (name, size[0] / UNIT * 60 / bpm, [len(v) for v in voices], here))
        with open("%s/tune-%s.txt" % (sys.argv[5], name), "w") as f:     # for tools/tunecheck.py
            for v in voices:
                f.write(" ".join("%d:%d" % e for e in v) + "\n")
    open(sys.argv[4], "w").write("\n".join(out + data) + "\n")
    print("tunes: %d bytes" % total)


main()
