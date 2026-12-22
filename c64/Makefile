# Stuka64 - Stuka for the PAL Commodore 64. Plan and log: ../C64PORTPLAN.md
#
#   make            host tests and the C64 program
#   make test       host tests; every shared source also compiles with cc65
#                   and passes signcheck.py (cc65 mixes signs differently)
#   make prg / d64  build/stuka64.prg, build/stuka64.d64 (cc65; VICE's c1541)
#   make run        start it in VICE
#   make vice-test  play test recordings in VICE and compare with the host (use -j6)
#   make vice-disk  play from the disk image: all screens, loading, saving
#   make vice-load  every file through the fast loader, on several drives
#   make soundcheck records tunes and effects, and measures them
#   make check-view every pixel of the scrolled view in VICE (use -j4)
#   make feelcheck  the flight model against the PC's
#   make missions   convert all missions, with preview pictures (use -j)
#   make profile    cycles per tick in the test recordings, measured in VICE (use -j6)

CC     ?= cc
PYTHON ?= /usr/bin/python3 -I
STRICT  = sh tools/strict.sh
B       = build

# shared by the C64 and the host: strict C89
SHARED  = game/game.c game/menu.c game/font.c \
          data/tables.c data/fxgfx.c
C64_C   = $(SHARED) game/main_c64.c
C64_S   = game/start.s game/setup.s game/irq.s game/view.s game/disk.s game/load.s game/drive.s game/text.s game/music.s data/tunes.s game/unpack.s game/rules.s game/strip.s game/math.s game/ground.s game/flight.s game/sprites64.s \
          game/overlay.s game/proj.s game/crater.s game/sfx.s game/units.s game/dust.s game/effects.s game/vehicles.s game/camera.s game/aim.s game/himem.s game/men.s game/aa.s game/impact.s game/fighters.s game/player.s game/hud.s game/sound.s
# the C references of the assembly
MODEL_HOST = host/math_host.c host/ground_host.c host/flight_host.c
HOST_C  = $(SHARED) host/main_host.c host/hw_host.c host/display_host.c \
          host/checksum.c host/view_host.c $(MODEL_HOST) host/vicii.c \
          host/overlay_host.c host/proj_host.c host/crater_host.c host/sfx_host.c host/units_host.c host/effects_host.c host/vehicles_host.c host/camera_host.c host/aim_host.c host/men_host.c host/aa_host.c host/impact_host.c host/rules_host.c host/strip_host.c host/disk_host.c host/text_host.c host/fighters_host.c host/player_host.c host/arms_host.c host/hud_host.c host/craters_host.c host/aiming_host.c host/sound_host.c
