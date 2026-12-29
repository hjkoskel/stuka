#!/usr/bin/env python3
"""vicedrive.py - drives the game in VICE from outside, over the binary
monitor. The game holds no test code; it only has labels.

  vicedrive.py [--input FILE] [--ticks N] [--every N] [--screen FILE]
               [--shot FILE.png] [--profile] [--disk] IMAGE LABELS SIMSTATE

Stops at tick_input_done once per tick, writes the recorded input
(format: host/hw_host.c) and lets the C64 run on. VICE is paused while
stopped, so the C64's own timing does not change. --every N prints
"tick checksum" as stuka64_host does. --profile runs it as a player would see
it (a late tick leaves some drawing out, so do not compare screens) and prints how many cycles
each tick took from its input to hw_wait_tick.
"""
import argparse
import os
import re
import socket
import struct
import subprocess
import sys
import time
import zlib

LINE, FRAME = 63, 63 * 312
PIC_X = 140         # measured: 4 more than the offset in the reply


class Vice:
    """VICE's binary monitor (manual: "Binary monitor")."""

    def __init__(self, image, extra=(), warp=True, machine="-pal"):
        with socket.socket() as s:          # a free port
            s.bind(("127.0.0.1", 0))
            port = s.getsockname()[1]
        cmd = ["x64sc", "-default", machine, "-silent", "-sound" if "-sounddev" in extra else "+sound", "-minimized",
               "-autostartprgmode", "1", "-binarymonitor",
               "-binarymonitoraddress", "ip4://127.0.0.1:%d" % port]
        cmd += (["-warp"] if warp else []) + list(extra) + ["-autostart", image]
        self.proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        self.reqid, self.pc = 0, 0
        for _ in range(100):
            try:
                self.sock = socket.create_connection(("127.0.0.1", port), timeout=1)
                break
            except OSError:
                if self.proc.poll() is not None:
                    sys.exit("vicedrive: x64sc did not start")
                time.sleep(0.1)
        else:
            self.proc.kill()
            sys.exit("vicedrive: no binary monitor")
        self.sock.settimeout(120)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self.buf = b""
        self.regnames = {}
        body = self.request(0x83, b"\0")
        n, p = struct.unpack_from("<H", body)[0], 2
        for _ in range(n):
            size, rid, _bits, ln = body[p], body[p + 1], body[p + 2], body[p + 3]
            self.regnames[rid] = body[p + 4:p + 4 + ln].decode()
            p += size + 1

    def _read(self, n):
        while len(self.buf) < n:
            part = self.sock.recv(65536)
            if not part:
                raise EOFError("VICE closed the monitor")
            self.buf += part
        out, self.buf = self.buf[:n], self.buf[n:]
        return out

    def _response(self):
        _stx, _api, length, rtype, err, rid = struct.unpack("<BBIBBI", self._read(12))
        body = self._read(length)
        if rtype == 0x62:                   # stopped
            self.pc = struct.unpack("<H", body[:2])[0]
        return rtype, err, rid, body

    def request(self, cmd, body=b""):
        self.reqid += 1
        self.sock.sendall(struct.pack("<BBIIB", 2, 2, len(body), self.reqid, cmd) + body)
        while True:
            rtype, err, rid, data = self._response()
            if rid == self.reqid:
                if err:
                    raise RuntimeError("monitor command $%02x: error $%02x" % (cmd, err))
                return data

    def read(self, addr, size):
        return self.request(0x01, struct.pack("<BHHBH", 0, addr, addr + size - 1, 0, 0))[2:]

    def write(self, addr, data, bank=0):
        for at in range(0, len(data), 1024):
            part = data[at:at + 1024]
            self.request(0x02, struct.pack("<BHHBH", 0, addr + at, addr + at + len(part) - 1, 0, bank) + part)

    def bank(self, name):
        """The number of a memory bank: "ram", "io", ..."""
        body, p = self.request(0x82), 2
        for _ in range(struct.unpack_from("<H", body)[0]):
            if body[p + 4:p + 4 + body[p + 3]] == name.encode():
                return struct.unpack_from("<H", body, p + 1)[0]
            p += body[p] + 1
        raise KeyError(name)

    def jump(self, addr):
        rid = next(k for k, v in self.regnames.items() if v == "PC")
        self.request(0x31 + 1, struct.pack("<BHBBH", 0, 1, 3, rid, addr))

    def set_a(self, value):
        rid = next(k for k, v in self.regnames.items() if v == "A")
        self.request(0x31 + 1, struct.pack("<BHBBH", 0, 1, 3, rid, value))

    def breakpoint(self, addr):
        self.request(0x12, struct.pack("<HHBBBB", addr, addr, 1, 1, 4, 0))

    def registers(self):
        body = self.request(0x31, b"\0")
        out, p = {}, 2
        for _ in range(struct.unpack_from("<H", body)[0]):
            out[self.regnames[body[p + 1]]] = struct.unpack_from("<H", body, p + 2)[0]
            p += body[p] + 1
        return out

    def run(self):
        """Continue to the next breakpoint; returns its address."""
        self.request(0xAA)
        while self._response()[0] != 0x62:
            pass
        return self.pc

    def picture(self):
        """The whole frame as colour numbers: row = raster line, the
        display window's column 0 at x = PIC_X. """
        import numpy as np
        body = self.request(0x84, b"\1\0")
        dw, dh, x, y, w, h = struct.unpack_from("<HHHHHH", body, 4)
        assert (x, y) == (136, 51)
        return np.roll(np.frombuffer(body[-dw * dh:], np.uint8).reshape(dh, dw), 1, 0)  # row 0 = line 1

    def screenshot(self, path):
        from PIL import Image
        import numpy as np
        pal = self.request(0x91, b"\1")
        rgb = np.array([list(pal[2 + i * 4 + 1:2 + i * 4 + 4]) for i in range(16)], np.uint8)
        Image.fromarray(rgb[self.picture()[16:288, PIC_X - 32:PIC_X + 352] & 15]).save(path)

    def colour_ram(self):
        """Colour RAM through the I/O bank of the monitor."""
        return self.request(0x01, struct.pack("<BHHBH", 0, 0xD800, 0xDBE7, 0, self.bank("io")))[2:]

    def load_mission(self, labels, image, mission, plane=None):
        """Call it first: puts the files in place, as the menu and
        flow_load() (game/disk.s) would, and goes on where they end."""
        data = open(mission, "rb").read()
        plane = data[63] if plane is None else plane
        craft = open(os.path.join(os.path.dirname(image), "aircraft", "%02d.bin" % plane), "rb").read()
        start = open(image + ".start", "rb").read()
        for stop in ("_flow_menu", "_flow_load"):
            self.breakpoint(labels[stop])
            if self.run() != labels[stop]:
                sys.exit("vicedrive: the game did not start, but stopped at $%04x" % self.pc)
            if stop == "_flow_load":
                ram = self.bank("ram")
                self.write(0xE000, start, ram)
                self.write(0xD000, craft[:4096], ram)
                self.write(labels["_fd"], craft[4096:])
                self.write(labels["_aircraft_at_hand"], bytes([plane]))
                self.write(0xA000, data, ram)
                kind = data[110]            # MF_FSET: the enemies' pictures
                if kind:
                    waits = open(os.path.join(os.path.dirname(image), "disk", "s%d" % (kind & 15)), "rb").read()[2:]
                    self.write(0xC400, waits)
                    self.write(labels["ptr1"], struct.pack("<H", 0xC400 + len(waits)))
            self.jump(labels["flow_split" if stop == "_flow_load" and kind else "flow_ready"])

    def enemies(self, image, mission):
        """Are their pictures there? None, or what is wrong."""
        kind = open(mission, "rb").read()[110]
        if not kind:
            return None
        files, size = (("f", 1024) if kind & 0x80 else ("e", 2048))
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        from fighters64 import SETS
        want = b"".join(open(os.path.join(os.path.dirname(image), "fighters", "%s%02d.bin" % (files, t)), "rb").read()
                        for t in SETS[(kind & 15) - 1][1])
        there = b"".join(self.request(1, struct.pack("<BHHBH", 0, 0xE000 + i, 0xE3FF + i, 0, self.bank("ram")))[2:]
                         for i in range(0, len(want), 1024))
        return None if there == want else "the enemies' pictures are not as in the files"

    def quit(self):
        try:
            self.request(0xBB)
        except (OSError, EOFError):
            pass
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()                # our own x64sc


def load_labels(path):
    return {m[2]: int(m[1], 16) for m in re.finditer(r"^al ([0-9A-F]+) \.(\S+)", open(path).read(), re.M)}


def load_simstate(path):
    sizes = {"u8": 1, "s8": 1, "u16": 2, "s16": 2, "u32": 4, "s32": 4}
    return [(m[2], sizes[m[1]] * int(m[3])) for m in
            re.finditer(r"^SIM_VAR\((\w+), (\w+), (\d+)\)", open(path).read(), re.M)]


def load_recording(path):
    rec = {}
    for line in open(path) if path else ():
        f = line.split()
        if f and f[0][0] not in "#!":
            rec[int(f[0])] = tuple(int(v, 16) for v in f[1:4])
    return rec


class Player:
    """Writes a recording's input, and its pokes, at tick_input_done."""

    def __init__(self, vice, labels, simstate, path, real_time=False):
        # late ticks save work that only shows: not when the result is compared
        self.steady = () if real_time else (("_in_late", 0),)
        self.vice, self.lab, self.rec = vice, labels, load_recording(path)
        self.elements = {m[2]: int(m[1]) // 8 for m in re.finditer(
            r"^SIM_VAR\([us](\d+), (\w+),", open(simstate).read(), re.M)}
        self.pokes, self.held = {}, (0, 0)
        for line in open(path) if path else ():
            f = line.split()
            if f and f[0] == "!":
                self.pokes.setdefault(int(f[1]), []).append((f[2], int(f[3])))

    def feed(self, tick):
        presses = 0
        if tick in self.rec:
            bits, presses, keys = self.rec[tick]
            self.held = (bits, keys)
        for name, v in (("_in_bits", self.held[0]), ("_in_presses", presses), ("_in_keys", self.held[1])) + self.steady:
            self.vice.write(self.lab[name], bytes([v]))
        for name, v in self.pokes.get(tick, ()):
            name, _, k = name.partition("+")            # an array's element: name+3
            size = self.elements[name]
            self.vice.write(self.lab["_" + name] + int(k or 0) * size, (v & (256 ** size - 1)).to_bytes(size, "little"))



