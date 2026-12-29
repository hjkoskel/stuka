#!/usr/bin/env python3
"""disktest.py D64 PROGRAM LABELS SIMSTATE [PICTURE_DIR] - plays like a person
who starts the disk (a copy of it: the game saves): all screens, a mission to
its end, results, initials, another mission with another aircraft, a file that
is not there; then once more from the start, with what was saved. What was
loaded must be what is in build/, and the missions must go like on the host."""
import os
import shutil
import subprocess
import sys
import tempfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vicedrive as vd  # noqa: E402

disk, prg, labels, simstate = sys.argv[1:5]
pictures = sys.argv[5] if len(sys.argv) > 5 else None
lab, sim = vd.load_labels(labels), vd.load_simstate(simstate)
build = os.path.dirname(prg)
LIB_END = 0x9D00 + os.path.getsize(prg + ".menu3")       # below it: the C stack
STACK = 64                   # so much of it is only the stack's (cfg/stuka64.cfg)
UP, DOWN, LEFT, RIGHT, FIRE = 1, 2, 4, 8, 16
STOPS = {lab[n]: n for n in ("_flow_menu", "_menu_main", "_flow_load", "flow_ready", "tick_input_done", "_hw_wait_tick")}
copies = tempfile.TemporaryDirectory()
copy = shutil.copy(disk, copies.name)


def start(*extra):
    vice = vd.Vice(copy, extra=extra)
    vice.sock.settimeout(60)
    return vice


v = start()
shots = 0


def fail(what):
    print("disktest: " + what)
    print(text())
    sys.exit(1)


def log(what):
    print("disktest: " + what, flush=True)


def text():
    codes = v.read(0xC000, 1000)
    chars = "".join(chr(c + 64) if 0 < c < 32 else chr(c) if 32 <= c < 64 else "?" for c in codes)
    return "\n".join(chars[i:i + 40].rstrip() for i in range(0, 1000, 40))


def shot(name):
    if pictures:
        for _ in range(3):
            go("tick_input_done")
            joystick()
        v.screenshot("%s/disk-%s.png" % (pictures, name))


deepest = 0


def stack(at):
    """how deep the C stack gets in the menu: the start of a mission clears it"""
    global deepest
    if at == "_menu_main":
        v.write(LIB_END, b"\x55" * (vd.struct.unpack("<H", v.read(2, 2))[0] - LIB_END))
    elif at == "_flow_load":
        deepest = max(deepest, len(v.read(LIB_END, 0xA000 - LIB_END).lstrip(b"\x55")))
        if deepest > STACK:
            fail("the C stack is %d bytes deep" % deepest)


def go(*names):
    """on to one of these stops"""
    for _ in range(2000):
        try:
            at = STOPS[v.run()]
            stack(at)
        except TimeoutError:
            v.request(0x81)             # stops it
            r = v.registers()
            near = max((a, n) for n, a in lab.items() if a <= r["PC"])
            fail("hangs in %s: %s, stack %s" % (near[1], {k: "%x" % x for k, x in r.items()},
                                                v.read(0x101 + r["SP"], min(24, 255 - r["SP"])).hex(" ")))
        if at in names:
            return at
    fail("never comes to " + " or ".join(names))


def joystick(bits=0, presses=0, keys=0):
    for name, b in (("_in_bits", bits), ("_in_presses", presses), ("_in_keys", keys)):
        v.write(lab[name], bytes([b]))


def press(bits):
    """lets go for a tick, then pushes for one"""
    for b in (0, bits):
        go("tick_input_done")
        joystick(b, 1 if b & FIRE else 0)


def expect(*words):
    if os.environ.get("VERBOSE"):
        log("waiting for " + ", ".join(words))
    for _ in range(200):            # some ticks after what brings it
        t = text()
        if all(w in t for w in words):
            return
        go("tick_input_done")
        joystick()
    fail("expected: " + ", ".join(words))


def loaded(mission, plane):
    """at flow_ready: is everything where it belongs?"""
    if go("flow_ready", "_flow_menu") != "flow_ready":
        fail("mission %s was not loaded" % mission)
    ram = v.bank("ram")
    want = open("%s/missions/%s.bin" % (build, mission), "rb").read()
    craft = open("%s/aircraft/%02d.bin" % (build, plane), "rb").read()
    start = open(prg + ".start", "rb").read()
    for what, addr, data in ((mission, 0xA000, want), ("the aircraft", 0xD000, craft[:4096]),
                             ("its numbers", lab["_fd"], craft[4096:]), ("the start-up code", 0xE000, start)):
        there = b"".join(v.request(1, vd.struct.pack("<BHHBH", 0, addr + i, addr + min(i + 1024, len(data)) - 1, 0, ram))[2:]
                         for i in range(0, len(data), 1024))
        if there != data:
            fail("%s is not as in the file" % what)