HDR     = $(sort $(wildcard game/*.h host/*.h) data/font.h data/tables.h data/menu64.h)

CFLAGS_HOST = -std=c89 -pedantic-errors -Wall -Wextra -Wdeclaration-after-statement -O2 -g -Idata -Igame
CC65FLAGS   = -t c64 -Ors --static-locals --standard c89 -Idata -Igame

# C and assembly may share a base name, so objects keep the suffix
C64_OBJ = $(patsubst %.c,$(B)/%.c.o,$(C64_C)) $(patsubst %.s,$(B)/%.s.o,$(C64_S))

all: test prg

$(B)/%.c.o: %.c $(HDR)
	@mkdir -p $(@D)
	$(STRICT) cc65 $(CC65FLAGS) -o $(B)/$*.c.s $<
	$(STRICT) ca65 -t c64 -o $@ $(B)/$*.c.s

# the menu is loaded when it is needed (cfg/stuka64.cfg)
$(B)/game/menu.c.o: CC65FLAGS += --code-name MENU --rodata-name MENU --data-name MENU --bss-name MENUBSS

$(B)/%.s.o: %.s
	@mkdir -p $(@D)
	$(STRICT) ca65 -g -t c64 --bin-include-dir $(B) -o $@ $<

# Missions: the PC's own code makes the ground, mkmission.py converts it.
# MISSION: the one for tests that do not name another.
MISSION ?= 1-01
MISSIONS = $(filter-out index,$(basename $(notdir $(wildcard ../data/missions/*.txt))))

$(B)/pcdump: host/pcdump.c $(wildcard ../src/*.c ../src/*.h)
	@mkdir -p $(B)
	$(CC) -std=c89 -O2 -w -DSTUKA_VERSION='"c64"' -o $@ host/pcdump.c \
	    $(filter-out ../src/main.c ../src/plat_raylib.c,$(wildcard ../src/*.c)) \
	    $(shell pkg-config --libs raylib) -lm

$(B)/missions/%.dump: ../data/missions/%.txt ../data/units.txt ../data/gfx/sprites.spr $(B)/pcdump
	@mkdir -p $(@D)
	cd .. && c64/$(B)/pcdump $* c64/$@ 2>&1 | grep -v "missing sprite 'flag'" || test -s c64/$@

$(B)/missions/%.bin: $(B)/missions/%.dump tools/mkmission.py tools/fighters64.py tools/viewref.py data/units64.txt data/text64.txt data/tables.c ../data/campaign.txt
	$(PYTHON) tools/mkmission.py $< $@ $(B)/missions/$*.brf $(B)/missions/$*.png

missions: $(patsubst %,$(B)/missions/%.bin,$(MISSIONS))

# The player's aircraft: pictures and numbers
AIRCRAFT = $(foreach n,00 01 02 03 04 05 06 07 08 09 10 11 12,$(B)/aircraft/$(n).bin)
$(B)/aircraft/%.bin: tools/mkaircraft.py ../data/gfx/sprites.spr ../data/planes.txt data/tables.c
	@mkdir -p $(@D)
	$(PYTHON) tools/mkaircraft.py ../data/gfx/sprites.spr ../data/planes.txt data/tables.c $* $@ $(B)/aircraft/$*.png
aircraft: $(AIRCRAFT)
# The enemies': 32 headings, for missions with more than two types 16
FIGHTERS = $(foreach n,e00 e01 e02 e05 f01 f02 f05 f08,$(B)/fighters/$(n).bin)
$(B)/fighters/%.bin: tools/mkaircraft.py ../data/gfx/sprites.spr ../data/planes.txt data/tables.c
	@mkdir -p $(@D)
	$(PYTHON) tools/mkaircraft.py ../data/gfx/sprites.spr ../data/planes.txt data/tables.c $* $@ $(B)/fighters/$*.png
SETS = $(addprefix $(B)/disk/s,1 2 3 4 5)
fighters: $(FIGHTERS) $(SETS)
FORCE:

data/tunes.s: data/stukalied64.txt tools/mktunes.py ../GERMANY.MID ../ichhatt.mid
	@mkdir -p $(B)
	$(PYTHON) tools/mktunes.py $(filter-out %.py,$^) $@ $(B)
data/menu64.h: ../data/campaign.txt tools/mkmenu.py tools/gentables_list.py ../data/planes.txt ../data/missions/index.txt
	$(PYTHON) tools/mkmenu.py ../data/planes.txt ../data/missions $@

TABLE_SRC = ../data/planes.txt ../data/units.txt ../src/player.c ../src/weapons.c
data/tables.c data/tables.h &: tools/gentables.py $(TABLE_SRC)
	$(PYTHON) tools/gentables.py $(TABLE_SRC) data/tables.c data/tables.h
data/fxgfx.c: tools/mkfx.py
	$(PYTHON) tools/mkfx.py $@ $(B)/fx.png

# the C64's flight model against the PC's, for all aircraft
PC_LIB = $(filter-out ../src/main.c ../src/plat_raylib.c,$(wildcard ../src/*.c))
$(B)/feel_pc: host/feel_pc.c host/feel.h $(PC_LIB)
	@mkdir -p $(B)
	$(CC) -std=c89 -O2 -w -DSTUKA_VERSION='"c64"' -o $@ $< $(PC_LIB) $(shell pkg-config --libs raylib) -lm
$(B)/feel_c64: host/feel_c64.c host/feel.h $(MODEL_HOST) $(HDR) data/tables.c
	$(CC) $(CFLAGS_HOST) -o $@ host/feel_c64.c $(MODEL_HOST) data/tables.c
# what drops bombs and what only fires the guns
tapcheck: $(B)/stuka64_host $(B)/missions/$(MISSION).bin
	$(PYTHON) tools/tapcheck.py $^
# the aiming aid's mark against where bombs and shells land
aimcheck: $(B)/stuka64_host $(B)/missions/1-01.bin $(B)/missions/4-02.bin
	$(PYTHON) tools/aimcheck.py $< $(B)/missions/1-01.bin JU87B 2500
	$(PYTHON) tools/aimcheck.py $< $(B)/missions/4-02.bin JU87G 5500
# all vehicles of all missions: routes, river, craters
vehcheck: $(B)/stuka64_host missions
	$(PYTHON) tools/vehcheck.py $< $(patsubst %,$(B)/missions/%.bin,$(MISSIONS))
# how dangerous the guns on the ground are, against the PC's
$(B)/flak_pc: host/flak_pc.c host/flak.h $(PC_LIB)
	$(CC) -std=c89 -O2 -w -DSTUKA_VERSION='"c64"' -o $@ $< $(PC_LIB) $(shell pkg-config --libs raylib) -lm
$(B)/flak_c64: host/flak_c64.c host/flak.h $(HOST_C) $(HDR)
	$(CC) $(CFLAGS_HOST) -o $@ $< $(filter-out host/main_host.c,$(HOST_C)) -lm
flakcheck: $(B)/flak_pc $(B)/flak_c64 $(B)/missions/range.bin
	$(PYTHON) tools/flakcheck.py $(B)/flak_pc $(B)/flak_c64 range $(B)/missions/range.bin
# air fights, against the PC's
$(B)/fight_pc: host/fight_pc.c host/fight.h $(PC_LIB)
	$(CC) -std=c89 -O2 -w -DSTUKA_VERSION='"c64"' -o $@ $< $(PC_LIB) $(shell pkg-config --libs raylib) -lm
$(B)/fight_c64: host/fight_c64.c host/fight.h $(HOST_C) $(HDR)
	$(CC) $(CFLAGS_HOST) -o $@ $< $(filter-out host/main_host.c,$(HOST_C)) -lm
fightcheck: $(B)/fight_pc $(B)/fight_c64 missions fighters
	$(PYTHON) tools/fightcheck.py $(B)/fight_pc $(B)/fight_c64 4-02 4-00 $(patsubst %,$(B)/missions/%.bin,1-01 4-02 4-00)
# whole missions: how dangerous they are, against the PC's
$(B)/gaunt_pc: host/gaunt_pc.c host/gaunt.h $(PC_LIB)
	$(CC) -std=c89 -O2 -w -DSTUKA_VERSION='"c64"' -o $@ $< $(PC_LIB) $(shell pkg-config --libs raylib) -lm
$(B)/gaunt_c64: host/gaunt_c64.c host/gaunt.h $(HOST_C) $(HDR)
	$(CC) $(CFLAGS_HOST) -o $@ $< $(filter-out host/main_host.c,$(HOST_C)) -lm
gauntcheck: $(B)/gaunt_pc $(B)/gaunt_c64 missions fighters
	$(PYTHON) tools/gauntcheck.py $(B)/gaunt_pc $(B)/gaunt_c64 $(B) $(sort $(MISSIONS))
feelcheck: $(B)/feel_pc $(B)/feel_c64
	$(PYTHON) tools/feelcheck.py $^

prg: $(B)/stuka64.prg
# cc65's library goes where the menu is: nothing else needs it
$(B)/menu.lib: $(B)/game/menu.c.o tools/menulib.py
	$(PYTHON) tools/menulib.py $< $@
$(B)/stuka64.prg: $(C64_OBJ) $(B)/menu.lib cfg/stuka64.cfg tools/prginfo.py
	$(STRICT) ld65 -C cfg/stuka64.cfg -m $(B)/stuka64.map -Ln $(B)/stuka64.lbl -o $@ $(C64_OBJ) $(B)/menu.lib c64.lib
	@$(PYTHON) tools/prginfo.py $@ $(B)/stuka64.map

d64: $(B)/stuka64.d64
# The disk: the program and, packed, the menu and one file per mission,
# briefing and aircraft. $C002: two bytes may lie over the menu's screen
DISK_FILES = $(B)/disk/game $(B)/disk/pic $(B)/disk/menu $(B)/disk/menu2 $(B)/disk/menu3 $(B)/disk/start $(B)/disk/save $(B)/disk/help $(addprefix $(B)/disk/m,$(MISSIONS)) \
             $(addprefix $(B)/disk/b,$(MISSIONS)) \
             $(patsubst $(B)/aircraft/%.bin,$(B)/disk/a%,$(AIRCRAFT)) $(SETS)
PACK = @mkdir -p $(@D); $(PYTHON) tools/pack.py
$(B)/disk/menu: $(B)/stuka64.prg tools/pack.py
	$(PACK) 0xA000 0xC002 $<.menu $@
$(B)/disk/menu2: $(B)/stuka64.prg tools/pack.py
	$(PACK) 0xC800 0xD000 $<.menu2 $@
$(B)/disk/menu3: $(B)/stuka64.prg tools/pack.py
	$(PACK) 0x9D00 0xA000 $<.menu3 $@
$(B)/disk/start: $(B)/stuka64.prg tools/pack.py
	$(PACK) 0xE000 0xF000 $<.start $@
# nothing saved yet (game/save.h); one that is a version 0
$(B)/disk/save: Makefile
	@mkdir -p $(@D)
	$(PYTHON) -c 'open("$@", "wb").write(b"\0\xc4" + bytes(369))'
$(B)/disk/help: data/help64.txt tools/mktext.py tools/pack.py
	@mkdir -p $(@D)
	$(PYTHON) tools/mktext.py $< $(B)/help.bin
	$(PACK) 0xE000 0xF000 $(B)/help.bin $@
$(B)/disk/m%: $(B)/missions/%.bin tools/pack.py
	$(PACK) 0xA000 0xC002 $< $@
$(B)/disk/a%: $(B)/aircraft/%.bin tools/pack.py
	$(PACK) 0xA000 0xC002 $< $@
$(B)/disk/s%: $(FIGHTERS) tools/mkset.py tools/fighters64.py tools/pack.py
	@mkdir -p $(@D)
	$(PYTHON) tools/mkset.py $* $(B)/fighters $@
$(B)/disk/b%: $(B)/missions/%.bin tools/pack.py
	$(PACK) 0xE000 0xF000 $(<:.bin=.brf) $@
$(B)/disk/game: $(B)/stuka64.prg tools/pack.py
	@mkdir -p $(@D)
	tail -c +3 $< > $(B)/game.bin
	$(PACK) 0x0801 0xA100 $(B)/game.bin $@
$(B)/disk/pic: tools/mkpicture.py tools/pack.py
	@mkdir -p $(@D)
	$(PYTHON) tools/mkpicture.py $(B)/pic.bin $(B)/pic.png
	$(PACK) 0x4000 0x7000 $(B)/pic.bin $@

# the boot program, "stuka64" on the disk
BOOT_S = boot/boot.s game/load.s game/drive.s game/unpack.s
$(B)/boot.prg: $(BOOT_S) boot/boot.cfg Makefile tools/bootinfo.py $(B)/disk/game $(B)/disk/menu $(B)/disk/menu3
	@mkdir -p $(B)/boot
	$(PYTHON) tools/bootinfo.py $(B)/stuka64.lbl $(B)/boot/game.inc $(B)/disk/game $(B)/disk/menu $(B)/disk/menu3
	@for f in $(BOOT_S); do $(STRICT) ca65 -t c64 -D BOOT -g -I $(B)/boot -o $(B)/boot/`basename $$f`.o $$f || exit 1; done
	$(STRICT) ld65 -C boot/boot.cfg -Ln $(B)/boot.lbl -m $(B)/boot.map -o $@ $(patsubst %,$(B)/boot/%.o,$(notdir $(BOOT_S)))

$(B)/stuka64.d64: $(B)/boot.prg $(DISK_FILES) tools/mkdisk.py
	$(PYTHON) tools/mkdisk.py $@ $(B)/boot.prg $(DISK_FILES)

# the disk for players, in the repository; only after the checks
release: $(B)/stuka64.d64 test vice-boot vice-disk vice-load
	cp $< stuka64.d64

run: $(B)/stuka64.d64
	x64sc -pal -moncommands $(B)/stuka64.lbl -autostart $<

data/font.h: tools/mkfont.py ../src/gfx.c
	$(PYTHON) tools/mkfont.py ../src/gfx.c $@

$(B)/stuka64_host: $(HOST_C) $(HDR)
	@mkdir -p $(B)
	$(CC) $(CFLAGS_HOST) -o $@ $(HOST_C)

test: $(B)/stuka64_host $(B)/missions/$(MISSION).bin c64check feelcheck tapcheck aimcheck vehcheck flakcheck fightcheck gauntcheck
	$(B)/stuka64_host --mission $(B)/missions/$(MISSION).bin --ticks 200 --input test/m2.rec --every 50

c64check: $(patsubst %.c,$(B)/%.c.o,$(SHARED))
	$(PYTHON) tools/signcheck.py $(filter game/%,$(C64_C))
	$(PYTHON) tools/ptrcheck.py $(patsubst %.c,$(B)/%.c.s,$(filter game/%,$(C64_C)))

DRIVE = $(PYTHON) tools/vicedrive.py
IMG   = $(B)/stuka64.prg $(B)/stuka64.lbl game/simstate.h

# each on the mission built in, or on its own one; m4*: ground units
VICE_TESTS = m1 m2 land m3 m4range m4convoy m4truck m4train m4tanks m4cannon m5fly m5flak m5men m5fire m5edge m5own m5boats m5chain m5front m5patrol m5dense m6won m6train m6late m6stop m6own m7waves m7escort m7scramble m7il2 m7down m7home m7leave m7own m7bf m7me m7hits m8easy m8flak m8pull m9prop m9f8 m9e7 m9river
TICKS_m1 = 400
TICKS_m2 = 1000
TICKS_land = 400
TICKS_m3 = 420
TICKS_m4range = 300
TICKS_m4convoy = 150
TICKS_m4truck = 160
TICKS_m4train = 200
TICKS_m4tanks = 200
TICKS_m4cannon = 160
TICKS_m5fly = 802
TICKS_m5flak = 400
TICKS_m5men = 300
TICKS_m5dense = 240
TICKS_m5fire = 280
TICKS_m5edge = 255
TICKS_m5own = 120
TICKS_m5boats = 260
TICKS_m5chain = 150
TICKS_m5front = 120
TICKS_m5patrol = 825
TICKS_m6won = 400
TICKS_m6train = 400
TICKS_m6late = 400
TICKS_m6stop = 400
TICKS_m6own = 400
TICKS_m7waves = 620
TICKS_m7escort = 700
TICKS_m7scramble = 800
TICKS_m7il2 = 720
TICKS_m7down = 620
TICKS_m7home = 650
TICKS_m7leave = 540
TICKS_m7own = 460
TICKS_m7hits = 326
TICKS_m7bf = 201
TICKS_m7me = 86
TICKS_m8easy = 360
TICKS_m8flak = 400
TICKS_m8pull = 420
TICKS_m9prop = 200
TICKS_m9f8 = 160
TICKS_m9e7 = 160
TICKS_m9river = 200
MISSION_m6train = 0-01
MISSION_m6late = 2-01
MISSION_m6stop = range
MISSION_m6own = 4-00
MISSION_m7waves = 1-02
MISSION_m7escort = 4-00
MISSION_m7il2 = 5-02
MISSION_m7down = 1-02
MISSION_m7leave = 4-00
MISSION_m7bf = 0-01
MISSION_m7hits = range
MISSION_m7me = 0-01
MISSION_m8easy = 1-02
MISSION_m8flak = range
# not the mission's own aircraft
PLANE_m7bf = 3
PLANE_m7me = 12
PLANE_m9f8 = 9
PLANE_m9e7 = 3
PLANE_ARG = $(if $(PLANE_$*),--plane $(PLANE_$*))
MISSION_m4range = range
MISSION_m4convoy = 1-02
MISSION_m4truck = range
MISSION_m4train = range
MISSION_m4tanks = 4-02
MISSION_m4cannon = 4-02
MISSION_m5flak = range
MISSION_m5men = range
MISSION_m5dense = 2-01
MISSION_m5fire = range
MISSION_m5edge = range
MISSION_m5own = 4-00
MISSION_m5boats = 3-02
MISSION_m9river = 3-02
MISSION_m5front = 4-01
MISSION_m5patrol = 4-02
TEST_MISSION = $(B)/missions/$(or $(MISSION_$*),$(MISSION)).bin
vice-test: $(patsubst %,$(B)/vice-test-%,$(VICE_TESTS))
$(B)/vice-test-%: test/%.rec $(B)/stuka64.prg $(B)/stuka64_host missions aircraft fighters FORCE
	$(B)/stuka64_host --mission $(TEST_MISSION) $(PLANE_ARG) --ticks $(TICKS_$*) --input $< --every 10 --screen $@.host.scr > $@.host.txt
	$(DRIVE) --mission $(TEST_MISSION) $(PLANE_ARG) --ticks $(TICKS_$*) --input $< --every 10 --screen $@.vice.scr --shot $@.png $(IMG) > $@.vice.txt
	cmp $@.host.txt $@.vice.txt
	$(PYTHON) tools/sameram.py $@.host.scr $@.vice.scr $(TEST_MISSION)
	@echo "vice-test $*: simulation and screens are the same as on the host"

# what the recordings above never reach
$(B)/cov/host: $(HOST_C) $(HDR)
	@mkdir -p $(B)/cov
	$(CC) $(CFLAGS_HOST) -O0 --coverage -o $@ $(HOST_C)
coverage: $(B)/cov/host missions
	$(PYTHON) tools/coverage.py $(B)/cov $< $(foreach t,$(VICE_TESTS),test/$(t).rec:$(B)/missions/$(or $(MISSION_$(t)),$(MISSION)).bin:$(TICKS_$(t)):$(PLANE_$(t)))

# every pixel of the view for all fine-scroll offsets, in 4 VICEs at once
CHECK_PARTS = $(foreach k,0 1 2 3,$(B)/check-view-$(k))
check-view: $(CHECK_PARTS)
$(B)/check-view-%: $(B)/stuka64.prg FORCE
	$(PYTHON) tools/checkview.py --part $*/4 $(B)/stuka64.prg $(B)/stuka64.lbl $(B)/missions/$(MISSION).bin

# in real time: a late tick saves drawing, as for a player
PROFILES = m3 $(filter m4% m5flak m5men m5dense m5own m5boats m5chain m5front m7%,$(VICE_TESTS))
profile: $(patsubst %,$(B)/profile-%,$(PROFILES))
$(B)/profile-%: test/%.rec $(B)/stuka64.prg missions aircraft fighters FORCE
	@$(DRIVE) --mission $(TEST_MISSION) $(PLANE_ARG) --ticks $(TICKS_$*) --input $< --profile $(IMG) > $@.txt
	@echo "$*: `head -1 $@.txt`"

clean:
	rm -rf $(B)

# from LOAD to the menu: picture, music, bar, times, a 1581's way, NTSC
vice-boot: $(B)/stuka64.d64
	$(PYTHON) tools/boottest.py $< $(B)

# plays from the disk image, with the emulated drive
vice-disk: $(B)/stuka64.d64 $(B)/stuka64_host
	$(PYTHON) tools/disktest.py $< $(B)/stuka64.prg $(B)/stuka64.lbl game/simstate.h $(B)

# every file through the loader on each type of drive; a 1581 gets the KERNAL
vice-load: $(B)/stuka64.d64
	$(PYTHON) tools/loadtest.py $< $(B)/stuka64.lbl $(B)/disk 1541 1542 1571

# what the SID plays: the notes of the tunes, the effects beside the PC's
# (from a disk without the boot program, whose music would be recorded, too)
$(B)/sound.d64: $(B)/stuka64.prg $(DISK_FILES) tools/mkdisk.py
	$(PYTHON) tools/mkdisk.py $@ $(B)/stuka64.prg $(filter-out %/game %/pic,$(DISK_FILES))
soundcheck: $(B)/sound.d64
	$(PYTHON) tools/tunecheck.py $< $(B)/stuka64.lbl $(B)
	$(PYTHON) tools/sfxcheck.py $< $(B)/stuka64.lbl $(B)

.PHONY: release aircraft fighters fightcheck gauntcheck vice-boot vice-disk vice-load soundcheck coverage aimcheck vehcheck flakcheck tapcheck feelcheck missions check-view FORCE all prg d64 run test c64check vice-test profile clean
.SECONDARY: $(patsubst %,$(B)/missions/%.dump,$(MISSIONS))
.DELETE_ON_ERROR:
