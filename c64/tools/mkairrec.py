#!/usr/bin/env python3
"""mkairrec.py OUT_DIR - recordings of air fights (fighters.h). The Stuka
flies straight on where nothing is said; pokes keep it alive."""
import sys


class Rec:
    def __init__(self, mission, say):
        self.out, self.t = ["# made by tools/mkairrec.py: %s, %s" % (mission, say)], 1

    def poke(self, t=None, **kw):
        self.out += ["! %d %s %d" % (self.t if t is None else t, k.replace("__", "+"), v) for k, v in kw.items()]

    def key(self, bits=0, presses=0, keys=0):
        self.out.append("%d %02x %d %02x" % (self.t, bits, presses, keys))

    def fly(self, x, y, ang=0, speed=2300, **kw):
        self.poke(**{**dict(fl_x=x, fl_y=y, fl_ang=ang % 360 * 65536 // 360, fl_speed=speed, fl_spd8=8 * speed,
                            fl_ground=0, fl_throttle=200), **kw})

    def alive(self, until, every=15, **kw):
        """nothing brings it down until then"""
        for t in range(self.t, until, every):
            self.poke(t, pl_airframe=100, pl_engine=100, pl_fire=0, pl_leak=0, pl_controls=0, fl_fuel=20000, **kw)
        self.t = until

    def save(self, name):
        def when(s):
            f = s.split()
            return -1 if f[0] == "#" else int(f[1] if f[0] == "!" else f[0])
        open("%s/%s.rec" % (sys.argv[1], name), "w").write("\n".join(sorted(self.out, key=when)) + "\n")
        print("TICKS_%s = %d" % (name, self.t))


r = Rec("1-02", "two I-16s against the gunner, then against the forward guns")
r.poke(g_tick=2990)
r.fly(1500, 640)
r.alive(320, pl_gunner=100)
r.poke(pl_gunner=0)
r.alive(420)
r.key(bits=16, presses=1)
r.alive(620)
r.save("m7waves")

r = Rec("4-00", "the escort joins; three La-5s, then an Il-2 over our tanks")
r.poke(g_tick=1235)
r.fly(2200, 560)
r.alive(330)
r.poke(g_tick=2490)
r.fly(2400, 700)
r.alive(700)
r.save("m7escort")

r = Rec("1-01", "the alarm: parked fighters take off one by one")
r.poke(ms_alarm=1)
r.fly(3300, 650)
r.alive(260)
r.fly(4300, 760, 180, fl_ud=1)
r.alive(520)
r.fly(3900, 700, 0, fl_ud=0)
r.alive(800)
r.save("m7scramble")

r = Rec("5-02", "La-5s, and two Il-2s against the Finnish line; the Stuka is lost")
r.poke(g_tick=2740)
r.fly(2300, 560)
r.alive(200)
r.poke(g_tick=3240)
r.fly(1500, 700)
r.alive(560)
r.fly(1500, 860, -60, 3000)
r.t += 160
r.save("m7il2")

r = Rec("1-02", "fighters are shot down, collide, and come again")
r.poke(g_tick=2990)
r.fly(1500, 640)
r.t = 60
r.alive(300, fi_hp__0=1, fi_hp__1=1, pl_gunner=100)
r.poke(ms_fired__3=0)                   # two more
r.alive(330)
r.poke(pl_gunner=0)
r.fly(2500, 600, fi_xl__0=2500 & 255, fi_xh__0=2500 >> 8, fi_yl__0=600 & 255, fi_yh__0=600 >> 8, fi_near__0=1)
r.alive(420)
r.fly(1500, 600)
r.alive(430)
r.fly(2500, 700, fi_xl__1=2540 & 255, fi_xh__1=2540 >> 8, fi_yl__1=700 & 255, fi_yh__1=700 >> 8, fi_near__1=1, fi_hp__1=1,
      fi_ang__1=0)
r.key(bits=16, presses=1)
r.alive(500)
r.key()
r.poke(ms_fired__3=0)
r.t += 40
r.poke(fi_st__0=3, fi_st__1=3, fi_yl__0=250, fi_yh__0=3, fi_ang__0=200, fi_yl__1=0, fi_yh__1=0, fi_ang__1=64)     # one flies into the ground, one too high
r.alive(520)
r.poke(ms_fired__3=0)
r.alive(560, fi_sl__0=9, fi_sh__0=0, fi_sl__1=0, fi_sh__1=22)             # far too slow, far too fast
r.poke(fi_xl__0=30, fi_xh__0=0, fi_ang__0=128, fi_xl__1=5950 & 255, fi_xh__1=5950 >> 8, fi_ang__1=0, fi_yl__0=0, fi_yh__0=2,
       fi_st__0=3, fi_st__1=3, fi_hp__0=30, fi_hp__1=30, fi_flags__0=0, fi_flags__1=0, fi_n=2, fi_yl__1=0, fi_yh__1=2,
       fi_sh__0=9, fi_sh__1=9, **{"fi_st__%d" % k: 0 for k in (2, 3, 4, 5)})
r.alive(620)
r.save("m7down")

r = Rec("1-01", "take-offs: without ammunition, from a bad place, at all heights; one is shot down over its field")
r.poke(ms_alarm=1, un_xl__6=0, un_xh__6=0, un_xl__7=0, un_xh__7=0)
r.fly(3300, 250)
r.alive(120)
r.poke(fi_ammo__0=0, fi_flags__0=0)
r.fly(3300, 880)
r.alive(200)
for _ in range(6):
    r.poke(fi_ammo__0=0, fi_st__0=5)
    r.alive(r.t + 25)