def fly(mission, plane, recording, ticks):
    """as on the host, tick by tick"""
    cmd = [build + "/stuka64_host", "--mission", "%s/missions/%s.bin" % (build, mission), "--plane", str(plane),
           "--ticks", str(ticks), "--every", "10"] + (["--input", recording] if recording else [])
    host = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout.split("\n")
    player, n = vd.Player(v, lab, simstate, recording), 0
    go("_hw_wait_tick")
    wrong = v.enemies(os.path.abspath(prg), "%s/missions/%s.bin" % (build, mission))
    if wrong:
        fail(wrong)
    for t in range(ticks):
        go("tick_input_done")
        player.feed(t)
        if os.environ.get("VERBOSE"):
            log("tick %d" % t)
        at = go("_hw_wait_tick", "_flow_menu")
        if (t + 1) % 10 == 0 or at == "_flow_menu":
            data = b"".join(v.read(lab["_" + name], size) for name, size in sim)
            line = "%d %08x %08x" % (t + 1, zlib.crc32(data), zlib.crc32(vd.picture(v)))
            if line != host[n]:
                fail("mission %s, tick %d: %s, on the host %s" % (mission, t + 1, line, host[n]))
            n += 1
        if at == "_flow_menu":
            log("mission %s, aircraft %d: loaded, %d ticks as on the host" % (mission, plane, t + 1))
            return True
    return False


cursor = 0


def choose(item):
    """from the title. Its cursor stays where it was, but begins with the campaign after that"""
    global cursor
    expect("CAMPAIGN", "HOW TO FLY")
    for _ in range((item - cursor) % 4):
        press(DOWN)
    cursor = item
    press(FIRE)


def brief(*words):
    """from the campaign to the briefing, past the introduction of a chapter"""
    expect("UP, DOWN  FIRE")
    press(FIRE)
    for _ in range(200):
        t = text()
        if "FIRE: FLY" in t:
            return expect(*words)
        if "FIRE: BRIEFING  UP: BACK" in t:
            press(FIRE)
        go("tick_input_done")
        joystick()
    fail("no briefing")


def take_off(mission, plane, recording, ticks):
    """FIRE on the briefing; the tests' random numbers and options. The menu
    reads the options again"""
    press(FIRE)
    go("_flow_load")
    v.write(lab["_opt_flags"], b"\0")
    v.write(lab["_g_seed"], vd.struct.pack("<H", 0x5A3C))
    loaded(mission, plane)
    return fly(mission, plane, recording, ticks)


def initials():
    """if the result is a high score: JU becomes JWZ"""
    expect("AIRCRAFT LOST")
    for _ in range(60):
        if "YOUR INITIALS" in text():
            break
        if "PRESS FIRE" in text() or "SAVING" in text():
            return
        go("tick_input_done")
        joystick()
    for keys in (FIRE, UP, UP), (RIGHT, DOWN), (FIRE,):
        for k in keys:
            press(k)