def picture(vice):
    """The pixels of both screens, as checksum.c takes them."""
    m, out = vice.read(0xC000, 4096), []
    for s in (0, 1024):
        for i in range(24 * 40):
            c = m[s + i]
            if i >= 21 * 40:
                out.append(m[s + i:s + i + 1])
            elif i % 40 < 39:
                out.append(m[2048 + c * 8:2056 + c * 8])
    return b"".join(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--input")
    ap.add_argument("--mission", required=True)
    ap.add_argument("--plane", type=int, help="not the mission's own")
    ap.add_argument("--ticks", type=int, default=100)
    ap.add_argument("--every", type=int, default=0)
    ap.add_argument("--screen")
    ap.add_argument("--shot")
    ap.add_argument("--profile", action="store_true")
    ap.add_argument("image")
    ap.add_argument("labels")
    ap.add_argument("simstate")
    a = ap.parse_args()
    lab, sim = load_labels(a.labels), load_simstate(a.simstate)
    vice = Vice(os.path.abspath(a.image))
    try:
        vice.load_mission(lab, os.path.abspath(a.image), a.mission, a.plane)
        vice.breakpoint(lab["tick_input_done"])
        vice.breakpoint(lab["_hw_wait_tick"])
        if vice.run() != lab["_hw_wait_tick"]:
            sys.exit("vicedrive: the game did not start, but stopped at $%04x" % vice.pc)
        wrong = vice.enemies(os.path.abspath(a.image), a.mission)
        if wrong:
            sys.exit("vicedrive: " + wrong)
        player = Player(vice, lab, a.simstate, a.input, a.profile)
        costs, lags, shown, skipped = [], [], [], 0
        waits = (lab["_hw_wait_flip"], lab["flip_free"])
        early = [lab[n] for n in ("_game_world", "_hw_wait_input") if n in lab] if a.profile else []
        if a.profile:
            for w in waits + tuple(early):
                vice.breakpoint(w)

        def clock():
            r = vice.registers()
            n = vice.read(lab["frame_count"], 1)[0]
            if 252 <= r["LIN"] < 256 and vice.read(0xD019, 1)[0] & 1:
                n += 1                              # its interrupt is still to come
            return n, r["LIN"] * LINE + r["CYC"]

        def since(start, end):
            # frame_count steps in the interrupt of line 252 (irq.s)
            rel = [(p - 252 * LINE - 10) % FRAME for _f, p in (start, end)]
            return ((end[0] - start[0]) % 256) * FRAME + rel[1] - rel[0]

        late, late_was = 0, vice.read(lab["_late_ticks"], 1)[0]
        for t in range(a.ticks):
            marks = []
            for w in early:                         # the world's part, then the wait for the input
                if vice.run() != w:
                    sys.exit("vicedrive: lost the tick %d at $%04x" % (t, vice.pc))
                marks.append(clock())
            if vice.run() != lab["tick_input_done"]:
                sys.exit("vicedrive: lost the tick %d at $%04x" % (t, vice.pc))
            player.feed(t)
            if a.profile:
                start = clock()
            waited = 0
            while vice.run() in waits:              # does not count as work
                waited += (-1 if vice.pc == waits[0] else 1) * clock()[1]
            waited %= FRAME
            over = vice.pc == lab["_flow_menu"]     # the player left the mission
            if vice.pc != lab["_hw_wait_tick"] and not over:
                sys.exit("vicedrive: lost the tick %d at $%04x" % (t, vice.pc))
            skipped += vice.read(lab["_in_late"], 1)[0] == 2
            now = vice.read(lab["_late_ticks"], 1)[0]   # goes from 255 to 0, and hw_sync() clears it
            late, late_was = late + (now != late_was and now != 0 or (late_was == 255 and now == 0)), now
            if a.profile:
                end = clock()
                costs.append(since(start, end) - waited + (since(*marks) if marks else 0))
                if vice.read(lab["_in_late"], 1)[0] != 2:
                    # the picture shows from the end of a frame: this one's, or when it is due
                    n = (end[0] + 1) % 256 if vice.read(lab["_flip_req"], 1)[0] else end[0]
                    due = vice.read(lab["flip_due"], 1)[0]
                    if (due - n) % 256 < 128:
                        n = due
                    shown.append(n)
                    if not marks:                   # the stick as it was at the end of the last frame
                        start = start[0], 252 * LINE + 10
                    lags.append(since(start, (n, 252 * LINE + 10)))
            if a.every and ((t + 1) % a.every == 0 or over):
                data = b"".join(vice.read(lab["_" + n], size) for n, size in sim)
                print("%d %08x %08x" % (t + 1, zlib.crc32(data), zlib.crc32(picture(vice))))
            if over:
                break
        if a.profile:
            print("cycles per tick: average %d, worst %d (%.0f%% of 39312), late ticks %d, pictures left out %d, lost frames %d" % (
                sum(costs) / len(costs), max(costs), max(costs) / 393.12,
                late, skipped, vice.read(lab["_lost_frames"], 1)[0]))
            print("from the stick to the picture: average %.1f ms, longest %.1f; not on the screen for 2 frames: %d of %d pictures" % (
                sum(lags) / len(lags) / 985.248, max(lags) / 985.248,
                sum((b - a) % 256 != 2 for a, b in zip(shown, shown[1:])), len(shown)))
            worst = sorted(range(len(costs)), key=lambda i: -costs[i])[:10]
            print("the most expensive ticks: " + ", ".join("%d: %d" % (i + 1, costs[i]) for i in sorted(worst)))
        if a.screen:
            open(a.screen, "wb").write(vice.read(0xC000, 4096) + vice.read(0xA000, 8192))
        if a.shot:
            vice.screenshot(a.shot)
    finally:
        vice.quit()


if __name__ == "__main__":
    main()
