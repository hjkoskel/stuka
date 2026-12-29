#!/usr/bin/env python3
"""pack.py ADDRESS LIMIT IN OUT - pack a data file for the game disk. From
melee64's tools/pack.py: the same format and optimal parse.

The packed file is loaded so that it is unpacked in place, upward:

    L:        ADDRESS, where the data goes
    L + 2:    the packed data
    END - 2:  L (END is what the KERNAL's LOAD returns)

END is the lowest address, but not below the end of the data, at which the
writing never overtakes the reading; it must not be above LIMIT. The file
begins with L, as every program file does. game/disk.s unpacks it.

Format: a stream of items. Bits come MSB first from bit bytes interleaved
with the stream's whole bytes (a bit byte is read when the previous one is
used up). gamma(n), n >= 1: as many 0 bits as n has bits after its leading
1, then n's bits from the leading 1 down.

    0, gamma(L), L bytes                      L literal bytes
    1, gamma(H + 1), byte lo, gamma(N - 1)    copy N >= 2 bytes from
                                              H * 256 + lo + 1 bytes back
    1, gamma(256)                             the end

The result is decoded again here and must equal the input.
"""
import sys

MAX_LIT = 256               # longest literal run tried by the parse
MAX_CAND = 48               # earlier matches tried per position
MAX_LEN = 4096


def gbits(n):
    return 2 * n.bit_length() - 1


class Writer:
    def __init__(self):
        self.out = bytearray()
        self.bitpos = None      # index of the current bit byte
        self.nbits = 8

    def bit(self, b):
        if self.nbits == 8:
            self.bitpos = len(self.out)
            self.out.append(0)
            self.nbits = 0
        if b:
            self.out[self.bitpos] |= 0x80 >> self.nbits
        self.nbits += 1

    def gamma(self, n):
        k = n.bit_length() - 1
        for _ in range(k):
            self.bit(0)
        for i in range(k, -1, -1):
            self.bit((n >> i) & 1)

    def byte(self, v):
        self.out.append(v)


def parse(data):
    """the cheapest items from each position to the end (bits)"""
    n = len(data)
    INF = float("inf")
    cost = [INF] * (n + 1)
    step = [None] * (n + 1)
    cost[n] = 1 + gbits(256)                    # the end marker
    # earlier positions of each 2-byte prefix, nearest last
    chains = {}
    prev = [[] for _ in range(n)]
    for i in range(n - 1):
        k = data[i] | data[i + 1] << 8
        lst = chains.setdefault(k, [])
        prev[i] = lst[-MAX_CAND:][::-1]
        lst.append(i)
    for i in range(n - 1, -1, -1):
        # literal runs
        best, how = INF, None
        top = min(MAX_LIT, n - i)
        for L in range(1, top + 1):
            c = 1 + gbits(L) + 8 * L + cost[i + L]
            if c < best:
                best, how = c, ("L", L)
        # matches: per length, the cheapest offset that reaches it
        if i < n - 1:
            hc = {}                             # max length -> least offset cost
            for j in prev[i]:
                # length of the match at j (binary search on slices)
                lo, hi = 2, min(MAX_LEN, n - i)
                while lo < hi:
                    m = (lo + hi + 1) // 2
                    if data[j:j + m] == data[i:i + m]:
                        lo = m
                    else:
                        hi = m - 1
                if data[j:j + lo] != data[i:i + lo]:
                    continue
                off = i - j
                c = gbits(((off - 1) >> 8) + 1) + 8
                if lo not in hc or c < hc[lo][0]:
                    hc[lo] = (c, off)
            if hc:
                # sweep lengths from the longest down: the cheapest offset
                # among those reaching at least this length
                lens = sorted(hc, reverse=True)
                cur = None
                k = 0
                for length in range(lens[0], 1, -1):
                    while k < len(lens) and lens[k] >= length:
                        if cur is None or hc[lens[k]][0] < cur[0]:
                            cur = hc[lens[k]]
                        k += 1
                    c = 1 + cur[0] + gbits(length - 1) + cost[i + length]
                    if c < best:
                        best, how = c, ("M", length, cur[1])
        cost[i], step[i] = best, how
    return step


def encode(data, step):
    w = Writer()
    i = 0
    while i < len(data):
        s = step[i]
        if s[0] == "L":
            w.bit(0)
            w.gamma(s[1])
            for b in data[i:i + s[1]]:
                w.byte(b)
            i += s[1]
        else:
            length, off = s[1], s[2]
            w.bit(1)
            w.gamma(((off - 1) >> 8) + 1)
            w.byte((off - 1) & 255)
            w.gamma(length - 1)
            i += length
    w.bit(1)
    w.gamma(256)
    return bytes(w.out)


def decode(packed, out_start, in_start):
    """the unpacker in Python, checking in-place safety: returns the data"""
    out = bytearray()
    pos = [0]
    bitbuf = [0x80]

    def getbyte():
        b = packed[pos[0]]
        pos[0] += 1
        return b

    def getbit():
        bitbuf[0] = (bitbuf[0] << 1) & 0x1FF
        c = bitbuf[0] >> 8
        bitbuf[0] &= 0xFF
        if bitbuf[0] == 0:
            b = getbyte()
            c = b >> 7
            bitbuf[0] = ((b << 1) | 1) & 0xFF
        return c

    def gamma():
        k = 0
        while getbit() == 0:
            k += 1
        v = 1
        for _ in range(k):
            v = v << 1 | getbit()
        return v

    def put(b):
        # the byte goes to out_start + len(out); the next unread packed
        # byte is at in_start + pos: writing must stay below it
        if out_start + len(out) >= in_start + pos[0]:
            raise OverflowError("in-place unpacking overtakes the packed data")
        out.append(b)

    while True:
        if getbit() == 0:
            for _ in range(gamma()):
                put(getbyte())
        else:
            h = gamma()
            if h == 256:
                return bytes(out)
            off = (h - 1) * 256 + getbyte() + 1
            n = gamma() + 1
            for _ in range(n):
                put(out[len(out) - off])


def main():
    addr, limit = int(sys.argv[1], 0), int(sys.argv[2], 0)
    data = open(sys.argv[3], "rb").read()
    packed = encode(data, parse(data))
    for end in range(addr + len(data), limit + 1):
        start = end - 4 - len(packed)
        try:
            # the last 2 bytes are read before anything is unpacked
            if decode(packed, addr, start + 2) != data:
                sys.exit("pack.py: %s: wrong result" % sys.argv[3])
            break
        except OverflowError:
            continue
    else:
        sys.exit("pack.py: %s does not fit below $%04X" % (sys.argv[3], limit))
    word = lambda v: bytes([v & 255, v >> 8])  # noqa: E731
    open(sys.argv[4], "wb").write(word(start) + word(addr) + packed + word(start))


if __name__ == "__main__":
    main()
