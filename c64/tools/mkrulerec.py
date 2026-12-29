#!/usr/bin/env python3
"""mkrulerec.py MISSIONS_DIR OUT_DIR - recordings that bring missions to
their ends (rules.h): every target gets a bomb from straight above."""
import sys


class Rec:
    def __init__(self, mission, say):
        self.d = open("%s/%s.bin" % (sys.argv[1], mission), "rb").read()
        self.out, self.t = ["# made by tools/mkrulerec.py: %s, %s" % (mission, say), "! 1 opt_aa 0"], 4

    def w(self, at):
        return self.d[at] | self.d[at + 1] << 8

    def units(self, tag):
        """numbers of the units with a tag"""
        at = self.w(60)
        return [i for i in range(self.d[59]) if self.d[at + 12 * i + 11] >> tag & 1]

    def poke(self, **kw):
        self.out += ["! %d %s %d" % (self.t, k.replace("__", "+"), v) for k, v in kw.items()]

    def key(self, bits=0, presses=0, keys=0):
        self.out.append("%d %02x %d %02x" % (self.t, bits, presses, keys))

    def fly(self, x, y, ang, speed):
        self.poke(pl_dead=0, pl_airframe=100, fl_x=x, fl_y=y, fl_ang=ang, fl_speed=speed, fl_spd8=8 * speed,
                  fl_ground=0, fl_ud=0, fl_brakes=0, pl_autopull=0, fl_throttle=256)

    def bomb(self, i, wait=12, lead=0):
        """on unit i, which is weak now and moves this far meanwhile"""
        at = self.w(60) + 12 * i
        x, y = self.w(at + 2) + self.d[at + 6] // 2 + lead, self.w(at + 4)
        self.poke(**{"un_hp__%d" % i: 1, "un_xl__%d" % i: self.d[at + 2], "un_xh__%d" % i: self.d[at + 3]})
        self.fly(x, y - 90, 49152, 2600)
        self.poke(ar_centre=0, ar_wings=0)
        self.key()
        self.t += 1
        self.key(keys=4)
        self.t += 2
        self.fly(x, 500, 0, 2000)
        self.key()
        self.t += wait

    def land(self):
        home = (self.w(18) + self.w(20)) // 2
        self.fly(home, 896, 0, 0)
        self.poke(fl_ground=1, fl_throttle=5)
        self.key(keys=2)                # "-": the engine idles
        self.t += 2
        self.key()
        self.t += 12

    def press(self, **kw):
        self.key(**kw)
        self.t += 2
        self.key()
        self.t += 2

    def save(self, name):
        open("%s/%s.rec" % (sys.argv[2], name), "w").write("\n".join(self.out) + "\n")
        print("TICKS_%s = %d" % (name, self.t))


r = Rec("1-01", "all targets and home again")
for i in sorted(set(r.units(1) + r.units(2))):
    r.bomb(i)
r.t += 60
r.land()
r.t += 90                       # the news
r.press(bits=16, presses=1)
r.save("m6won")

r = Rec("0-01", "three targets are enough; a pause")
r.t = 80
r.press(keys=16)
r.press(bits=16, presses=1)
r.press(keys=16)
for i in r.units(0)[:3]:
    r.bomb(i)
r.fly(2000, 700, 0, 2000)
r.t += 30
r.land()
r.t += 10
r.press(keys=64)
r.save("m6train")

r = Rec("2-01", "the second train arrives and is destroyed; the aircraft is lost, twice")
r.poke(g_tick=1860)
r.t += 40
for i in sorted(set(r.units(1) + r.units(2))):
    r.bomb(i, 16)
r.fly(3000, 880, 60000, 2600)   # into the ground
r.t += 90
r.press(bits=16, presses=1)     # another aircraft
r.t += 20
r.fly(3000, 880, 60000, 2600)
r.t += 90
r.press(keys=64)
r.save("m6late")

r = Rec("range", "a tank gets through; the aircraft is lost after that")
r.poke(un_xl__0=2650 & 255, un_xh__0=2650 >> 8)
r.fly(3000, 600, 0, 2000)
r.t += 200
r.poke(un_xl__0=2615 & 255, un_xh__0=2615 >> 8)
r.t += 60
r.fly(3000, 880, 60000, 2600)
r.t += 75
r.press(bits=16, presses=1)
r.save("m6stop")

r = Rec("4-00", "bombs on our own tanks")
for i in r.units(2)[:2]:
    r.bomb(i, lead=20)
r.fly(3200, 700, 0, 2000)
r.t += 60
r.press(keys=64)
r.save("m6own")