r.poke(fi_ammo__0=9)
r.alive(430)
r.fly(3900, 500)
r.poke(fi_st__1=2, fi_t__1=0)
r.alive(480)
r.poke(fi_hp__0=1, fi_hp__1=1, fi_hp__2=1, fi_xl__0=3950 & 255, fi_xh__0=3950 >> 8, fi_yl__0=510 & 255, fi_yh__0=510 >> 8,
       fi_near__0=1, fi_flags__0=0)
r.fly(3900, 500)
r.key(bits=16, presses=1)
r.alive(500, fi_hp__0=1)
for k in (0, 1):                        # and into them
    r.fly(3900, 500, **{"fi_xl__%d" % k: 3900 & 255, "fi_xh__%d" % k: 3900 >> 8, "fi_yl__%d" % k: 500 & 255,
                        "fi_yh__%d" % k: 500 >> 8, "fi_near__%d" % k: 1})
    r.alive(r.t + 6)
r.alive(520)
r.key()
r.fly(3900, 500, -80, 4600)              # and he goes in himself
r.t += 130
r.save("m7home")

r = Rec("4-00", "the escort goes home, no room for the last wave, circles over the crashed Stuka")
r.poke(g_tick=1235)
r.fly(2200, 560)
r.alive(120)
r.poke(g_tick=4000)
r.alive(200)
r.poke(fi_ammo__0=0, fi_st__0=3, fi_ammo__3=0)
r.alive(230)
r.poke(fi_xl__0=150, fi_xh__0=0)
r.alive(260)
r.poke(fi_st__2=2, fi_t__2=0, fi_unit__2=255)
r.fly(2400, 850)                        # low, then high
r.alive(280, fi_ammo__1=0, fi_st__1=7)
r.fly(2400, 45)
r.poke(fi_ammo__4=0, fi_st__4=3, fi_flags__4=0)
r.alive(320, fi_ammo__1=0, fi_st__1=7, pl_gunner=50)
r.poke(ms_fired__6=0, fi_st__4=0, fi_st__5=0, fi_n=4)               # two Yaks
r.fly(2400, 700)
r.alive(360)
r.fly(2400, 700, -70, 3500)
r.t += 120
r.poke(fi_st__1=3, fi_ang__1=192, fi_yl__1=890 & 255, fi_yh__1=890 >> 8)      # the escort into the ground
r.t += 60
r.save("m7leave")

r = Rec("1-01", "all the Stuka's own: the bomb and the propeller, keys, wounds")
r.fly(1500, 500, 180, fl_ud=1)
r.key(keys=0x20)
r.alive(12)
r.key(keys=4)                           # a bomb to the left
r.alive(20)
r.key()
r.alive(40)
r.fly(2500, 400, 0, fl_ud=1, ar_centre=2, ar_wings=4)
r.key(keys=4)                           # upside down: into the propeller
r.alive(50)
r.key()
r.alive(60)
r.fly(2500, 300, -70, 3000, fl_ud=0, fl_brakes=1, ar_centre=2)
r.t += 25
r.key(bits=2)
r.t += 5
r.poke(pl_autopull=1)
r.key(bits=1)                           # the pilot overrides the pull-out
r.t += 8
r.key(keys=0x20)
r.fly(2500, 500, pl_fire=6, fl_fuel=900, pl_engine=3, pl_leak=12)
r.t += 100
r.fly(300, 800, -3, 1300, fl_throttle=0, pl_fire=0, pl_leak=0, pl_engine=20, pl_airframe=60, fl_fuel=9000)
r.key(keys=2)
r.alive(460, every=440)
r.save("m7own")

r = Rec("range", "engine and tank under fire, nobody mends anything")
r.fly(2650, 800, 0, 1700, pl_engine=1)
for x in range(12):
    r.t += 25
    r.poke(fl_x=2650, fl_y=800, fl_ang=0, fl_speed=2000, fl_spd8=16000, pl_airframe=100, pl_leak=11, pl_controls=0, fl_blackout=0)
r.t += 25
r.save("m7hits")

r = Rec("0-01", "a Bf 109 E-7: second guns, a rack, no brakes; service at home")
r.fly(1500, 300, -40, 3000)
r.key(bits=16, presses=1)
r.t += 10
r.key(keys=12)
r.t += 5
r.key()
r.t += 60
r.poke(fl_x=300, fl_ground=1, fl_speed=0, fl_spd8=0, fl_ang=0, fl_y=883, fl_throttle=9, pl_airframe=30)
r.key(keys=2)
r.t += 1
r.key(bits=1)
r.t += 124
r.save("m7bf")

r = Rec("0-01", "a Me 262 A-2a: the MK 108, two bombs under the wings, too fast")
r.fly(1500, 300, -40, 5000)
r.key(bits=16, presses=1)
r.t += 20
r.key(keys=4)
r.t += 5
r.key()
r.fly(1800, 100, -80, 6500, pl_airframe=8, fl_throttle=256)
r.t += 60
r.save("m7me")

r = Rec("1-02", "two I-16s aim worse with the option EASY")
r.poke(g_tick=2990, opt_flags=1)
r.fly(1500, 640)
r.alive(200, pl_gunner=100)
r.t += 160
r.save("m8easy")

# other recordings with an option
for name, old, flags, ticks in (("m8flak", "m5flak", 1, 400), ("m8pull", "m3", 2, 420)):
    text = open("%s/%s.rec" % (sys.argv[1], old)).read().split("\n")
    at = next(i for i, line in enumerate(text) if line and line[0] != "#")
    text[at:at] = ["! 1 opt_flags %d" % flags]
    open("%s/%s.rec" % (sys.argv[1], name), "w").write("\n".join(["# made by tools/mkairrec.py from %s.rec" % old] + text))
    print("TICKS_%s = %d" % (name, ticks))