try:
    for addr in STOPS:
        v.breakpoint(addr)
    go("_flow_menu")
    go("_menu_main")
    lib = open(prg + ".menu3", "rb").read()
    if v.read(0xA000, 1024) != open(prg + ".menu", "rb").read(1024) or v.read(0x9D00, len(lib)) != lib:
        fail("the menu is not as in the file")
    expect("STUKA64", "CAMPAIGN", "HOW TO FLY")
    if v.read(lab["_disk_fast"], 1) != b"\1":
        fail("no fast loader")
    shot("title")
    choose(3)
    expect("JOYSTICK IN PORT 2", "FIRE: BACK")
    shot("help")
    press(FIRE)
    choose(1)
    expect("HIGH SCORES", "TRAINING FLIGHT", "NOT FLOWN YET")
    press(DOWN)
    expect("LOCKED")
    press(UP)
    press(FIRE)
    choose(0)
    expect("BARBAROSSA", "0-01", "TRAINING FLIGHT", "LOCKED", "TARGET RANGE")
    shot("campaign")
    press(DOWN)
    press(FIRE)                     # locked
    expect("UP, DOWN  FIRE")
    press(UP)
    press(FIRE)
    expect("MAY 1941", "FIRE: BRIEFING")
    shot("chapter")
    press(FIRE)
    expect("JU 87B-2", "OBJECTIVES", "FIRE: FLY")
    shot("briefing")
    press(UP)
    expect("BARBAROSSA")
    press(LEFT)
    choose(2)
    expect("DIFFICULTY", "NORMAL")
    for _ in range(3):
        press(DOWN)
    press(RIGHT)
    expect("ALL MISSIONS OPEN")
    shot("options")
    press(FIRE)
    choose(0)
    press(DOWN)
    press(FIRE)
    expect("BARBAROSSA", "FIRE: BRIEFING")
    press(FIRE)
    expect("26 JUNE 1941", "JU 87B-2", "OBJECTIVES", "FIRE: FLY")
    press(RIGHT)
    expect("JU 87G-1")
    press(LEFT)
    expect("JU 87B-2")
    press(DOWN)
    expect("DN: TOP")
    if not take_off("1-01", 0, "test/m6won.rec", 400):
        fail("the mission did not end")
    go("_menu_main")
    expect("MISSION ACCOMPLISHED")
    initials()
    expect("PRESS FIRE")
    shot("results")
    results = text()
    press(FIRE)
    expect("UP, DOWN  FIRE")
    shot("progress")
    press(LEFT)
    choose(1)
    press(DOWN)
    expect("AIRFIELD AT DUBNO")
    shot("scores")
    print(text())
    press(UP)
    press(FIRE)
    choose(0)
    brief("TRAINING FLIGHT")
    press(LEFT)                     # around to the last one
    expect("ME 262 A-2A")
    if not take_off("0-01", 12, "test/m6train.rec", 400):
        fail("the second mission did not end")
    go("_menu_main")
    initials()
    expect("PRESS FIRE")
    press(FIRE)
    brief()
    press(FIRE)
    go("_flow_load")
    v.write(lab["_load_mission"], b"M9-99\0")
    go("_menu_main")
    expect("CANNOT READ THE DISK")
    press(FIRE)
    brief()
    press(FIRE)
    go("_flow_load")
    v.write(lab["_load_mission"], b"M4-00\0")     # four types of fighters
    v.write(lab["_g_seed"], vd.struct.pack("<H", 0x5A3C))
    v.write(lab["_opt_flags"], b"\0")
    loaded("4-00", v.read(lab["_load_plane"], 1)[0])
    fly("4-00", v.read(lab["_load_plane"], 1)[0], "test/m7escort.rec", 100)
    log("mission 4-00: the enemies' pictures are there, 100 ticks as on the host")
    log("the C stack was %d bytes deep at most" % deepest)
    print(results)
    v.quit()

    v = start()                     # the next day
    cursor = 0
    for addr in STOPS:
        v.breakpoint(addr)
    choose(1)
    press(DOWN)
    expect("AIRFIELD AT DUBNO", "ACCOMPLISHED", "JWZ")
    press(FIRE)
    choose(2)
    expect("ALL MISSIONS OPEN", "ON")
    if v.read(lab["_opt_flags"], 1) != b"\x08":
        fail("the options were not saved")
    log("options, progress and scores are there after a restart")
    v.quit()

    v = start()                     # as if the last mission had just been won
    for addr in STOPS:
        v.breakpoint(addr)
    go("_menu_main")
    v.write(lab["_menu_flown"], b"\1")
    v.write(lab["_menu_mission"], b"\x0c")
    v.write(lab["_ms_result"], b"\1")
    expect("THE VUOKSI CROSSING", "MISSION ACCOMPLISHED")
    initials()
    expect("PRESS FIRE")
    press(FIRE)
    expect("THE CAMPAIGN IS OVER", "TALI-IHANTALA")
    shot("ending")
    pages = 1
    while "THANK YOU FOR PLAYING" not in text():
        press(DOWN)
        pages += 1
        if pages > 6:
            fail("the ending has no end")
    press(FIRE)
    expect("UP, DOWN  FIRE", "THE VUOKSI CROSSING")
    log("the ending: %d pages" % pages)
    v.quit()

    v = start("-attach8ro")         # a protected disk
    for addr in STOPS:
        v.breakpoint(addr)
    cursor = 0
    choose(2)
    expect("DIFFICULTY")
    press(RIGHT)
    press(FIRE)
    expect("NOT SAVED")
    press(FIRE)
    choose(1)
    press(DOWN)
    expect("AIRFIELD AT DUBNO", "JWZ")
    if v.read(lab["_disk_fast"], 1) != b"\1" or v.read(lab["_opt_flags"], 1) != b"\x09":
        fail("after an error of the disk")
    log("a protected disk: a message, and the game goes on")
    v.quit()

    # a drive that cannot run the fast loader
    copy = os.path.join(copies.name, "copy.d81")
    cmd = ["c1541", "-format", "stuka64,s6", "d81", copy, "-write", prg, "stuka64"]
    for name in sorted(os.listdir(build + "/disk")):
        cmd += ["-write", "%s/disk/%s" % (build, name), name]
    subprocess.run(cmd, capture_output=True, check=True)
    for day in (1, 2):
        v = start("-drive8type", "1581")
        for addr in STOPS:
            v.breakpoint(addr)
        cursor = 0
        choose(2)
        expect("DIFFICULTY", "EASY" if day == 2 else "NORMAL")
        if day == 1:
            if v.read(lab["_disk_fast"], 1) != b"\0":
                fail("a 1581 with the fast loader?")
            press(RIGHT)
            expect("EASY")
            press(FIRE)
            choose(1)
            expect("HIGH SCORES")
            v.quit()
    log("a 1581: loads and saves with the KERNAL")
    print("disktest: ok")
finally:
    v.quit()
