# STUKA64 – Commodore 64 port plan

This plan describes how to port **Stuka** (the C89 + raylib game in this
repository) to the **PAL Commodore 64** as **stuka64**. The port uses the
cc65 toolchain (`cc65`, `ca65`, `ld65`; `cl65` V2.18 is installed). Game
logic is C89. Rendering, interrupts and every loop that runs each tick are
6502 assembly.

The PC game is the reference for the rules, the flight feel, the missions,
the units, the campaign and the sounds. `stukaIMPLEMENTATION.md` describes
it; numbers below that come from it are marked "PC".

The plan follows the practices of three earlier ports by the same author.
§2 lists what is taken from each.

| Reference port | What it is | Most useful for Stuka |
|---|---|---|
| `../kops64` | KOPS cave flier: scrolling multicolour char terrain, destructible, split screen, 25 Hz | Scrolling char playfield, raster split with a fixed HUD, craters in dynamic chars, KERNAL-off memory map, cc65 cost lessons |
| `../melee64` | UQM SuperMelee: hires chars + sprites, 25 Hz, races loaded from disk | Host build with a fake VIC-II, bit-exact checks of C against 6502 in VICE, fuzzing, disk loading, packing |
| `../skortsi64` | Scorched Earth clone: bitmap terrain, SID effects, AI | SID effect driver, keyboard scan without the KERNAL, boot loader with a picture, code-size handling, PAL check |

> **Status (2026-12-22):** M0–M10 are done (§20–§30). `c64/stuka64.d64` holds
> the whole campaign. Open: tests on real hardware (§15.5, §30).

---

## 0. Decisions at a glance

| Item | Decision |
|---|---|
| Machine | Stock **PAL** C64 (6510 at 985 248 Hz, 312 lines × 63 cycles = 19 656 cycles per frame), joystick in port 2, 1541 drive. NTSC gets a message and stops |
| Where | `c64/` in this repository, so the converters read `data/` directly and the missions stay in step with the PC game |
| Language | Strict C89 game code: `gcc -std=c89 -pedantic-errors` clean (host build) and cc65 clean. Hot code in ca65 |
| Tick | **25 Hz** (every 2nd PAL frame); the PC runs at 30 Hz. Interrupts, SID and input run at 50 Hz |
| Playfield | Multicolour **character mode**, smooth scrolling on both axes, double-buffered screens, redrawn in full every tick |
| Scale | **1 world pixel = 1 hires pixel**, the same as the PC. Terrain is in multicolour pixels (2×1 world px). Mission coordinates carry over unchanged |
| Aircraft | Hardware sprites (hires, 24×21). Player: two sprites, body and detail, 32 headings × upright/inverted. Up to 6 fighters: one sprite each, 2–7, shared with explosions (no multiplexer, §27) |
| Ground units | Static structures are characters in the terrain. Vehicles, soldiers, bullets and bombs are soft sprites in per-tick overlay characters |
| HUD | 3 text rows under the view: instruments, status and messages, and a map strip of the whole mission |
| Missions | Converted offline from `data/missions/*.txt` into binary files, one per mission, loaded from disk |
| Sound | SID: engine/siren, guns, explosions. Music only in menus, as on the PC |
| Loading | **Own fast loader** (drive code, about 1300 B/s) with the KERNAL as fallback (§14.4, §28) |
| Replays | **Not in the game.** No demo mode. Test input is fed from outside: by the host build, and in VICE by a script over the binary monitor (§5.6, §15.2) |
| Output | `stuka64.d64`: a small boot program with a loading picture, the packed game, mission files, sprite sets and briefings |
| Licence | GPLv3-or-later, as Stuka. Triplane-derived code keeps its notice (flight model, lead aiming) |

---

## 1. Scope

### 1.1 What the PC game is

About 12 000 lines of C89 (`src/`). It has a fixed 30 Hz deterministic
simulation and a 320×200 256-colour framebuffer. The world is 5 200–9 000 px
wide and 1 024 px high; terrain lies only in the bottom 256 rows. The game
has:

- 13 player aircraft (Ju 87B-2/G-1/D-5, Bf 109, Fw 190, Me 262) and
  6 Soviet types (I-16, Yak-1, La-5, La-7, Yak-3, Il-2);
- 30 unit types (structures, vehicles, trains, barges, guns), infantry
  with gun crews, and AA guns that lead their target;
- a dive-bombing model: brakes, Vne, g-blackout, auto pull-out, the siren
  and the crew panic it causes, the bomb crutch, propeller strike, bomb
  camera;
- G-1 armour faces (front, top and rear) and penetration falloff;
- fighters with an AIM_*-style state machine, the rear gunner, scrambles,
  escorts and the Il-2;
- 14 missions (training, 1-01 … 5-03 and the range) in 6 chapters, with
  objectives and events, briefings and debriefings;
- high scores, options, replays and an attract mode.

### 1.2 What the port keeps, cuts and drops

| Area | stuka64 v1 |
|---|---|
| Campaign | All 6 chapters and 13 campaign missions, plus the range. Mission data is converted, not rewritten. Per-mission C64 overrides only where pools overflow (§7.4) |
| Player aircraft | **All 13**, as on the PC. Each type is a file on disk with its sprites, its data row and its gun data, loaded for the sortie (§7.3) |
| Enemy and escort aircraft | All six Soviet types and every German type as escort, loaded per mission the same way |
| Dive model | All of it: brakes, Vne damage, blackout, auto pull-out, siren panic, crutch, propeller strike, release-altitude blast, bomb camera, aiming aid |
| Units | All 30 types. Pools are smaller (§6) |
| Effects | Fewer and simpler: char-based fire, smoke and flak puffs; explosions as sprites where free |
| Display | 304×160 world view instead of 320×184. No full-resolution mode, no F10 |
| Replays, demo mode | **Not in the game.** Input recordings exist only in the host build and the VICE test tools (§5.6, §15) |
| Options | Difficulty, auto pull-out, aiming aid, music on/off, all missions open. No key rebinding, no volume steps |
| Saving | Progress, options and high scores in one file on the game disk (§13.3) |
| Music | Menus and debriefings only, as on the PC |
| Dropped | Full-res mode, key rebinding, the F1 overlay over any state (the pause menu shows the keys instead), sample playback, PNG screenshots |

---

## 2. Practices taken from the reference ports

| # | Practice | From | In stuka64 |
|---|---|---|---|
| 1 | **Prove the display first.** M1 is a tech demo of the scroll, the raster split and the full redraw, with raster-bar timing and a pixel-exact check against the level data | kops64 M1, `check_m1.py` | M1 (§16), `tools/check_view.py` |
| 2 | **The C is the reference.** Each hot routine has a C version used on the host and a 6502 version on the C64. VICE runs must match the host bit for bit (simulation checksum, render hash) | melee64 §5.2, §6 `vice-bench`, `vice-rchk` | §15.3 |
| 3 | **Display seam and fake VIC-II.** The game reaches the VIC only through `display.h`. On the host a C89 fake VIC renders frames, so the whole game, display code included, runs in `make test` | melee64 §5.1 (`display.h`, `vicii.c`) | `c64/display.h`, `vicii.c` copied from melee64 (same author, GPL) |
| 4 | **Full redraw each tick** of a char playfield into the back buffer. Overlays then vanish by themselves, so no restore lists are needed | kops64 §3.3 | §4.9 |
| 5 | **Dynamic chars for craters**, with an erosion-table fallback when the pool is empty and garbage collection when idle | kops64 §4.2 | §4.7 |
| 6 | **KERNAL and BASIC off in flight.** Own IRQ and NMI vectors. Code (HICODE) and sprites go under the ROMs and under I/O. The KERNAL is banked back in only to load or save | kops64 §21, skortsi64 §4.2, melee64 §3 | §8 |
| 7 | **KERNAL disk access saves and clears `$0200–$03FF`** and the zero page, then restores them. Old game data there made the KERNAL serial code hang | melee64 §11.1 | `disk.s` (KERNAL fallback and saving; the fast loader needs no KERNAL) |
| 8 | **cc65 rules.** `--static-locals`, `-Ors` (inlining cost 1.6 KB in kops64). Structure-of-arrays indexed by `unsigned char`. No `long`, `/` or `%` in per-tick code. No recursion (use a queue). Per-tick loops and HUD number formatting in asm (a 5-digit C `hud_num` cost 10 k cycles) | kops64 §6, §17, §20; skortsi64 §9 | §9 |
| 9 | **cc65 ignores `volatile`.** Hardware reads after a store and waits on IRQ-set flags go in assembly | melee64 §5.2 | `input.s`, `irq.s` |
| 10 | **Watch unsigned promotion.** `uchar * uchar` and `int` mixed with `uchar` compute unsigned: cast where a result can be negative | skortsi64 §9 | code review rule, host fuzz |
| 11 | **Fail on any assembler or linker warning** (`tools/strict.sh`). "jmp (abs) across page border" was a crash | melee64 §6 | Makefile |
| 12 | **Timed IRQ code is page-aligned** with link-time `.assert`s against page-crossing branches. Raster polls wait for `$D012 >= line`, never `=` | kops64 §3.2 | `irq.s`, `cfg/stuka64.cfg` |
| 13 | **`chkasm`**: every constant the asm copies from C (struct offsets, flags) is compared with cc65's own layout | melee64 `tools/chkasm.py` | `make chkasm` |
| 14 | **Fuzz and sanitizers on the host.** Random missions with random or AI input. Each run twice, must repeat step for step. ASan and UBSan builds | melee64 `test_fuzz`, `make sanitize` | §15.1 |
| 15 | **Drive and read the C64 from outside**: the VICE monitor reads RAM (labels from `ld65 -Ln`). VICE can't drive a joystick headless, and `-keybuf` needs the KERNAL, which is off; so a script writes all recorded input, menus too, into the game over the binary monitor, and no test code is in the game | kops64 §15, §18 | §15.2 |
| 16 | **Measure, don't guess.** Phase timings (here taken from outside, by the VICE monitor). Raster bars in a debug build. A table of peak and late ticks per scenario in this document. The game slows down rather than skipping ticks | kops64 §18–§23, melee64 §7.4 | §10, §15.4 |
| 17 | **SID driver:** `sfx(id)` writes one request byte (atomic, no `sei` that would delay a timed IRQ). The driver runs in the bottom IRQ. After the release it stops the oscillator (waveform off, frequency 0), because a 6581 leaks a running oscillator | kops64 §24, skortsi64 README | §12 |
| 18 | **Music player without zero page** (self-modified pointers), menus only, effects borrow voices | kops64 §26, skortsi64 README | §12.3 |
| 19 | **PAL check at boot**: count raster lines (last line `$137` on PAL), print "needs a PAL C64" otherwise | skortsi64 README, melee64 §3 | `boot` |
| 20 | **Boot program with a loading picture and progress bar.** No sprite bar (sprite DMA plus badlines made the KERNAL miss bits). Here the boot also installs the fast loader and loads the game with it | skortsi64 README | §14.3, §14.4 |
| 21 | **Pack the program** (Exomizer `sfx sys`, or melee64's `pack.py`) and check the unpacked result byte for byte in VICE | skortsi64, melee64 `vice-pack` | §14.3 |
| 22 | **"READY – PRESS FIRE" after a slow load**, so a mission never starts while nobody is watching | melee64 §4 | §13 |
| 23 | **Converters validate and preview.** Each mission converts to a file plus a PNG preview. Limits (chars, pools, memory) are checked at build time, not on the C64 | kops64 §13 | §7 |
| 24 | **Re-check the code-size budget** after the early milestones, before porting everything | skortsi64 §13 | §9, §16 |
| 25 | **The plan doubles as the log.** Each milestone adds an "as built" section with measured numbers and the changes from the plan | all three | §20 onward, once work starts |
| 26 | **Python tools run with `-I`**; use `/usr/bin/python3` if the `python3` on `PATH` lacks Pillow | kops64 §13 | Makefile `PYTHON ?= /usr/bin/python3 -I` |

---

## 3. Target and toolchain

| Item | Choice |
|---|---|
| Machine | Commodore 64, **PAL**. 50 frames/s; one tick = 2 frames = 39 312 cycles |
| Toolchain | cc65 2.18 (`cl65`, `ca65`, `ld65`), as installed. Nothing newer is needed |
| Emulator | VICE `x64sc -pal` (cycle exact). Warp mode, `-limitcycles`, `-exitscreenshot`, `-binarymonitor`, `-sounddev wav` |
| Disk image | `c1541` from VICE |
| Packer | Exomizer 3 (not on `PATH` here: build it from source as skortsi64's README describes; `../kops64/external/exomizer` holds a built Exomizer 2), or melee64's own `tools/pack.py` |
| Host | gcc or clang, C89, for the host build and tests. Python 3 with Pillow for the converters |

**PAL only.** Raster line numbers, cycle budgets, the 25 Hz tick and SID
frequencies (`reg = Hz × 17.03`) are PAL values. The boot program measures
the last raster line and stops on NTSC with a message, as skortsi64 does.

---

## 4. Screen design

### 4.1 Layout and raster split

```
 line  ~51 ┌──────────────────────────────────────┐
           │ VIEW: matrix rows 0..19 (160 lines)  │  multicolour chars, 38 columns
           │ XSCROLL/YSCROLL from the camera      │  sprites: player, 6 others
           │ sky colour bands by raster           │
 line ~211 ├──────────────────────────────────────┤  blank gap (invalid mode ECM+BMM),
           │ gap, about 8 lines                   │  re-syncs the rows below
 line ~219 ├──────────────────────────────────────┤
           │ HUD row 1: SPD ALT DIVE THR FUEL     │  hires chars, own font charset,
           │ HUD row 2: ordnance, ammo, damage,   │  fixed YSCROLL/XSCROLL
           │            messages                  │
           │ HUD row 3: mission map strip         │
 line ~243 └──────────────────────────────────────┘
```

- This is kops64's 1P layout (§23 there): a scrolled view, a blank gap,
  then a fixed region. kops64 proved the gap technique pixel-exact for all
  64 fine-scroll combinations (`dejitter_write`, raster-synced CIA timer).
  Reuse `irq.s` from kops64 and change only the line constants (the
  `irq_layout(ofs)` mechanism moves the gap in multiples of 8 lines with
  unchanged badline timing).
- The gap IRQ switches the HUD rows to hires text (`$D016` MCM off) and to
  the font charset (`$D018`).
- The view is **304 × 160** world pixels (PC: 320 × 184). The smaller
  height matters in dives: see the camera in §5.3 and the map strip in
  §4.8.
- Exact line numbers are settled in M1 and written into §20.

### 4.2 Scale and coordinates

- World units are the PC's: 1 unit = 1 world pixel = 1 hires pixel.
  Positions keep 8 fraction bits (16.8, §5.2). Mission x coordinates,
  heights, sprite sizes (a Ju 87 is 40×17 px, a T-34 28×11; earlier versions of this
  plan wrongly gave the pivot points as sizes, see §19) and ranges carry
  over **unchanged**.
- Terrain is drawn in multicolour pixels of 2×1 world px, as kops64 does.
  Cells are 8×8 world px (4×8 MC px).
- The world is 1 024 px high = 128 char rows, of which only the bottom
  256 px (32 rows) can hold terrain, as on the PC.

### 4.3 Terrain: a column dictionary of multicolour characters

A 9 000 px mission is 1 125 char columns. A full map of 32 rows would be
36 KB, so the converter stores it compactly:

- **Band.** Per mission the converter finds the rows that hold anything but
  sky or uniform deep soil: the surface, structures (the chimney is 43 px
  tall), towers and trenches. Typically 10–14 rows, at most 16. Rows above
  are sky (char 0 or cloud chars). Rows below the band are one repeated
  soil row.
- **Columns.** Each 8-px-wide strip of the band is a *column*: up to 16
  char codes plus 4 ground heights (one per MC pixel, bytes relative to the
  top of the strip). Identical columns are stored once. The map is then
  **1 byte per char column**, an index into the column table.
  - The estimate is 200–400 unique columns per mission. A column of
    14 rows + 4 heights + 1 flag byte is 19 B, so 1.1 KB of map plus
    4–7.5 KB of columns. Only about 4 KB of columns fits the 8 KB mission
    window (§7.2). The converter must cluster columns down to about
    220, or the column table spills into `$0400–$07FF` (§8). This is
    checked on all missions in M1.
- **Ground height** at x is `col[map[x>>3]].h[(x>>1)&3]`: two lookups, no
  per-pixel array (the PC keeps `ground_y[x]` for 16 000 x). Collision of
  aircraft, bullets, bombs and vehicles with the ground uses this. Water
  and surface types come from a per-column flag byte.
- **Charset** (built by the converter, clustered like kops64 §13 to fit):

  | Codes | Use |
  |---|---|
  | 0 | sky |
  | 1–115 | static terrain, structures and their rubble, airfield scenery (towers, hangars, flags) |
  | 116–119 | smoke, thick to thin (M3) |
  | 120–135 | clouds; animated chars (water surface, fire, flags: their glyphs are rewritten every few ticks) |
  | 136–175 | dynamic chars for craters (40; 56 until M4) |
  | 176–255 | overlay chars (80), one pool for both screen buffers (M4) |

  Each overlay char remembers the last picture that used it. A char is free
  when neither the picture being drawn nor the one on the screen uses it, so
  the shown overlays are never rewritten (§24). Vehicles and soldiers that
  have not changed keep their chars from picture to picture (§24, §25).

### 4.4 Colours

The multicolour char mode gives `$D021` (pixel `%00`), `$D022` (`%01`),
`$D023` (`%10`) and colour RAM (`%11`, colours 0–7 only).

- **Colour RAM is set once per mission** and never written in flight
  (kops64 §3.3: it is single-buffered and would tear when scrolling). It
  holds the mission's surface colour: green for grass, white for snow, and
  so on.
- **Sky gradient** by raster bars: `$D021` changes at character-row
  boundaries according to the camera height (a band table per mission and
  light: day, dawn, dusk). This replaces the PC's dithered sky (as in
  skortsi64 §3.3). Rows with an unchanged colour get no interrupt.
- **Two zones.** Clouds lie at y 200–640 and the ground at 860–910, more
  than one view height (160) apart. A cloud row and a ground row therefore
  never share a raster line, and one raster IRQ at the zone boundary
  switches `$D022/$D023`:
  - cloud zone: light grey and white (clouds use only `%01/%10`);
  - ground zone: the mission's dark soil and light soil/road colours.
  The converter checks the zone rule for every mission.
- **Seasons and light** (summer, autumn, winter, steppe; dawn, dusk) are
  colour sets chosen by the converter from the PC's `palette_season()`
  intent, using the nearest Pepto colours.
- **Palette effects as colour tables.** Each colour gets a darker
  neighbour by luminance:
  - g-blackout: steps all colour registers (sky bands, `$D022/$D023`,
    sprite colours) down the luminance table toward black;
  - hit and explosion flash: the border only (red; grey for a big bomb
    nearby), fading in three ticks (§29).
  Colour RAM can't fade, so at full blackout the IRQ blanks the view
  (`$D011`) instead.

### 4.5 Hardware sprites

| Sprite | Use |
|---|---|
| 0 | Player **detail**: canopy, cross, engine and propeller, undercarriage, in a dark colour. Hires. It is sprite 0 because the lower number is drawn in front |
| 1 | Player **body**, hires, in the aircraft's main colour. Same position and heading as sprite 0. Both are built by the converter from `data/gfx/sprites.spr` with the same Scale2x rotation as the PC loader |
| 2–7 | Fighters, escorts and Il-2s, one sprite each, from 7 down; explosions and fires take what is left, from 2 up. No multiplexer (M7, §27) |

- **Player frames.** 32 headings (11.25°) of body and of detail are
  stored: 64 frames, 4 KB. The mirrored aircraft (rolled) needs no frames
  of its own: at heading θ it is the stored frame for −θ flipped top to
  bottom, which only reverses the order of the 21 rows.
  - An unrolled aircraft shows the stored frames directly, by pointer.
  - A rolled one is copied, row order reversed, into a small buffer: two
    sprites × two screen buffers = 256 B. About 1.5 k cycles (estimate),
    only on ticks where the heading frame or the roll changes.
  - The stored frames lie in RAM under I/O, so the copy runs with I/O
    banked out. The IRQ must save `$01`, bank I/O in and restore it.
  - The converter makes every frame symmetric about the pivot row (row 10
    of 0–20), so a roll does not make the aircraft jump.
- **Fallback**: if M2 shows a problem, drop sprite 0. Nothing else depends
  on it. The aiming mark and the bomb-camera bomb are overlay chars.
- Fighters are hires, one colour (Soviet green, German grey, white for two
  ticks after a hit), 15–25 px long, always upright (a heading on the left
  half uses the mirrored shape), at most four types per mission (§7.3).
  With one or two types in a mission they have 32 headings (2 KB each), with
  three or four they have 16 (1 KB each).
- Explosions: 8 multicolour frames, yellow/orange/red (`$D025/$D026`).
- Ground explosions sit on the same raster lines, so at most 3–4 show at
  once. The rest fall back to char explosions (§4.6).
- With at most 6 fighters in the air, 8 hardware sprites are enough, so
  the planned multiplexer was left out: it would have brought more
  explosions during big air fights, and a risk for the timed gap IRQ.
- Sprites never reach into the gap: below y = 137 of the view they are held
  back, and left out when they are almost below it.

### 4.6 Soft sprites in overlay characters

Everything small on or near the ground is drawn into the back buffer each
tick, into overlay chars (kops64 §3.3, melee64 §7.2):

- copy the glyph under the object into a free overlay char, OR in the
  object's pixels from a pre-shifted table (4 MC alignments), and write
  the overlay code into the screen cell;
- an object over plain sky uses a pre-built "object on sky" char, as
  kops64's static bullet chars do: one screen write.

| Object | Size (world px) | Notes |
|---|---|---|
| Vehicles (tanks, trucks, bowser, trains, barges) | 9–23 wide | 2–4 cells. About 900 cycles each (melee64's measure) |
| Soldiers | 2×7 | 1 MC px wide. Cheap |
| Bullets, tracers, shells | 1–2 px | About 150–400 cycles each |
| Bombs | 3×1, 5×2 | As bullets |
| Flak puffs, smoke, dust, sparks | char-sized | Pre-drawn puff chars, char-aligned |
| Small explosions, ground fire | char-sized | Animated chars (glyphs rewritten in place) |
| Labels RICOCHET / HIT / KILL | text | Chars from the HUD font, copied as overlays |

When the overlay chars run out, drop the least important objects first:
smoke, then debris, then distant soldiers.

As built in M4, vehicles keep their finished characters from tick to tick
and share them with others of the same type (§24).

### 4.7 Destruction: craters, rubble, wrecks

- **Structures** are characters, stamped into their columns by the
  converter. Each structure unit stores its column range and the column
  ids of its destroyed (rubble) form, which the converter also makes.
  Destroying it swaps the map bytes: a few writes.
- **Craters** copy the column on write. The column is copied into a
  dynamic column (pool of about 48). The touched chars get dynamic chars
  (pool of 56), and the crater mask is ANDed in. The 4 ground heights are
  lowered. Stamps are pre-shifted per MC alignment, in sizes for
  SC 50 … SC 1000 and shells.
- **When a pool is empty**, use kops64's erosion table:
  `erode[char][quadrant]` gives the nearest static char with that quadrant
  cleared. Destruction never fails; it only gets coarser.
- **Garbage collection**: one dynamic char per idle tick. A dynamic char
  that equals a static one, or is empty, is replaced and freed.
- **Runway craters** stop scrambles and the player's landing, as on the PC.
  The take-off-run check reads the column flags.
- **Vehicle wrecks** stay overlays: a picture that does not change costs
  only its writes into the screen, about 350 cycles (§24).
- Craters cost about 3–6 k cycles. Do at most one stamp half per tick
  (kops64 §20).

### 4.8 HUD and map strip

- Three rows of 38 hires characters with a hand-made font (the PC's 3×5
  font looks too small; use an 8×8 font in the C64 style). Only the first
  64 codes of the font charset are used, so the rest of that 2 KB holds
  other data (§8).
- Row 1: `SPD 420 ALT 2400 DIVE 80° THR ▮▮▮ FUEL ▮▮▮▮`.
- Row 2: ordnance and ammunition, damage flags (ENG, FIRE, LEAK, GNR in
  their PC colours via colour RAM), warnings (PULL UP, BRAKE), and short messages.
- Row 3: **map strip** or news. The whole mission width in 38 chars, about
  200–240 px per char. It shows home, targets (red), guns (yellow),
  fighters (red, ours blue), and the player. This replaces the PC's edge markers
  and keeps targets in sight during dives in the shorter view. A slice of
  4 units is looked at per visit. The mission's messages take its place,
  page by page, about 3 s each (M6; no scrolling).
- **Digits are formatted in assembly** and written only when a value
  changed, one field per tick at most (kops64 §17, skortsi64's HUD went
  from 64.7 k to 7.6 k cycles in asm).

### 4.9 Rendering pipeline per tick

1. Camera from the player (or the bomb camera). Fine scroll =
   `7 - (cam & 7)` per axis.
2. View rows: above the band → sky char or cloud chars (sparse cloud
   list, at most 3 on screen). In the band → copy from the column table.
   Below → the soil row. This is an unrolled asm copy, one self-modified
   source pointer per column, like kops64's `render.s`.
3. Overlays: vehicles, soldiers, projectiles, puffs, in priority order.
4. Sprites: fighters, then explosions and fires, then the player.
5. Set `flip_req`. The bottom IRQ flips `$D018` and the pending scroll and
   sprite values together at the next vertical blank, so one frame always
   uses one consistent set (kops64 §3.3).

Estimate: 38 × 20 cells ≈ 9–10 k cycles for step 2 (kops64 measured
119 cycles per column for 12 rows).

---

## 5. Simulation

### 5.1 Tick and rescaling

The PC simulates at 30 Hz; stuka64 at 25 Hz. All per-tick constants are
rescaled by `tools/gentables.py`, which reads `data/planes.txt` and
`data/units.txt`:

| Quantity | Factor (25 Hz from 30 Hz) |
|---|---|
| Distances per tick (speeds, bullet speeds) | × 6/5 |
| Changes per tick (thrust, gravity along the path) | × 36/25 |
| Per-tick drag fractions `k` | `1 − (1 − k)^(6/5)` |
| Turn rates per tick | × 6/5 |
| Timers in ticks (reloads, fuses, panic, scramble delays) | × 5/6, rounded |

The kops64 lessons (§17 there):

- A coarser tick changes trajectories even with rescaled constants. In
  kops64, moving by `v_new` overshot free fall by 8 %, and the fix was a
  position step of `v_new − Δv/3`. Here the step is 1.2 PC ticks: use a
  position step of `v_new − Δv/2` and confirm it with the feel check
  below. (M2: it was not needed; see §22.)
- Keep the integer truncation that the original relies on, so slow
  things still come to rest. In kops64, `v -= v>>6` alone never stopped
  a ship.

**Feel check** (`make feelcheck`). A Python replica of the C64 flight step
(`tools/flightsim.py`, as kops64's `shipsim.py`) and the host build are
compared with the PC's `stuka_headless --trace` on these measures:

| Measure | Tolerance |
|---|---|
| Take-off run length, level top speed for each aircraft | ± 3 % |
| Terminal speed in a 90° dive, brakes out (must stay below Vne) and brakes in (must pass Vne) | ± 3 % |
| Altitude lost in the automatic pull-out from 600 km/h | ± 5 % |
| Stall speed, turn circle diameter | ± 5 % |
| Bomb fall time from 400 px, BK 3.7 shell range | ± 3 % |

### 5.2 Number formats

cc65 handles 8- and 16-bit numbers well. 32-bit `long` is a slow library
call, so the PC's `s32` everywhere becomes:

| Quantity | PC | stuka64 |
|---|---|---|
| Position x, y | 24.8 in `s32` | 16.8: 16-bit pixel + 8-bit fraction, three byte arrays (SoA) |
| Heading | 1/256 degree (0…92 159) | 16-bit binary angle (65 536 per circle). High byte = 256 steps; sprite frame = high byte >> 3 |
| Airspeed | `s32` speed units | `u16`, same units × 6/5 |
| vx, vy | 24.8 per tick | 8.8 signed per tick |
| sin/cos | table, 14-bit | 256-entry signed Q7 table (cos via offset), from `tools/gentables.py` |
| Mass terms `x / mass` | division per tick | reciprocal `256·k / mass`, recomputed only when the load changes (a bomb drops, ammo is used, fuel crosses a step) |
| Drag `v²·cd` | multiply | quarter-square multiply tables (1 KB, melee64 `math_c64.s`) |
| Distances | `isqrt` | octagonal `max + min/2` (kops64, skortsi64) |
| Lead aiming | three iterations of flight time | two iterations; flight time from a reciprocal table of the shell speed |
| Score | `long` | `long`, but only touched on events, never per tick |

### 5.3 Flight model on the 6502

`flight_step` is the PC `flight.c` step, in asm, for the player and the
fighters (shared code, as on the PC). Kept: thrust with propeller fade,
drag, brakes, gravity along the path, control authority from speed, the
g-limited turn rate, the g-load felt by the pilot (its sign and amber
negative g), the stall drop, low-speed sink, ground roll, the tail coming
up, wheel brakes, landing and crash rules, and the Vne damage.

**Camera.** The PC rules apply: look-ahead, the aircraft at the top of the
view in steep dives, the ground at the bottom of the view in low level
flight, the bomb camera after a high release, and shake (by fine-scroll
offset). With 160 lines instead of 184 the dive look-ahead is retuned in
M2. The map strip shows the targets below the view.

### 5.4 Weapons and ballistics

- Bullets, bombs and shells share one asm stepper: 8.8 velocity, gravity
  per type, ground test by column height, unit hit boxes from a per-type
  table. Bullets that move more than 4 px per tick get a midpoint test, so
  they don't pass through thin targets (kops64 §4.1).
- Kept from the PC: the bomb order and its mass changes, the crutch swing,
  the propeller strike, the self-blast below the safe altitude, blast
  falloff (one radius table per bomb type), armour faces and penetration
  falloff, the BK 3.7 recoil and nose kick, burn-out after 16 PC ticks
  (13 here), ricochets as a visible tracer.
- `predict_impact` and `predict_shot` for the aiming aid run every 4th tick
  only and draw one overlay mark.

### 5.5 Units, AA, infantry, fighters, gunner

The whole mission is simulated, not only the view: a tank column far away
must still reach the river and fail the mission. Work is spread over ticks
(level of detail):

| System | Rate | Notes |
|---|---|---|
| Ground units | Units within 400 px of the camera every tick. Others half each tick with a doubled step | Deterministic: the split depends only on the tick number and the unit index |
| Units sorted by x | Insertion-sorted, kept sorted | Window scans for blast, AA range, infantry and drawing |
| AA guns | A gun re-aims every 4th tick (staggered). Fires on its own reload timer | The PC's `aa_error()` from a table; crews required as on the PC |
| Infantry | Every 2nd tick; panic checks every 4th | Soldiers beyond 300 px from the camera only walk |
| Fighters | They move every tick, turn and accelerate every 2nd, and think every 4th, taking turns (M7, §27) | At most 6 airborne at once. A wave waits until there is room |
| Gunner | Every 4th tick | |
| Ground war (§6.4 PC) | Targeting every 8th tick | Uses the same x-sorted window |
| Events and objectives | Every 4th tick; on unit death at once | |

The AI state machines (fighter AIM_* states, escort slot keeping, Il-2
strike runs, scrambles) are in assembly from the start, with C references
on the host.

### 5.6 Random numbers, determinism, replays

- One 16-bit xorshift generator for the simulation (skortsi64 §5.3).
  Visual noise uses a second generator or SID voice 3 noise when voice 3
  is idle. As on the PC, visual effects never advance the simulation's
  generator.
- The simulation is deterministic, and that is what the tests rely on.
  **The game itself has no replays, no recording and no demo mode.**
- All simulation input passes through one place. Once per tick,
  `tick_input` (in `irq.s`, ends at the label `tick_input_done`) copies the stick as it is
  at that moment (§37) and the IRQ's latched fire button and keys
  into `in_bits` (stick and fire) and `in_presses` (fire presses since the
  last tick, 0–2, for the double tap, §11.1). Nothing else in the
  simulation reads the hardware.
- **Recordings live outside the game.** A recording is the mission id, the
  aircraft, the options that matter and one event per change of
  `in_bits`/`in_presses` (the PC replay format, in binary). It is used by:
  - the host build, which reads it through `input_host.c` (and the PC's
    `tests/*.script` format) instead of a joystick;
  - `tools/vicedrive.py` in VICE (§15.2), which writes it into the game's
    input variables.
- **Simulation state is listed once.** `simstate.h` names every
  simulation variable in a fixed order (an X-macro). The host computes its
  checksum over that list. `vicedrive.py` reads the same variables from
  C64 RAM by their labels and computes the same checksum. No checksum code
  is in the C64 game.
- Recordings are made with the host build from scripts, or by recording
  a VICE session's input (`vicedrive.py --record`, which reads
  `in_bits`/`in_presses` at each stop).

---

## 6. Pools

| Pool | PC | stuka64 | Notes |
|---|---|---|---|
| Units | 256 | 64 | Structures, vehicles, train cars, guns. The largest missions have 31 object lines; columns (`count=`) and trains expand them. The converter checks each mission |
| Soldiers | 160 | 48 | Riflemen and gun crews |
| Projectiles | 512 | 32 | 14 for the player's guns, 12 for enemy fire, 6 bombs, so flak can't starve the player's guns |
| Effects | 600 | 24 | Most PC effects become chars or sprites with a lifetime |
| Fighters | 16 | 6 airborne | A wave waits as an event that has not fired yet |
| Clouds | 64 | 24 | Per mission |
| Dynamic columns / chars | – | 48 / 56 | §4.7 |

All pools are structure-of-arrays with `unsigned char` indices and free
lists (kops64 §6: the PC's round-robin reuse overwrote live objects when it
wrapped).

---

## 7. Mission data and the converter

### 7.1 `tools/mkmission.py`

It reads `data/missions/<id>.txt`, `data/units.txt`, `data/planes.txt` and
`data/gfx/sprites.spr`, and runs the PC's terrain generation (`world.c`:
profile, surfaces, trees, trenches, old craters, airfield scenery). It runs
it in C through the host build, so the result is exactly the PC's ground.
Then:

1. **Render the strip** at world resolution, with structures and scenery
   stamped in (intact and destroyed forms).
2. **Downscale** to 2×1 MC pixels, keeping thin features (kops64's majority
   vote with priorities: structure > solid > water > sky).
3. **Map to the 4 colour roles** (§4.4) per season and light.
4. **Make chars and columns**: cut into 8×8 cells, deduplicate, cluster
   down to the budget. The clustering is weighted so that solid against
   empty errors count 4× (collision shape before looks), then build the
   column table.
5. **Objects**: expand columns, trains and squads; sort by x; assign
   structure column ranges and their rubble columns.
6. **Objectives, events and messages** become small tables and screen-code
   strings. Event spawns are object records.
7. **Check limits**:
   - pools (§6);
   - chars ≤ 120;
   - unique columns;
   - mission file ≤ its memory window (§8);
   - the cloud/ground zone rule (§4.4);
   - the runway and the start position;
   - every target reachable by bombs (not under another structure).
8. **Emit** `build/missions/<id>.prg` and `build/missions/<id>.png`, a
   preview of the converted terrain, for visual checks.

Briefings (`data/briefings/*.txt`) are wrapped to 38 columns, converted to
screen codes and written as separate files. The campaign (`campaign.txt`)
becomes a table in the program; chapter intros and the ending are files.

### 7.2 Mission file format (sketch)

| Part | Size (estimate) |
|---|---|
| Header: width, band rows, start, home runway, season and light colours, sky band table, fail line, time limit | 64 B |
| Column map, 1 byte per 8 px | ≤ 1 125 B (9 000 px) |
| Charset, codes 1–135 | ≤ 1 080 B |
| Object list (8 B each), event table, objectives | ≤ 1 KB |
| Strings (messages, objective texts) | ≤ 600 B |
| Column table: chars + 4 heights + flags per unique column | the rest: about 4.3 KB (about 220 columns of 19 B) |

The converter fails the build when the sum passes the window. Files are
packed with `tools/pack.py` (melee64's format) and unpacked in place on
load; the header as built is described in `tools/mkmission.py`.

### 7.3 Aircraft files on disk

Every aircraft type is loaded from disk when a sortie needs it, like
melee64's races (§11 there). The engine holds only what all types share:
the flight step, the gun types (MG 17, MG 131, MG FF, MG 151/20, MK 108,
BK 3.7: a resident table of about 100 B), bombs, the gunner, and the
fighter AI's states. Everything that makes a type different is data, as on
the PC, where `planes.txt` already drives it:

- flight numbers (power, vprop, mass, drag, brake drag, turn, stall, Vne,
  fuel, hit points), rescaled to 25 Hz by `gentables.py`;
- weapons: `gun`, `gun2`, `rear`, `centre`, `wings` and `rack`;
- flags: `siren`, dive brakes, `ground_att` (the Me 262 stands level on its
  nose wheel), engine sound (piston or jet), AI `tactic` (turn, boom,
  ground);
- name, briefing note (`player_plane_notes` on the PC) and points.

| File | Content | Size |
|---|---|---|
| `A-<type>` (13 player types) | Data row (about 48 B) + 64 sprite frames: 32 headings × body and detail (§4.5) | about 4.1 KB, about 2.5 KB packed |
| `s1`–`s5`: the enemies and escorts of a mission together, in five combinations (M7, §27) | The pictures of 1, 2 or 4 types. Their numbers (142 B per type) are in the mission file | 4 KB, 0.6–1.5 KB packed |
| `AIRCRAFT` | Index: type ids, names, notes, file names. Loaded with the briefing, for choosing an aircraft | about 900 B |
| (in the program) | Explosions, aiming mark | about 1 KB |

- **Loading.** The KERNAL's `LOAD` can't write under I/O, since it would
  write to the VIC and SID registers. So the player file (`a00`–`a12`,
  §26) is unpacked in the mission's window at `$A000` and its frames are
  copied to `$D000` with all RAM mapped, as kops64 does with its ship
  sprites (§21, §25 there); then the mission loads into the window. The
  pictures of enemies and escorts come last. They belong to `$E000–$EFFF`,
  where the start-up code still is, so they wait packed in the hidden
  screen and behind that code (§27).
- **When.** Aircraft and mission load when the aircraft is confirmed. The
  aircraft is skipped if it is already in memory from the last sortie.
- **Hooks, only if needed.** If a type ever needs behaviour that the data
  can't express, its file may carry a small code part with a hook table
  (melee64's `b64_race_ops`), linked for one fixed slot (512 B in HICODE).
  The PC code shows no such case today. Gun recoil, the BK 3.7 pod mass,
  the siren and the Il-2's strike runs are all driven by data and gun type.
- A mission uses at most four enemy and escort types; the converter checks
  this. Today only 4-00 needs four (Bf 109G-6, Il-2, La-5, Yak-1); every
  other mission has one or two, or none.

### 7.4 C64 overrides

If a mission doesn't fit, a small file `c64/missions/<id>.c64` lists the
changes: drop or thin squads, shorten a column, move an object. It is
documented next to the result. The PC mission files stay the single
source.

---

## 8. Memory map

cc65 `c64` target with a custom linker config `c64/cfg/stuka64.cfg`. BASIC
ROM is off. The KERNAL is off in flight and banked in for disk access
(practice 6). VIC bank 3 (`$C000–$FFFF`).

| Address | Size | Contents |
|---|---|---|
| `$0002–$00FF` | – | cc65 zero page (about 26 B), asm pointers and scratch |
| `$0100–$01B7` | 184 B | Flight arrays (segment PAGE1, §39), 4 B free |
| `$01B8–$01FF` | 72 B | 6502 stack: 27 B used in flight |
| `$0200–$03FF` | 512 B | KERNAL work area. In flight: row states, vehicle arrays, dust (segment PAGE2, full). Saved and cleared around disk loads (practice 7) |
| `$0400–$07FF` | 1 KB | Flight BSS (pool arrays): segment LOWBSS, full |
| `$0801–$9CFF` | 37 KB | Program: code, RODATA, BSS (§32) |
| `$9D00–$9FBF` | 704 B | In flight: the soldiers' and the fires' arrays (segment FLIGHT). Between missions: the menu's third part, cc65's library (§32) |
| `$9FC0–$9FFF` | 64 B | C stack (17 B used; `--static-locals`), only for the menu |
| `$A000–$BFFF` | 8 KB | **Mission file** (§7.2), loaded per mission. Between missions: the menu, a file of its own, with the code that starts a mission (§26) |
| `$C000–$C3FF` | 1 KB | Screen A (+ sprite pointers) |
| `$C400–$C7FF` | 1 KB | Screen B (+ sprite pointers). In the menu: the save file (`$C400`) and the menu's variables (`$C580`) |
| `$C800–$CFFF` | 2 KB | Playfield charset (codes 0–135 come from the mission file). Until a mission starts: the menu's second part with the music player, the tunes and the high scores (§29) |
| `$D000–$DFFF` | 4 KB | RAM under I/O: player aircraft sprites (32 body + 32 detail frames, pointers 64–127), copied in with all RAM mapped (§7.3) |
| `$E000–$EFFF` | 4 KB | RAM under KERNAL: enemy/escort sets, two of 32 headings or four of 16 (pointers 128–191). Between missions the briefing file, then the start-up code of a mission (segment START), which has run before the sets are needed |
| `$F000–$F2FF` | 768 B | 8 explosion frames (512 B), the flip buffer for the rolled player (256 B) (pointers 192–203) |
| `$F300–$F77F` | 1.1 KB | HICODE1: camera, crater cutting (M5). An aircraft hook (§7.3) would have to take 512 B of it |
| `$F780–$F7FF` | 128 B | The home flag's two sprites (pointers 222, 223; §31) |
| `$F800–$F9FF` | 512 B | HUD font (codes 0–63 of the charset at `$F800`) |
| `$FA00–$FFF9` | 1.5 KB | HICODE2: projectiles, maths (M5) |

This is the starting point. kops64 moved things around in four milestones
before it settled (§20, §21, §25 there), and stuka64 should expect the same:

- if code doesn't fit, all missions use 16-heading fighter sets and HICODE
  grows by up to 2 KB (4-00 still needs its 4 KB, or an override);
- a mission may need more than 8 KB: the column table can then spill into
  `$0400–$07FF`;
- `make prg` prints free bytes per area (melee64's `prginfo.py`).

---

## 9. Code size: the main risk

skortsi64's first estimate was 40–60 KB of cc65 code for a 112 KB x86
program, and it needed all the measures below. Stuka's PC code is larger,
so the port must be a **rewrite for the C64, not a recompile**:

1. **No runtime parsing.** No INI reader, no `planes.txt`/`units.txt`
   parsing, no text replays. Everything is converted to tables offline
   (§7).
2. **Drop PC-only features**: full-res mode, rebinding, PNG, the PC menu
   layout code.
3. **Assembly for every per-tick loop.** It is faster and also smaller
   than cc65 output (skortsi64 freed 9.1 KB by moving code to asm).
4. **cc65 settings:** `-Ors --static-locals`. Hot globals in zero page.
   `unsigned char` loop counters. Arrays per field, not arrays of structs
   (skortsi64: much smaller code for `array[i]` than for struct fields).
5. **HICODE** under the KERNAL for flight-only code, loaded once at start.
6. **Menu overlay.** (Planned as a last resort; after the re-check in M3 it
   is part of the plan, §23.) The title, options, high-score, campaign-map and chapter-intro screens
   become one overlay. It is loaded into the mission window (`$A000`) while
   no mission is loaded. The briefing's map strip then comes from a small
   per-mission summary in the overlay. This costs one extra load after
   each mission.
7. **Re-check after M3** (flight, bombs, terrain) and again after M5 (§25), as
   skortsi64 did after its milestone 4.

| Part | Budget |
|---|---|
| IRQ, raster split, input, disk, SID driver, music player | 4 KB |
| Render, overlays, craters, HUD output (asm) | 6 KB |
| Flight, projectiles, collision (asm) | 4 KB |
| Units, AA, infantry, gunner, fighters, AI (C + asm) | 10 KB |
| Missions: objectives, events, results, scoring | 3 KB |
| Menus, briefing, debriefing, campaign, options, high scores, save | 7 KB |
| Tables (trig, multiply, unit and plane data) | 4 KB |
| **Total** | **38 KB**, against about 41 KB of code space |

---

## 10. CPU budget

One tick is 39 312 cycles. Badlines take about 2 k of that in char mode and
the IRQs about 3 k. Estimates for a busy moment (player strafing a column
under fire, two fighters up):

| Work per tick | Cycles (estimate) |
|---|---|
| View redraw (38 × 20) | 9.5 k |
| Overlays: 6 vehicles, 12 soldiers, 10 projectiles, puffs | 9 k |
| Player flight, ground and hit tests | 2 k |
| Fighters: 2 (measured in M7: 4.6 k; up to 6: 11.5 k) | 4 k |
| Units (LOD, §5.5) | 3 k |
| AA aiming and firing | 2 k |
| Infantry | 1.5 k |
| HUD fields, map strip share | 1 k |
| IRQs, SFX | 3 k (in the IRQ, outside the tick) |
| Events, objectives, camera | 1.5 k |
| **Total** | **about 36.5 k ≈ 93 %** |

This is too tight to trust. The rules:

- Measure from M1 on, with raster bars (debug build) and `vicedrive.py --profile` (§15.4), which report peak
  and late ticks per test scenario (kops64's table form).
- **Never skip a tick**: a late tick is shown at the next vertical
  blank (melee64 §7.2). Since M4 the next tick starts at once and mostly
  catches up, so one late tick does not slow the game (§24). Since M5 a
  picture is left out when the game is a whole tick behind, never two in a
  row; only when that is not enough does the game slow down (§25).
- Reduce work in this order when needed:
  1. cap overlays at 24;
  2. units further out every 4th tick;
  3. fewer soldiers drawn;
  4. a view of 19 rows;
  5. as the last fallback, 16.7 Hz (a 3-frame tick, with the constants
     rescaled again).

---

## 11. Input

The joystick in port 2 uses CIA 1 port A lines PA0–PA4, which are also the
keyboard's column lines 0–4. A pressed key in those columns would read as
phantom input. **In flight, the game reads only keys in columns 5–7**, which
the joystick never pulls:

| Column | Keys |
|---|---|
| 5 | `+` `P` `L` `-` `.` `:` `@` `,` |
| 6 | `£` `*` `;` `HOME` `RSHIFT` `=` `↑` `/` |
| 7 | `1` `←` `CTRL` `2` `SPACE` `C=` `Q` `RUN/STOP` |

| Action | Joystick (port 2) | Keyboard (flight) |
|---|---|---|
| Pull up / push (controls version 2, as on the PC) | down / up | |
| Roll upright / inverted | left / right | |
| Guns, cannon | fire | |
| Bomb (centreline, then wings) | **double tap** fire (§11.1), or a second button (POTX) if present | `SPACE` |
| Dive brakes; wheel brakes on the ground | automatic brakes option (§11.1) | `C=` |
| Throttle up / down | | `+` / `-` |
| Aiming mark on/off | | `1` |
| Pause | | `RUN/STOP` |
| Leave the mission (in the pause, or after its end) | | `Q` |

- The scan runs in the IRQ without the KERNAL (skortsi64 §8). Joystick and
  key reads follow a store, so they are asm (practice 9).
- Menus use the joystick or the cursor keys, `RETURN`/`SPACE`, and
  `RUN/STOP`/`DEL` for back (kops64 §25). There the full matrix is scanned,
  but only while the joystick is idle (melee64 §8).
- Port 1 is not supported in flight: it shares the keyboard's row lines.

### 11.1 One-button bomb release

A dive attack needs a release at an exact moment: the altitude decides the
hit. So the scheme must not delay the release, and it must not cost the
guns their quick response. The candidates considered:

| Scheme | How it works | For | Against |
|---|---|---|---|
| **A. Dive context** | In a steep dive (nose 45° or more below the horizon, upright or inverted) with ordnance aboard, a fire press releases the next bomb. Otherwise fire is the guns | This is how the real Ju 87 was flown: the button on the stick released the bomb and started the automatic pull-out. No timing delay, no extra movement | No guns in a steep dive while bombs remain. Fighter-bombers in a shallow glide (under 45°) can't drop with it |
| **B. Fire + flick** | Hold fire, then push the stick sideways: bomb. Without fire held, left/right rolls as usual | Exact timing (the moment of the flick), works in any attitude, guns work everywhere | A chord: guns fire while it is held (a few rounds). Flicking before pressing fire rolls the aircraft instead |
| C. Tap or hold | A press shorter than 6 frames is a bomb; guns start after 6 frames held | Simple | Guns respond 0.12 s late; short bursts drop bombs by mistake |
| D. Double tap | A second press within 0.3 s releases a bomb | Exact on the second press | The first press fires the guns; hard to do under stress |
| E. Weapon select | A gesture switches between guns and bombs; fire uses the selected one; the HUD shows which | No ambiguity | Mode errors; an extra step before every dive |

**Chosen (2026-12-22): D, double tap.** A double tap of fire releases the
next bomb: centreline first, then the wing bombs, in the PC's order.

- **First press.** It fires the guns at once, as a normal press does. The
  guns never wait for a possible second press.
- **Second press.** A press that starts within **7 ticks (0.28 s)** of the
  start of the previous press releases one bomb, on the tick it is seen.
  That is at most one tick (40 ms) after the press. The second press fires
  no guns, even if it is held. A third quick press starts a new pair: it
  is guns again.
- **No ordnance aboard, or on the ground.** A double tap is only two gun
  bursts.
- **Deterministic.** The 50 Hz input IRQ counts fire presses between
  ticks (0, 1 or 2+). The tick decides the double tap from these counts
  and the tick number only, never from frame timing. Test recordings
  store the count, so host and C64 runs stay exact. Two presses in
  one tick count as a double tap.
- **Feedback.** The HUD ordnance field flashes on a release, with the
  bomb-release sound.
- `SPACE` and a second fire button (POTX) always release a bomb with a
  single press.
- **Risk:** fast tapping for short gun bursts with bombs aboard drops
  bombs. The window is a constant to tune in M3; 6–8 ticks is the expected
  range. If that is not enough, accept a double tap only when the first
  press was short (under 4 ticks).

One-button play also needs the dive brakes. An **automatic brakes** option
extends them when the nose passes 50° down with bombs aboard (types with
brakes only). The automatic pull-out already retracts them, as on the PC.
Throttle stays on `+`/`-` (decided: it is changed rarely, so the keyboard
is fine).

Options menu: *Bomb release*: `double tap` (default) / `keys only`, and
*Auto brakes*: on/off (on for Easy). Tests:

- host scripts: the 1-01 airfield dive and a Fw 190 F-8 glide attack,
  released by double tap; a gun-only strafing run with fast taps (one
  tap per 10 ticks) that must drop no bombs; double taps that straddle a
  tick boundary;
- in M3, by hand in VICE with a real joystick.

---

## 12. Sound

### 12.1 Voices

| Voice | Use |
|---|---|
| 1 | **Engine** loop: pulse, pitch from the throttle (the PC's constant-speed propeller: 0.88× to 1.37×), sputter when damaged. Replaced by the **siren** in a B-2 dive (pitch and volume from speed), and the siren gives the engine back when it stops |
| 2 | Guns: MG 17 and MG 151 bursts (noise), BK 3.7 (low noise + pitch drop), the rear gunner, AA guns nearby |
| 3 | Explosions (with the low-pass filter sweep), flak bursts, hits, bomb release; the **bomb whistle** (falling pitch), the warning horn, the air-raid siren |

- Priorities per effect. A new effect replaces a lower one (skortsi64 §7).
- Distance falloff becomes the choice of ADSR sustain level and of
  skipping far sounds. The SID has no per-voice volume.
- Stereo pan is dropped.

### 12.2 Driver

- `sfx(id)` writes a request byte; the driver runs at 50 Hz in the bottom
  IRQ (practice 17).
- Effects are short tables of frames, written by hand in `game/sfx.s`:
  waveform, AD/SR, start pitch, sweep.
- Checked by recording VICE audio (`make soundcheck`) and comparing length,
  loudness and brightness with the PC sound.

### 12.3 Music (menus and debriefings only)

| Tune | PC source | SID version |
|---|---|---|
| Title, menus, briefings: Stuka-Lied | `data/music/stukalied.mod` (sampled recording; public domain per `data/CREDITS.txt`) | Arranged by hand for 3 voices from the melody (the MOD holds a recording, not notes) |
| Debriefing, success: Haydn's "Gott erhalte" | `GERMANY.MID` | `tools/mid2sid.py`: lead, bass and drums, after kops64's `s3m2sid.py` and melee64's `mod2sid.py` |
| Debriefing, failure or killed: "Ich hatt' einen Kameraden" | `ichhatt.mid` | `tools/mid2sid.py` |

- As built (§29): an own player without zero page. The Stuka-Lied is a
  written score (`c64/data/stukalied64.txt`); `tools/mktunes.py` makes the
  other two from the MIDI files.
- The music goes on during fast loads and stops for loads with the KERNAL.
- Music is off in flight, as on the PC.

---

## 13. Menus, flow and saving

### 13.1 Screens

Full-screen hires text in the HUD font:

```
boot (PAL check, picture, fast loader, load) → title
  ├ campaign list → chapter intro → briefing → loading (5–6 s) → flight
  │                             flight → debriefing → initials → campaign list
  ├ high scores
  ├ options
  └ how to fly
```

- **The mission loads after the briefing**, when the aircraft is chosen:
  5.5 s with the fast loader, 27 s with the KERNAL. Loading while the
  briefing is read was planned, but the menu's code lies where the mission
  goes, and 5.5 s do not need it (§28).
- **Free flight** is not a screen of its own: the range stands at the end of
  the campaign list, and the option "all missions open" opens the rest.
- **Restart (R on the PC).** The column table and charset are never
  written in flight: craters and rubble change only the map bytes, the
  object state and the dynamic pools. A restart therefore needs only the
  1.1 KB map and the object list again. Keep a copy of them if memory
  allows (decide in M6); otherwise a restart reloads the mission file.
- The briefing shows title, date, aircraft (left/right to change, as on
  the PC), loadout, the map strip, objectives and the text.
- The debriefing shows the PC's list: objectives, flight time, targets,
  units, soldiers, bombs and accuracy, hits taken, the score breakdown.
  The music matches the result.

### 13.2 Options

Difficulty (normal, easy), automatic pull-out, aiming aid at take-off,
music on/off, all missions open. The PC's rules for Easy
(flak error × 1.5, fighter spread × 1.5, damage × 2/3) apply.

### 13.3 Saving

- One file, `SAVE`, on the game disk: progress (best
  result per mission), options, and five high scores per mission with
  initials. 369 B (`game/save.h`).
- Written after the initials screen and on leaving the options, with the
  KERNAL. The old file is scratched first; `@0:` has a well-known bug in
  the 1541.
- A write-protected disk or a write error shows a message, and the game
  goes on without saving.
- None of the reference ports saves, so this was new work. `make vice-disk`
  writes, restarts and reads back, also on a 1581 and a protected disk.

---

## 14. Source layout and build

### 14.1 Layout

```
c64/
  Makefile               host tests, C64 build, VICE checks, d64
  cfg/stuka64.cfg        ld65 memory config (§8); IRQCODE page-aligned
  boot/                  the boot program and its linker config (§30)
  display.h              display seam (melee64 §5.1)
  display_c64.c  display_host.c  vicii.c/.h   C64 and fake VIC-II
  game/
    main_c64.c main_host.c   entry points
    game.c          tick order, camera, results          (← src/game.c, main.c)
    player.c        controls, dive logic, damage          (← player.c)
    flight.c        C reference of the flight step        (← flight.c)
    weapons.c       ordnance rules, events                (← weapons.c)
    units.c         units, routes, trains, ground war     (← units.c)
    aa.c infantry.c gunner.c fighters.c airfield.c        (← same names)
    mission.c       mission file, objectives, events      (← mission.c, campaign.c)
    menu.c screens.c  text screens                        (← menu.c, screens.c)
    save.c          disk save (KERNAL)                    (← save.c)
    simstate.h      the simulation variables, for test checksums
    sound.c         sfx ids, engine/siren control         (← audio.c)
    tables.h        generated
    irq.s           raster split, sky bands, zones, flip (from kops64 irq.s)
    render.s        view copy, overlays, HUD output
    terrain.s       column lookups, ground height, crater stamps, dyn pools
    flight.s proj.s units.s  per-tick kernels (C references in the .c files)
    input.s sid.s music.s math.s
    disk.s          disk_load(): fast loader, KERNAL fallback, save
    loader.s drive.s  fast loader: C64 side and drive code (§14.4)
  host/
    input_host.c replay.c   recordings and scripts (host build only)
  tools/
    gentables.py    rescaled constants, trig, multiply tables (§5)
    mkmission.py    mission converter (§7)
    mksprites64.py  player and fighter sprite sets from data/gfx/sprites.spr
    mkfont.py       HUD font
    mktunes.py      the three tunes: a written score and two MIDI files (§29)
    flakcheck.py fightcheck.py gauntcheck.py   danger against the PC (§29)
    tunecheck.py sfxcheck.py   what the SID plays, recorded in VICE
    flightsim.py    replica of the C64 flight step for the feel check
    check_view.py   pixel-exact view check in VICE (as kops64 check_m1.py)
    vicedrive.py    VICE binary-monitor driver: input, checksums, timings
    vicebench.sh    VICE runs, checksums (as melee64)
    chkasm.py chkdata.py prginfo.py strict.sh mkd64.sh
  test_*.c          host tests
```

### 14.2 Make targets

| Target | Does |
|---|---|
| `make test` | Host unit tests, scripted host flights, a short fuzz run, `chkasm`, `c64check` (every source compiles with cc65) |
| `make sanitize`, `make fuzz` | ASan/UBSan builds; long random runs |
| `make data` | Converters: missions, sprites, font, tables, sfx, music |
| `make prg` | `stuka64.prg`, the HICODE file, the free-space report |
| `make d64` | Packed program, boot loader, all files, `chkdata` |
| `make run` | `x64sc -pal` with the d64 and the label file |
| `make vice-test` | Headless boot, screenshot |
| `make vice-bench` / `vice-rchk` | A recording played in VICE by `vicedrive.py`: simulation checksum / render hash against the host |
| `make vice-boot` | From LOAD to the menu: picture, music, bar, times; the KERNAL's way; the message on NTSC (§30) |
| `make release` | All checks, then `c64/stuka64.d64` |
| `make vice-disk` | Plays from the disk image with the emulated drive: menu, two missions, results, a disk error (§26) |
| `make vice-load` | Loads every file with the fast loader on emulated 1541 and 1571 drives and compares it with the source; times each load |
| `make check-view` | Pixel-exact view check |
| `make coverage` | Lines of the C references that no recording reaches: there the assembly is not compared with anything (§25) |
| `make feelcheck` | Flight measures against the PC (§5.1) |
| `make flakcheck`, `fightcheck`, `gauntcheck` | Guns, air fights and whole missions against the PC's own code: damage, hits, losses (§25, §27, §29) |
| `make soundcheck` | Records the SID in VICE: are the notes of the tunes there, and how do the effects compare with the PC's recordings (§29) |

The generated data (`c64/data/`) is committed, and so is the release
`c64/stuka64.d64` for players, as melee64 does. A build then needs no
converter run unless `data/` changes.

### 14.3 Disk

| File | Content |
|---|---|
| `STUKA64` | Boot: PAL check, loading picture (Koala, made from `picsource/`), progress bar, music while loading |
| `STUKA64 GAME` | The packed program |
| `STUKA64 HI` | HICODE, loaded once at start |
| `M0-01` … `M5-03`, `MRANGE` | Mission files (packed) |
| `B0-01` …, `C0` … `C5`, `END` | Briefings, chapter intros, the ending |
| `AIRCRAFT`, `A-JU87B2` … `A-ME262A2`, `E-I16` … `E-FW190D9` | Aircraft index, player and enemy/escort aircraft (§7.3) |
| `STUKA64 SAVE` | Created on the first save |

As built in M8 (§28), the names are short: `STUKA64`, `MENU`, `START`,
`HELP`, `SAVE`, `M0-01`…, `B0-01`…, `A00`–`A12`, `S1`–`S5`. The briefing files
hold the chapter's introduction and the ending as well. Since M10 `STUKA64` is
the boot program, and `PIC`, `GAME` and `MENU2` have joined; 507 of 664 blocks are
used.

### 14.4 Fast loader

*(The plan. §28 tells what was built: an own loader, one bit per clock edge.)*

With the KERNAL a 1541 reads about 380 B/s: the game (about 100 blocks
packed) takes about 70 s, and each sortie's mission plus aircraft another
20–25 s. A fast loader cuts that to a few seconds per sortie.

- **How it works.** The boot program uploads a small drive program into
  the 1541's RAM (`M-W`, then `M-E`). The drive reads the file's sectors
  itself, following the track/sector chain, and sends the bytes 2 bits at
  a time over the CLK and DATA lines.
  - The transfer is **handshaked**: the C64 acknowledges each byte or
    group, so badlines, sprite DMA and the music IRQ can't break it.
  - It is slower than a cycle-timed transfer that needs the screen off,
    but the briefing stays on screen and the music plays.
- **Which loader.** Check first whether an existing open loader fits:
  Krill's loader, Spindle, Sparkle or Bitfire. It needs:
  - a licence compatible with GPLv3;
  - ca65 source, or a binary with a documented call;
  - a handshaked mode;
  - use of only the RAM areas §8 leaves free.

  If none fits, write a small loader for the 1541 only (about 1 KB of
  C64 code plus about 600 B of drive code). The choice is made at the
  start of M8.
- **One interface.** `disk_load(name, dest)` exists from M6 with the
  KERNAL behind it. The fast loader replaces it in M8 without changes
  elsewhere.
- **No KERNAL needed.** The fast loader runs with the KERNAL banked out,
  so the save and restore of `$0200–$03FF` (practice 7) is only needed
  on the fallback path. It can also store under I/O (`$01 = $34` while
  storing), so the player's sprites load straight to `$D000`, with no
  staging at `$E000` (§7.3).
- **Unpacking.** Files stay packed on the disk and unpack after the load
  (or while loading, if the chosen loader supports it).
- **Drives.** 1541, 1541-II and 1571 (in 1541 mode) run the drive code.
  The 1541 Ultimate and Pi1541 emulate a 1541 and should work too. For
  the 1581, SD2IEC and others, the drive is detected by reading its ROM
  (`M-R`), and the game uses the KERNAL fallback with the READY prompt.
- **Saving** (§13.3) still uses the KERNAL. Any KERNAL disk command leaves
  the drive in its ROM loop, so the drive code is uploaded again after a
  save.
- **Tests.** `make vice-load` (§14.2): every file through the fast loader
  on emulated 1541 and 1571 drives with true drive emulation, compared
  byte for byte with its source and timed. A run with drive type 1581
  must take the fallback path. Then real hardware in M10.

---

## 15. Testing and verification

### 15.1 Host (fast, every change)

- **Unit tests** that port the PC suites' ideas (`tests/test_flight.c`,
  `tests/test_game.c`):
  - flight invariants (brakes keep the dive under Vne, the stall speed, the
    g-load sign);
  - armour faces and penetration against the T-34 and KV-1;
  - `aa_error`, the gunner cone, siren panic, crews returning;
  - crater pools and the erosion fallback;
  - objectives and every event trigger;
  - the save file round trip.
- **Scripted flights**: the PC's `tests/*.script` format, read by the host
  build. The ones that carry over (dive bomb, airfield dive, strafe convoy,
  G-1 tank, gunner defends, tanks reach river, runway overrun) must reach
  the same outcome as on the PC. Not the same numbers: the tick rate
  differs.
- **Fuzz**: random missions with random or AI input. Each run twice must
  repeat step for step; the state is checked every step (positions in the
  world, pools consistent, no unit in two lists).
- **Sanitizers**: ASan and UBSan over all of the above.

### 15.2 VICE

- `vice-test`: boot to the title, screenshot.
- **`tools/vicedrive.py`** drives a test from outside, over VICE's binary
  monitor (`-binarymonitor`, VICE 3.10 is installed). It:
  1. starts the disk and writes recorded menu input that picks the mission and the
     aircraft through the normal menus;
  2. sets a checkpoint on `tick_input_done` (§5.6). At each stop it writes the
     recording's `in_bits` and `in_presses` for that tick, then lets the
     C64 run on. The emulation is paused while stopped, so the C64's
     timing is not changed;
  3. reads `simstate.h`'s variables at chosen ticks for the checksum, and
     screen memory or a screenshot where a test wants them.

  The game contains nothing for this but the `tick_input_done` label. Use true
  drive emulation (`-drive8truedrive`), so the fast loader runs as on real
  hardware.
- `check-view`: camera pinned at known fine offsets, screenshot compared
  pixel for pixel with the view rendered from the mission file, for all
  8×8 scroll combinations (kops64 `check_m1`). Run after any change to
  `irq.s`, sprites or layout.
- Audio: record WAV for the effect and music checks.
- Load and unpack: `vice-pack` compares the unpacked program with the
  original byte for byte (melee64).

### 15.3 Host against C64

- `vice-bench`: `vicedrive.py` plays a recording in VICE; the simulation checksum after
  N ticks must equal the host build's. A checksum every 16 ticks names the
  first tick that differs (melee64 §6).
- `vice-rchk`: the same with a hash of everything the renderer leaves for
  the VIC (both screens, overlay chars, sprite registers and pointers).
- **Any change to an asm kernel must keep both equal**, or change the C
  reference the same way.

### 15.4 Performance

- Phase costs come from outside as well. `vicedrive.py --profile` sets
  checkpoints on the phase labels (render, overlays, flight, units, AA,
  fighters) and reads the elapsed cycles at each (the monitor's
  `stopwatch`; check in M1 which VICE monitor interface exposes it best), over a
  recording. It reports average and worst cost per phase and the late
  ticks. Raster bars (border colour per phase) exist only in a debug
  build (`-DSTUKA_DEBUG`), never in the release.
- Scenarios: cruise, a dive through flak, strafing a column, a dogfight
  with 4 fighters, a train explosion, the heaviest mission (4-02 or 5-03).
- Each milestone records "peak / late ticks of N" per scenario here.

### 15.5 Real hardware (release)

- PAL C64 with a 6581 and with an 8580: raster split, joystick, keys, SID
  by ear, 1541 load times, saving.

---

## 16. Milestones

| # | Milestone | Done when |
|---|---|---|
| **M0** (done, §20) | Toolchain and skeleton | `c64/` with Makefile, linker config, `strict.sh`, the PAL check, `c64check`, host build with the fake VIC-II. `make prg d64 run` boots a screen in VICE |
| **M1** (done, §21) | **Display tech demo** (biggest risk) | Mission 1-01 converted (terrain only). The view scrolls on both axes, driven by an auto-pan and the joystick. Gap and HUD rows, sky bands and the zone split, double buffering, a test sprite. `check-view` pixel-exact for all 64 offsets. Render ≤ 30 % of the tick budget, measured |
| **M2** (done, §22) | Flight | Ju 87B-2 sprite set with body and detail sprites and the row-flip copy for the rolled aircraft (§4.5), checked by eye in VICE; flight step in asm with its C reference, take-off, landing, stall, brakes, Vne, blackout by colour tables, camera rules, HUD digits in asm. `feelcheck` within tolerance |
| **M3** (done, §23) | Bombs and guns | Bombs, crutch, blast, craters with dynamic columns and chars and the erosion fallback, structures to rubble, explosions, auto pull-out, bomb camera, first SFX (engine, siren, guns, explosions). **Code-size re-check** (§9) |
| **M4** (done, §24) | Ground units | Vehicles and trains as overlays, routes, craters stopping columns, armour faces, strafing, the G-1 and its cannon, wrecks stamped. The range mission playable without defences |
| **M5** (done, §25) | Defences | AA guns with lead and flak, infantry and crews, siren panic, the player damage model, mission failure. Second code-size and CPU re-check |
| **M6** (done, §26) | Missions | Converter complete (objects, objectives, events, strings), `disk_load()` with the KERNAL behind it, loading during the briefing, aircraft files (§7.3) with the choice of aircraft on the briefing, one-button release (§11.1), briefing and debriefing screens. Missions 0-01, 1-01, 1-02 and the range playable. `vice-bench` checksum equal to the host |
| **M7** (done, §27) | Air war | Fighters and their AI, gunner, scrambles, waves, escorts, Il-2. Missions through chapter 3 |
| **M8** (done, §28) | Campaign, UI and loading | All missions, all 13 player and 16 enemy/escort aircraft files, campaign list, chapter intros, ending, options, high scores, initials, saving. **The fast loader** behind `disk_load()` (§14.4), with `make vice-load` passing |
| **M9** (done, §29) | Sound and polish | All SFX, the three tunes, palette effects, labels, a balance pass against the PC on every mission |
| **M10** (done but for the hardware, §30) | Release | Boot picture with the fast loader, packing, real hardware tests, `stuka64.d64`, README section, the "as built" notes in this file |

M0–M3 give a flyable dive bomber over real terrain. They prove the screen
design, the 25 Hz budget and the code-size estimate before the content work
starts.

---

## 17. Known simplifications compared to the PC

| PC | stuka64 |
|---|---|
| 30 Hz simulation | 25 Hz, constants rescaled (§5.1) |
| 320×184 view, 256 colours | 304×160, 16 colours, 4 per terrain cell |
| Dithered sky gradient | Raster colour bands |
| 72 rotations of the player, variants with brakes and bombs | 32 headings × upright/inverted; brakes and bombs not drawn on the sprite |
| Pixel-exact terrain collision through a material table | Column heights per MC pixel; structures by hit boxes |
| Craters at pixel precision | MC-pixel stamps, coarser when the pools run out |
| Clouds at two parallax speeds, far parallax hills | Clouds at 1× only. No hills: speed comes first (§36) |
| Up to 256 units, 160 soldiers, 512 projectiles, 600 effects, 16 fighters | 64, 48, 32, 24, 6 (§6) |
| Sampled sounds, mixed in stereo | SID, 3 voices, mono |
| Music from recordings and MIDI renders | 3-voice SID arrangements |
| 13 player aircraft, all in memory | All 13, one loaded from disk per sortie |
| Key rebinding, full-res mode, volume, fullscreen | Dropped |
| Replays: sortie replay on the debriefing, attract mode, `--record`/`--replay` | Not in the game; recordings only in the host build and the VICE test tools |
| Off-screen markers at the view edges | The map strip row |
| Swastika flag on the home field's flagpole (`flag_de`) | Kept, as two sprites (§31) |

---

## 18. Risks and fallbacks

| Risk | Impact | Mitigation |
|---|---|---|
| The gap split is unstable with the multiplexer | Jitter, broken HUD lines | Gone: the fallback, 6 aircraft sprites without a multiplexer, is all it needs (§27) |
| Code does not fit (§9) | Link failure | Asm for loops, HICODE, the menu overlay. Aircraft cost only disk space, never code |
| Double tap misfires (§11.1) | Bombs dropped by fast gun taps, or a release missed | Tune the window (6–8 ticks), optionally require a short first press; `keys only` option; scripted tests |
| CPU over budget in heavy scenes | Slow-down | LOD steps in §10, then 16.7 Hz |
| Missions don't fit 8 KB or the char budget | Converter fails | Cluster harder, use `$0400–$07FF` for columns, C64 overrides (§7.4) |
| Terrain looks poor at 4 colours per cell | Ugly ground | Per-season colour choices, dithered soil chars, hand-tuned colour sets in the converter |
| 1541 load times | Waiting | Solved: 5.5 s per sortie with the fast loader (§28) |
| Fast loader fails on a drive or an emulator | No game | Drive detection; KERNAL fallback always built in; tested on emulated 1541, 1541-II, 1570, 1571 and 1581 |
| The view (160 lines) is too short for dives | Target not visible | Retune the camera, the map strip, the aiming aid; a 21-row view if the budget allows |
| The zone rule fails (a mission with clouds near the ground) | Wrong cloud colours | The converter reports it; move clouds up in the C64 override |
| Joystick 2 phantom keys | Wrong input | Flight keys only in columns 5–7 (§11) |

---

## 19. Decisions and open questions

Decided (2026-12-22):

- **The home field's flag** is kept as on the PC, with the swastika, and marks
  the end of the runway. Built with two sprites, not chars: a char cannot be
  red here (§31). The Soviet fields' flags are part of the terrain.
- **All aircraft** are supported, each loaded from disk with its graphics,
  data and logic when a sortie needs it (§7.3).
- **One-button bomb release** is a double tap of fire (§11.1).
- **Throttle** stays on the keyboard (`+`/`-`): it is not needed often.
  There is no joystick throttle and no landing aid.
- **A fast loader** is part of the game (§14.4).
- **No replays and no demo mode in the game.** Test input comes from
  outside (§5.6, §15.2).
- **The player's aircraft has a second sprite for details** (§4.5), if M2
  confirms that it works. It costs no extra sprite memory.

- **Everything that moves is drawn at 60 % of the PC's size.** The PC's Ju 87
  is 40×17 px and a hardware sprite only 24×21; an earlier version of this
  plan mistook the pivot points for sizes. The player is 24 px long with its
  detail sprite (§4.5), fighters are 15–25 px, a T-34 about 17×7 px. Vehicles,
  trains and parked aircraft shrink too, so the PC's proportions stay.
  Structures, distances, speeds and ranges stay at PC scale. Hit boxes
  follow the drawn size; M4 balances the harder hits (blast radius, bullet
  tolerance) and checks by eye that guns and soldiers are still readable.

No open questions at the moment.

---

*From M0 on, add "Mn notes: as built" sections from §20, as the reference
ports do. Each one gives the sources, measured costs, memory left, and
changes from this plan.*

---

## 20. M0 notes: as built

- `c64/Makefile` calls `cc65`, `ca65` and `ld65` directly, because `cl65`
  writes its `.s` files next to the sources. `tools/strict.sh` fails the
  build on any warning.
- `game/irq.s`: machine set-up, PAL check (the last raster line is `$137`),
  the 50 Hz interrupt, joystick 2, keys from columns 5 and 7 only, the tick
  wait and `tick_input`. An NTSC machine gets a message and stops.
- `$FFFF` must be 0, because the VIC shows it as its idle pattern. The IRQ
  vector is therefore `$00FB`, where a `jmp irq` lies (as KOPS64 does).
- The HUD font comes from the PC's own 3×5 font (`tools/mkfont.py`), with a
  few glyphs drawn by hand.
- The simulation is compared through `game/simstate.h`: a CRC-32 over the
  listed variables, on the host and in C64 memory. `tools/vicedrive.py`
  plays the recordings in `test/*.rec` in VICE; the host plays the same
  files. `make vice-test` compares checksums and both screens.
- `hw_wait_tick` must not loop back to its first instruction: the driver
  has a breakpoint there.

## 21. M1 notes: as built

**Screen.** View on lines 55–214 (matrix rows 0–20), gap 215–226, HUD
227–250 (rows 21–23). The gap code is KOPS64's, moved by 72 lines; the
view uses 24-row mode and the HUD 25-row mode, so all three HUD rows show.

**Colour splits.** Sky bands and the cloud/ground split are one list, made
at load time. Every split lies on the 5th line of a character row, so never
on a badline. The interrupt list and the buffers change together, only at
the end of a 2-frame tick.

**Renderer** (`game/view.s`). The column table holds one array per band row,
so a cell is `lda array,x / sta screen,y`. Sky and deep-soil rows get
`lda #char` patched in. The C reference is `host/view_host.c`.

| Measured in VICE (150–400 ticks) | Cycles | Share of a tick |
|---|---|---|
| `view_draw`, average | 10 541 | 27 % |
| `view_draw`, worst (clouds in view, interrupts included) | 11 434 | 29 % |
| Whole tick with four HUD numbers, worst | 14 779 | 38 % |

**Converter.** `host/pcdump.c` links the PC game's own loader and terrain
generator; `tools/mkmission.py` turns its output into the mission file and
a preview picture (`build/missions/*.png`). All 14 missions convert:
bands of 7–13 rows, 165–220 columns, 4.5–6.2 KB of the 8 KB window. Ground
textures are redrawn as repeating patterns, and slopes become a few ramps:
the PC's random soil pixels would make almost every character unique.
Characters and columns over the limit are merged, cheapest first; cells
with structures count 8 times.

**Checks.** `make -j4 check-view` compares every pixel of the view, gap, HUD
and test sprite with a separate Python renderer, at 223 camera positions:
all 64 fine-scroll offsets and a colour split on every line of the view.
All of it passes on 1-01, and half of it on 5-03 and the range. (The test
sprite went away in M2, so sprites are no longer part of this check.)

**Memory.** Program 11.2 KB with one mission built in (5.4 KB of it); about
27 KB free.

**Changes from the plan and things to know**

- `$D021` colours per light are in `mkmission.py` (`SKIES`, `SEASONS`); only
  the dawn mission has been judged by eye in VICE. A pass over the others
  belongs to M9.
- Water has no colour of its own: it shows the sky colour with light waves.
- Clouds use the first four cloud pictures of a mission for all its clouds.
- The mission is built into the program (`make MISSION=5-03`) until disk
  loading in M6.
- Structures are drawn into the terrain, but their rubble columns, the
  object list and the animated flag are not converted yet.

## 22. M2 notes: as built

**Flight model.** `game/flight64.c` holds the PC's rules (in `flight.s` since M5); the forces, the
contact points and the terrain lookups are assembly (`flight.s`,
`ground.s`, `math.s`), with C references in `host/` that give the same
result bit for bit. Speed, forces and mass keep the PC's units, so
`planes.txt` is used unchanged; only changes per tick are multiplied by
6/5. The PC's position rule needed no correction.

`make feelcheck` runs 14 measures on both models for all 13 aircraft: 182
results, all within tolerance. Level speed differs by 0.1 % at most, dives by
2 %, pull-outs by 0.5 %. Loops are measured from 600 km/h: from 500 km/h a
Ju 87 only just gets over the top, and a tiny difference decides whether it
stalls there.

**Aircraft.** `tools/mkaircraft.py` makes the 32 headings of body and detail
at 60 %. A rolled aircraft is the opposite heading with its rows reversed,
as planned. Dive brakes, bombs and the roll itself are not shown on the
sprite.

**Controls now.** Stick down / up: pull / push (push also brakes on the
ground); left or right: roll over, or turn around when standing; `+`/`-`:
throttle; `C=`: dive brakes and wheel brakes. Trees and buildings are solid,
the airfields' own buildings are not (as on the PC). After a crash the
sortie restarts on the runway.

**Blackout.** Four steps through a table of darker colours, then the view
goes black. Colour RAM does not fade, so grass and trees keep their colour
until then.

| Measured in VICE over a sortie (interrupts included) | Average | Worst |
|---|---|---|
| Whole tick | 24.5 k (62 %) | 39.3 k (100 %, 1 late tick: the restart after a crash) |
| `view_draw` | 11.3 k | 12.0 k |
| `player_tick` (with `flight_step`) | 7.3 k | 18.6 k (restart) |
| `flight_step` | 5.2 k | 9.9 k (touching the ground) |
| `camera_tick` | 2.7 k | 3.8 k |
| `hud_draw` | 2.1 k | 6.0 k (a new message) |

All in C, `flight_step` took 8.3 k on average and 18.3 k at worst.

**Warning for the budget (§10).** The plan allowed 2 k for the player's
flight and 4 k for two fighters. One flight step costs about 5 k, so two
fighters would cost 10 k. Before M7 the rest of `flight_step` and the camera
must become assembly too, or fighters get a simpler step on every second
tick. About 15 k cycles per tick are free for bombs, units and defences.

**Checks.** `make vice-test` plays three recordings (camera pan and crash,
a dive sortie, a landing) and compares checksums and screens with the host.
`make check-view` passes at all 223 positions.

---

## 23. M3 notes: as built

**What works.** Guns, the double tap and SPACE, bombs with crutch and
propeller strike, blast with falloff, self-damage and secondary explosions,
structures that burn and fall to rubble, craters, dust, smoke, the bomb
camera, the automatic pull-out, scoring with the steep dive bonus, damage to
airframe and engine, and the first sounds. `test/m3.rec` shows it in 17 s: a
steep dive, the SC 500 on the hangar, then guns and two SC 50 on the fuel
tanks.

**Weapons.** `proj.s` holds a pool of 32: 26 bullets and 6 bombs. Above the
terrain band a projectile moves in one step, inside it in four, each tested
against the pixels of the characters. Bomb gravity alternates between 21 and
22 to average 21.6. The MG 17, MG 131 and MG FF rules are the PC's, but a
machine gun shows **one tracer for ten rounds, not five**, with twice the
damage at half the rate. That halves the cost of a burst.

**Structures** are part of the terrain's characters. The converter also makes
their rubble (`pcdump.c` draws each mission a second time with everything
destroyed) and stores one column of rubble per character column. Destroying a
structure swaps bytes in the map.

**Craters** are cut one character column per tick from a queue. A changed
column gets one of 48 free column numbers and up to 56 dynamic characters.
When the characters run out, a crater is left out; when the columns run
out, only craters of radius 8 or more still get the last 12. The planned
erosion table was not needed.

**Effects** use sprites 2–5 (explosions, double size for large ones, and
fires). Smoke is four fixed characters that drift with the wind, so a plume
costs no overlay characters.

**Sound** (`sfx.s`): voice 1 engine, voice 2 siren, whistle and stall horn,
voice 3 effects by priority. Checked by recording VICE's output: the engine
at 103 Hz, the siren rising from 246 to 412 Hz in the dive.

**A trap in cc65.** cc65 2.18 treats a comparison, division or right shift
as unsigned as soon as one operand is unsigned, even a `u8`, where C (and the
host) promotes to a signed `int`. With `s16 dx = -3` and `u8 r = 2`,
`dx > r` is true on the C64. Bombs missed on the C64 and hit on the host. The
fix is a cast, `dx > (s16)r`. `tools/signcheck.py` now finds such places with
clang's syntax tree, and `make test` fails on any.

**Tools added.** Recordings can set variables (`! 1 fl_y 400`), so a test can
begin in the air. `tools/firstdiff.py` names the first variable that differs
between host and VICE, `tools/tickcost.py` splits the most expensive ticks
over the functions, `tools/tapcheck.py` tests 12 cases of the release scheme
(§11.1), among them strafing with a tap every 10 ticks.

| Measured in VICE over `m3.rec` (interrupts included) | Average | Worst |
|---|---|---|
| Whole tick | 23.1 k (59 %) | 48.7 k (2 late ticks of 420: two structures explode at once) |
| Firing at the ground | about 34 k | 40 k |
| `view_draw` | 10 k | 11.4 k |
| `fx_draw` with explosions | 1.2 k | 1.8 k |
| One structure destroyed | 4.5 k | |

The first version needed 60 k at worst and had 34 late ticks. The searches
among units, dust, explosions and new projectiles became assembly; craters
and secondary explosions, and the HUD and the slow sounds, take turns on even
and odd ticks; and the HUD waits a turn when something is destroyed.

**Code-size re-check (§9).** The program uses 32 KB of the 38.5 KB below the
mission window; 6.6 KB are free. Still to write, by the budget of §9: units,
defences and fighters 10 KB, missions 3 KB, menus 7 KB, loading, music and
saving 2 KB. So 22 KB are needed. They come from:

| Source | Gain |
|---|---|
| Free now | 6.6 KB |
| Menus as an overlay in the mission window | 7 KB |
| `$0400–$07FF` for pool arrays, HICODE at `$F400` and `$FA00` | 3 KB |
| Font and effect graphics loaded straight to their place, start-up code in the overlay | 1.5 KB |
| C to assembly: `flight64.c`, `player64.c`, `arms64.c`, `camera.c`, `units64.c`, `hud64.c` are 11 KB of C; the parts moved in M3 became about 45 % smaller | 4–5 KB |

That just fits. New per-tick code is therefore written in assembly from the
start, and only rules that run on events are in C.

**Left for later.** The aiming aid (M4), the propeller warning, the HUD shows
only the first gun's rounds, bombs and brakes are not visible on the
aircraft, no map strip yet.

---

## 24. M4 notes: as built

**What works.** All vehicles, trains and boats of all missions drive their
routes and queue behind each other. Craters and the river stop them, or turn
them back on patrol; tanks drive through craters, as on the PC. Guns, bombs and blasts hit them, with the PC's armour for front, rear
and top. The Ju 87 G-1 has its cannon, with RICOCHET, HIT and KILL on the
panel. Wrecks burn and smoke, a locomotive pulls its cars and stops for all
of them when it dies. The program carries the art of its mission's aircraft:
`make MISSION=4-02 run` flies the G-1, `make MISSION=range run` the range.

**Vehicles** (`vehicles.s`, reference `host/vehicles_host.c`) are the first
units of a mission. Guns and parked aircraft are part of the terrain's
characters, like structures. Pictures at 60 % are drawn by hand in
`data/units64.txt` and stored per mission only for the types it uses.

- Movement: every tick; ground height every 4th tick; route, water, slope
  and traffic every 8th. More than a screen away from the view they take
  four steps at once every 4th tick, and think every 16th.
- Hits: `veh_at[]` names the vehicle at each character column, so a shell
  needs one look-up instead of a search.
- Drawing: a finished picture is kept and shared by every vehicle that has
  the same art at the same place within its characters, over the same
  terrain. One new picture costs about 6 k cycles, so there is at most one
  per tick; in a crowd some vehicles lag a few pixels behind.

**The aiming aid** (`aim.c`, `aim.s`) works out the fall of the next bomb, or
of the cannon's shell, four steps per tick, and marks the place with three
dots. RUN/STOP switches it until there is a menu. `tools/aimcheck.py`
compares the mark with real impacts: at most 12 px off plus 4 % of the
height.

**Late ticks.** Three changes keep the pace at 25 Hz:

1. After a late tick the next one starts at once; only its drawing waits for
   the flip. Each picture has its own due time.
2. `in_late` tells the game that the last tick was late. It then puts off
   work that only shows: new vehicle pictures and panel fields. It never
   touches the simulation. The test driver holds it at 0 when it compares
   screens.
3. At most one unit is destroyed per tick. The rest wait in a queue, so a
   bomb on a train sets off one car after the other.

**Cheaper base cost.** `view_draw` leaves sky and deep-soil rows alone when
they already hold the right characters, and rebuilds its copy loop only when
the view moves vertically. The camera is assembly now.

| Measured in VICE (interrupts included) | Average | Worst | Late ticks | Frames lost |
|---|---|---|---|---|
| `m3`, as in §23 (23.1 k, 48.7 k then) | 19.3 k (49 %) | 43.3 k | 3 of 420 | 0 |
| `m4range`: low over tanks and train | 21.7 k | 42.4 k | 4 of 300 | 0 |
| `m4convoy`: nine trucks and tanks in view | 27.2 k | 37.6 k | 0 of 150 | 0 |
| `m4tanks`: mission 4-02, 19 vehicles | 26.8 k | 39.7 k | 1 of 200 | 0 |
| `m4cannon`: the G-1 against tanks | 27.2 k | 43.6 k | 15 of 160 | 0 |
| `m4train`: SC 500 on the train | 26.4 k | 47.5 k | 3 of 200 | 0 |
| `m4truck`: strafing trucks, then a crash | 26.9 k | 50.4 k | 37 of 160 | 4 |

The first version lost 24 to 35 frames in the last two.

**Found by the tests.** `check-view` caught a mistake that no recording had
shown: after a climb into plain sky and back to the same height, terrain
rows were not marked as drawn and could stay on the screen. `make test` now
also runs `aimcheck` and `vehcheck` (every vehicle of all 14 missions for 80 s:
route, river, craters); `make vice-test` plays ten recordings, six of them on
other missions than the built-in one; `make profile` measures seven.

**Code size: tighter than planned.** 1.35 KB are free below the C stack, and
the low pages are full. Of the budget in §9 these resident parts are still
to come: defences, infantry and fighters 7 KB, missions 3 KB, loading, music
and saving 2 KB, together 12 KB (menus are an overlay). The camera became
only 23 % smaller in assembly, not 45 % as assumed in §23, so:

| Source | Gain |
|---|---|
| Free now | 1.3 KB |
| HICODE at `$F400–$F7FF` and `$FA00–$FFF9` | 2.5 KB |
| Font and effect graphics loaded straight to their place, start-up code in the overlay | 1.5 KB |
| C to assembly: 12 KB of C, 25–45 % smaller | 3–5 KB |
| `plane_data[]` of the player's aircraft into the aircraft file | 0.6 KB |
| **Total** | **9–11 KB** |
| Enemy sprites with 16 headings instead of 32 (§8) | + 2 KB |

M5 therefore begins with making room, before the defences are added. If it
does not fit then, the next step is code that is loaded per mission: fighter
AI only for missions with fighters.

**Left for later.** Tanks firing at guns (M6–M8, with missions 4-xx), gun
barrels and crews (M5), parked aircraft taking off (M7), trains started by
events (M6), and the open items of §23 except the aiming aid.

## 25. M5 notes: as built

**What works.** The three anti-aircraft guns (DShK, 61-K, 52-K) lead the
aircraft and turn their barrels. The machine gun fires tracers; the other two
fire shells that burst near the target. Crews serve the guns. A gun with half
its crew fires slower and worse, and one without a crew is silent. Riflemen
shoot at low aircraft. The siren of a steep dive makes soldiers run; bombs and bullets kill
them. The aircraft can lose its airframe, engine, fuel (leak or fire),
controls and gunner. A long fast dive blows a fire out. On the panel the
labels SPD, THR and F show the condition of airframe, engine and tank in
grey, yellow and red. After "MISSION FAILED" a press of fire costs 150 points
and brings the next aircraft; until M6 the mission itself goes on as it was.

**How dangerous the guns are** is compared with the PC by
`tools/flakcheck.py` over the same passes (allowed: 0.6 to 1.6 times):

| | DShK | 61-K | 52-K | Rifles |
|---|---|---|---|---|
| Damage per pass, C64 / PC | 1.06 | 0.92 | 1.00 | 0.81 |

The flight time of the last round is the first guess for the next one, so
one pass of the lead is enough. It is both cheaper and closer to the PC than two
passes from scratch (0.77 for both cannons then).

**Everything per tick is assembly now** except the player's damage and
controls, the weapons' logic and the panel. Each routine has its C reference on the
host. The flight step (`flight.s`), units (`units.s`), impacts (`impact.s`),
guns (`aa.s`), soldiers (`men.s`) and effects (`effects.s`) moved in this
milestone. Seven of the ten C references also compile with cc65: 20.1 KB there against
8.8 KB of assembly (44 %). It varies much: the flight step is only 23 % smaller,
units and soldiers 64 %. Code
under the KERNAL (`himem.s`) is loaded behind the program and copied up
before the BSS is cleared. That gives two limits, and `make prg` prints both:
the C stack above the BSS, and the load images below `$A000`.

**Speed.** The first complete version took nearly twice as long as M4 at the range.
These changes helped most:

1. Bullets and bombs move in 1, 2 or 4 tested steps, by speed. A bomb falls
   2–4 px per tick and does not need four tests.
2. A plain-sky character ends the ground test at once.
3. Enemy rounds test the ground once per tick, not in each step.
4. Soldiers who stand still keep their characters, as vehicles do. A
   character shared with a neighbour works, too.
5. Soldiers and barrels out of view are left out as a whole. Before that
   every one of their dots was tried and rejected, even at 3 000 m.
6. When the game is a whole tick behind, a picture is left out (§10).

| Measured in VICE (interrupts included) | Average | Worst | Pictures left out | Frames lost |
|---|---|---|---|---|
| `m3` (19.3 k in M4, without guns) | 23.8 k (61 %) | 54.0 k | 4 of 420 | 0 |
| `m4range` (21.7 k in M4) | 36.0 k (92 %) | 53.9 k | 9 of 300 | 2 of 600 |
| `m4truck` | 32.3 k | 61.2 k | 13 of 160 | 8 of 320 |
| `m5flak`: along the guns at medium height | 25.8 k | 58.4 k | 33 of 400 | 4 of 800 |
| `m5own`: bombs on a tank column | 36.7 k | 53.5 k | 16 of 120 | 2 of 240 |
| `m5front`: the G-1 against T-34 and KV-1 | 33.7 k | 46.1 k | 0 of 120 | 0 |
| `m5chain`: two fuel tanks at once, then a crash | 30.6 k | 65.6 k | 8 of 150 | 0 |
| `m5dense`: strafing the most crowded place of the campaign (2-01) | 39.1 k (99 %) | 66.1 k | 36 of 240 | 18 of 480 |
| `m5men`: the same at the range | 45.5 k (116 %) | 85.9 k | 93 of 300 | 107 of 600 |

`m5men` is the worst case on purpose: the range has 34 soldiers and 7 crewed
guns within 1 000 px, the campaign at most 23 and 5. The game runs 18 % slow
there, and 4 % slow at the campaign's worst place. So a low attack on a
crowded airfield already uses the whole tick, and fighters (M7) come on top.
M7 has to begin with a measurement of a dogfight over a defended place and
will probably need the list in §10.

**Tests.** `make vice-test` plays 21 recordings. Besides the simulation it
now compares the pixels of both screens every 10 ticks, not only the last
picture. `make coverage` lists the lines of the references that no recording
reaches; 38 of 1 723 are left, mostly guards for full tables. One recording
(`m5fly`, made by `tools/mkflyrec.py`) puts the aircraft into 100 random
states. A recording can set single elements: `! 60 un_hp+12 0`.

**Found by the tests.**

- **A fault of cc65's optimizer.** For `*(u8 *)(0xA000 + n)` in a loop, cc65
  2.18 with `-Ors` stored the low byte of its pointer once, before the loop,
  although the loop changes it. The soldiers stood in wrong places.
  `tools/ptrcheck.py` looks for this pattern in all compiled files, as part
  of `make test`.
- A bomb used the type and dive angle of a wrong projectile, because a helper
  had overwritten X.

**Code size.** 2.2 KB are free below the C stack and 2.1 KB behind the load
images. About 8.5 KB are still to come: fighters and the gunner 3.5 KB,
missions 3 KB, loading, music and saving 2 KB. The sources of space:

| Source | Gain |
|---|---|
| Free now | 2.1 KB |
| C to assembly: `player64.c`, `arms64.c`, `hud64.c`, `view.c`, `crater.c`, `aim.c` and `sound64.c` are 8.5 KB | 4 KB |
| Start-up code (`*_start`, about 2 KB) into the overlay, what does not need the mission | 1.5 KB |
| `plane_data[]` into the aircraft files | 0.6 KB |
| **Total** | **8.2 KB** |
| Enemy sprites with 16 headings instead of 32 (§8) | + 2 KB |

That is just enough, with nothing to spare. The 16-heading fighter sprites
are therefore likely, and fighter code that is loaded only for missions with
fighters stays the next step after that.

**Left for later.** Difficulty EASY for the guns (M8, with the options),
separate sounds for the three guns (M8), a restart with a fresh mission (M6),
and the open items of §23 and §24 except barrels and crews.

---

## 26. M6 notes: as built

All 14 missions are on the disk image and can be chosen, flown, won, lost
and left; a mission's fighters and escorts are skipped by the converter
until M7. `make run` starts the disk image, `make vice-disk` plays through
it.

**Rules** (`game/rules.s`, reference `host/rules_host.c`)

- Objectives name a *tag* by number (0 = all targets). Two counters per tag,
  units that exist and units lost, are updated when a unit arrives or is
  destroyed, so no rule ever looks through the units. Only "stop them before
  x" does: one unit per tick.
- A tick looks at a quarter of the events and at one goal; every 4th tick at
  the end of the mission.
- *Units that arrive later* are in the unit table from the start, but not
  alive and at x = $6000, outside every search window. Their wave number is
  in the vehicle's mode byte. This needs no free slots and no shifting of
  tables in flight.
- The PC's behaviour is kept where it matters: a lost aircraft ends the
  mission as "partial" if the objectives are done, else as "failed", and the
  player may go on with another aircraft; a fresh aircraft standing at home
  fulfils "land".
- The PC's `reach` objective is used by no mission. The converter refuses it.

**Panel.** The third row shows the news, page by page, else the map strip
(§4.8). `1` switches the aiming mark, `RUN/STOP` pauses, `Q` leaves the
mission from the pause or after its end; after a landing, fire does too.

**Files and loading** (`game/disk.s`, `game/unpack.s`, `tools/pack.py`)

- 43 files, 451 of 664 blocks, with the program still unpacked (154 blocks).
  melee64's packer brings a mission from about 7 KB to 2.8–4.5 KB, an
  aircraft from 4.1 to 1.1–1.5 KB. Files end where the KERNAL says they end;
  their last word tells where they begin, and they are unpacked in place.
- The menu (4.2 KB) is a file for the mission's window, and brings the code
  that only runs when a mission starts (2.9 KB), which is copied to `$E000`
  and is given up after that. Together with the aircraft's data this freed
  over 4 KB, more than rules, strip and loader took: 4.3 KB are free below
  the C stack (2.3 KB after M5), 4.2 KB behind the load images (2.1 KB).
- Everything the game clears at the start of a mission it clears itself, so
  the KERNAL may use its zero page and `$0200–$03FF` in between. What must
  survive (the drive, the choice, the aircraft's numbers) is in DATA.
- The debriefing reads the results straight from the finished mission's
  variables, and the objectives' texts from the briefing file.

**Traps found**

- The KERNAL's `RESTOR` does not only set the vectors at `$0314`: it also
  writes its table to `$FD30–$FD4F`, that is, into the RAM under the ROM.
  There lies HICODE2 (the vehicles' movement): the first mission loaded from
  disk crashed after 15 ticks. `disk.s` copies the vectors itself. Direct
  starts in `vicedrive.py` never showed this; the test from the disk did.
- cc65 puts a function's `static` array with contents at the function's
  entry when code and data share a segment, as in the menu file. Such arrays
  must be outside functions there.
- Moving a routine to another segment breaks a fall-through into the next.
- `timeout` in front of `vicedrive.py` leaves the emulator running.

**Tests**

- `make vice-test`: 26 recordings (new: `m6won`, `m6train` with a pause,
  `m6late` with a train arriving and two lost aircraft, `m6stop`, `m6own`),
  simulation and pixels of both screens as on the host. `tools/mkrulerec.py`
  makes the new ones: each target gets a bomb from straight above.
- `make vice-disk`: from the disk image through list, briefing and loading;
  the memory is compared with the files; mission 1-01 with its own aircraft
  and 0-01 with the Me 262 A-2a run to their ends as on the host; results,
  menu again, a file that does not exist.
- `make coverage`: 52 of 1944 reference lines never reached.
- An NTSC machine gets the message from the menu instead of a game.

**Speed.** Rules and strip cost about 700 cycles per tick. Averages are
24.4k (m3) to 40.0k (m5dense); the soldiers' stress test m5men is unchanged
at 46.2k.

**Later.** The briefing's map strip, accuracy in percent and best results
(M8); loading while the briefing is read (with the fast loader, M8); a
packed program (M10).

---

## 27. M7 notes: as built

Fighters, scrambles, waves, escorts, the Il-2 and the rear gunner are in all
missions that have them on the PC.

**Fighters** (`game/fighters.s`, reference `host/fighters_host.c`)

- Six at most, one sprite each. The PC's states are kept: take-off, climb,
  chase, extend, leave, falling, formation, ground strike. A turning
  fighter dives away below the tail after its pass, a diving one climbs, and
  both avoid the rear gunner's cone unless they have committed.
- They move every tick, turn and accelerate every 2nd and think every 4th,
  in turns by their number. Speed and turning are tables per type, 42 steps
  of speed each (`tools/fighters64.py`), so a flight step is a few additions
  and two multiplications instead of the player's flight model.
- *Fighters against fighters* are decided by dice at the PC's rate of hits;
  their tracers are only for show and do no harm. The player's and the
  gunner's rounds, and those that fly at the player, are real projectiles.
- *Scrambles*: after the alarm a parked fighter leaves the unit table and
  takes off, if 224 px of runway are clear and flat. One that is a target
  stays over its field and counts as destroyed when it is shot down.
- *Waves* come 420 px from the player, just out of sight. If there is no
  room for all of them, the event waits.
- *The Il-2* attacks our nearest unit ahead with guns, 23 mm shells and pairs
  of FAB 100, whose fall it works out in advance. Its own gunner shoots back.
- *The gunner* fires bursts with lead at what is in his cone; the damage per
  round and his ammunition come from the aircraft's file (`rear`, `rear_n`).

**Against the PC** (`make fightcheck`, part of `make test`): the same
fights in both programs, 100 of each kind.

| | PC | C64 |
|---|---|---|
| Damage to the Stuka | 911.7 | 753.8 (× 0.83) |
| Shot down by the gunner | 5.34 | 4.68 (× 0.88) |
| Shot down by escorts | 7.00 | 6.54 (× 0.93) |

Two Il-2s cost us 1.7 units in two minutes on the PC, 1.2 here. (Balanced
in M9, with a bug found on the way: §29.)

**Pictures of the enemies**

- Five files `s1`–`s5`, one per combination of types that a mission needs,
  0.6–1.5 KB packed. They are packed as two halves. The first waits in the
  hidden screen, the second at the end of `$E000–$EFFF`, behind the
  start-up code, which may take 3200 B (now 2748). `game_show()` unpacks them
  when that code has done its work, before the first picture.
- Unpacking in place needs 2 bytes more than the data at the end, so the
  second half leaves out its last 8 bytes, which are always 0.

**From C to assembly.** The fighters take 5.6 KB, not the 3 KB of the
estimate. To make room, the player (`player.s`, with guns and bombs), the
panel (`hud.s`), craters, the aiming mark and the engine's sounds became
assembly; their C files are references in `host/` now. Of the C code only
`game.c`, `view_fade()` and `ground_slope()` run during a flight.

**Memory left**: 626 B below the C stack, 754 B behind the load images,
122 + 81 B under the KERNAL, 87 + 32 B low, 1 B zero page. M8 lives in the
menu's window (1.1 KB free, more with a second overlay). The fast loader and
the music need about 2 KB of resident memory. Where it can come from (estimates):

| Measure | Bytes |
|---|---|
| Tables that only the start-up code and the menu read, into those files | + 0.5 KB |
| Large routines of `units.s`, `men.s`, `player.s` tightened | + 0.5 KB |
| Enemy pictures with 16 headings in all missions | + 2 KB |
| The music's data in the menu's window: it plays only there (§12.3) | + 1 KB |

**Speed** (cycles per tick, 39 312 available)

| Recording | Average | Worst | Lost frames |
|---|---|---|---|
| m7waves: two I-16s, both ways | 26.6 k | 52.9 k | 0 |
| m7escort: escort, three La-5s, Il-2 | 30.1 k | 51.0 k | 0 |
| m7scramble | 21.2 k | 42.8 k | 0 |
| m7il2 | 25.6 k | 51.1 k | 2 |
| m5dense, the most crowded place | 39.4 k | 66.4 k | 22 |
| m5men, 48 soldiers fighting | 45.3 k | 81.9 k | 106 |

The fighters' tick costs 11.5 k on average with five or six in the air, 4.6 k
with two. Moving the player's code to assembly saved less than 1 k.

**Bugs found on the way**

- Above 999 km/h (Me 262 in a dive) the speed showed `;03`. It has four
  digits now.
- The label `F` of the fuel gauge was yellow with an intact tank.
- A fighter that broke off its pass flew on for up to 4 ticks and rammed the
  Stuka: the new heading counts at once now.

**Tests**

- `make vice-test`: 37 recordings, 11 new (`tools/mkairrec.py`), among them
  fights with pokes for what is rare: collisions, crashes, empty guns, the
  ends of the world, a bomb into the propeller, service at home. The list
  of compared variables now has the fighters, the sprite registers and the
  running sounds. Enemy pictures are compared byte for byte.
- `make vice-disk` also flies 4-00 with its four types.
- `make coverage`: 72 of 3330 reference lines never reached.

**Later.** The PC's propeller warning, the second gun's rounds on the panel.

---

## 28. M8 notes: as built

The whole campaign can be played from the disk: 13 missions in six chapters
and the range, with introductions, briefings, debriefings, high scores,
options, a help page, an ending and saving.

**Menu** (`game/menu.c`, `game/text.s`; 8 KB file for `$A000`, 15 B free)

- *Campaign*: a list with chapters, best results by colour, best scores and
  locks. A mission opens when the one before it is won (also with the aircraft
  lost afterwards, as on the PC). The range is always open.
- *Briefing*: the map strip shows the home field, targets and guns. The
  aircraft is chosen there. Long texts have pages.
- *Debriefing*: the PC's list with accuracy in percent, then initials if the
  score is among the best five of the mission.
- The C library's big routines (division, shifts, 16-bit multiplication) are
  avoided where possible; the menu's variables lie in the hidden screen.
- Chapter introductions and the ending come from `data/campaign.txt` into the
  briefing files, so they need no loads of their own.

**Options** (`opt_flags`, 0 = the defaults). EASY uses the PC's factors for
flak, fighters and damage. The random numbers now begin with the time at which
FIRE is pressed; the tests set a fixed seed.

**Fast loader** (`game/drive.s`, `game/disk.s`; 606 B of drive code)

- None of the existing loaders was needed: an own one is small and has no
  licence questions. It uses only CLOCK and DATA; the C64 owns CLOCK and gets
  one bit per edge. So nothing is timed: badlines, sprites and interrupts
  cannot disturb it, and a second drive on the bus does no harm.
- The drive code reads the directory once into a table and then sends files by
  name. It reads sectors directly, because the job queue of the ROM only
  accepts a sector that is 2–7 ahead.
- The disk image is written by `tools/mkdisk.py`, not by c1541: the distance
  between a file's sectors fits the loader's speed, and small files stay on
  one track.
- The drive's ROM is checked first. A 1581 or anything else that is not a
  1541, 1570 or 1571 gets the KERNAL.

| | KERNAL | Fast loader |
|---|---|---|
| The files of a sortie | 26.9 s | 5.5 s |
| All 50 files (84 030 B) | | 1300 B/s, seeks included |

**Saving.** Before the KERNAL may write, the drive has to read its BAM again,
because the drive code lay there (`I0`). Then `S0:SAVE` and SAVE, and the
error channel decides. The fast loader starts again afterwards. If saving
fails, the message appears and progress is kept in memory until the machine
is switched off; scores are lost.

**Memory.** The start-up code of a mission is a file of its own now
(`START`), and the drive code is in the menu's file: it is not needed in
flight. Free: 540 B below the C stack (which shrank from 384 to 64 B, 21
used), 348 B behind the load images, 122 + 81 B under the KERNAL, 15 B in the
menu's window. **The music of M9 does not fit into that window**: it needs a
place of its own while the menu runs, for example `$D000–$DFFF`, where the
player's sprites go only when a sortie loads.

**Speed** is as in §27 (m7escort 29.9 k, m5dense 38.9 k with 16 lost frames,
m5men 45.1 k with 100).

**Bugs found on the way**

- The map strip showed only the home field: units count as alive only after
  the start-up code has run.
- The first load after `M-E` hung now and then: the drive needs a moment
  before it watches CLOCK. The C64 waits 50 ms now.
- `ptrcheck.py` gave false alarms where the low byte of a pointer is stored
  right after the high byte.

**Tests**

- `make vice-test`: 40 recordings, 3 new for EASY and for flying without the
  automatic pull-out.
- `make vice-disk` plays like a person on a copy of the disk: all screens,
  two missions to their end, a locked mission, initials, a missing file, a
  restart with everything read back, the ending, a protected disk, a 1581.
- `make vice-load`: every file byte for byte on a 1541, 1541-II and 1571. The
  1570 was tested by hand.
- `make coverage`: 57 lines of the simulation's references never reached.

**Not tested.** Real drives, and drives without true drive emulation (M10).

**Later.** Separate sounds for the three kinds of guns (M9), cursor keys and
RETURN in the menus, the propeller warning, the second gun's rounds.

---

## 29. M9 notes: as built

**Music** (`game/music.s`, `tools/mktunes.py`, `data/stukalied64.txt`)

- Title and menus: the Stuka-Lied. The PC plays a sampled recording, so there
  were no notes to convert. The melody (36 bars) and its chords were written
  down from the recording; a score file holds them. Checked against the
  recording: 96 % of the melody's notes are among the two strongest pitches at
  their time, about 10 % in other keys.
- Won: Haydn's hymn, from `GERMANY.MID`. Lost or killed: "Der gute Kamerad",
  from `ichhatt.mid`. The three tunes take 806 B.
- The player has melody with vibrato, arpeggio chords, bass and a snare in the
  bass's gaps. It uses no zero page and sits with the tunes in a second part
  of the menu at `$C800`, which is only written when a mission starts.
- The fast loader isn't timed (§28), so the music plays on while files load.
  The KERNAL's loads silence it.
- Option SOUND OFF silences the music, too.

**Effects.** 15 now. New: the three kinds of enemy guns, the flak burst,
rifles and a soldier's cry. All were tuned by length and brightness beside the
PC's recordings.

**Palette effects.** The border flashes red when the Stuka is hit and grey when
a bomb with a blast radius of 20 px or more goes off nearby.

**Menus** also take the cursor keys and RETURN.

**Balance.** `make gauntcheck` is new: an aircraft that cannot be destroyed
flies through each whole mission and back at three heights, in the PC's own
code and here, 12 times each. The checks of single guns and single fights had
all passed, but here the missions did only **0.64** of the PC's damage, and
some half. The causes:

- *A bug:* a fighter that came round for its next pass broke off at once. Its
  last distance was "unknown" = 255, which looked like closing in very fast.
- *Distances* read up to 7 % too long (longer side + 3/8 of the shorter), so
  guns stayed silent at the edge of their range, just where fighters sit
  behind a tail. The ranges are given in the same measure now.
- *Rounding:* an I-16's round did 1 instead of 1.67. It does 2 now.
- *Target boxes:* fighters were 14 px high for the rear gunner, 8 on the PC.
- *Scatter* of the fighters' guns is a little smaller, because the Stuka is.

| Damage to the Stuka, C64 / PC | Before | Now |
|---|---|---|
| Whole missions, all together | 0.64 | **0.92** |
| The single missions | 0.47–0.87 | 0.83–1.10 |
| Single guns (12.7, 37, 85 mm) | 1.06, 0.89, 1.01 | 1.17, 0.91, 1.06 |
| Riflemen | 0.81 | 0.81 |
| Air fights | 0.83 | 1.14 |
| Shot down by the gunner | 0.88 | 1.12 |
| Shot down by escorts | 0.93 | 0.94 |

Two things stay different: fighters hardly ever fly into a Stuka without a
gunner here (0.13 instead of 1.0 per three fights), and Il-2s destroy 1.15 of our units in two minutes
instead of 1.71. (Both followed up in §35.)

**Memory.** Free: 374 B below the C stack, 183 B behind the load images,
122 + 81 B under the KERNAL, 206 and 212 B in the menu's two parts. The disk has
516 of 664 blocks in use.

**Speed.** As in §28 for the missions (m7escort 28.8 k cycles per tick). The two
scenes made to hurt are a little slower with the new sounds: m5dense 39.9 k
with 24 lost frames (16), m5men 45.9 k with 111 (100).

**Tests.** `make test` with gauntcheck, 40 recordings in VICE identical to the
references, `make vice-disk`, `make soundcheck` (melodies 97–100 %, basses
95–100 % of the notes found in the recorded SID sound), coverage: 59 lines
never reached.

**Not judged.** Whether it sounds good: the checks only find notes, lengths and
brightness. `make soundcheck` leaves `build/stuka.wav`, `hymn.wav`,
`kamerad.wav` and `sfx.wav` for listening.

**The Stuka-Lied.** Decided by the project's author (2026-12-22): it is from the
film *Stukas* (1941), which has no owner or distributor, and is public domain.

The propeller warning and the second gun's rounds came later (§33), and so did the
shimmering water (§34).

---

## 30. M10 notes: as built

**Boot program** (`boot/boot.s`, 2 KB; the file `STUKA64`)

- It checks for a PAL machine first; on NTSC it prints a message and returns to
  BASIC. (The game itself never had the message that §0 asks for.)
- It is the only file the KERNAL has to load. It starts the fast loader, shows
  the picture, loads the second part of the menu and starts its music, then the
  packed game and the menu. A bar in the last row shows the progress.
- The game goes on where the boot program ends: the drive's code keeps running,
  the menu is already in place, and the music plays on over the change.
- Loader, drive code and unpacker are the game's own source files, assembled
  with `BOOT` defined. For that, loading moved from `game/disk.s` to
  `game/load.s`.
- While the game loads, the rest of the boot program sits at `$C400`, the
  picture at `$C000` and `$E000`.

**Picture** (`tools/mkpicture.py`). A Ju 87 diving at dusk, drawn from a small 3D
model by our own script, so it is free of others' rights. The pictures in
`picsource/` are other people's work: reference only, not in git.

**Packing.** The program shrinks from 38.9 to 29.3 KB with the packer that
the other files use already (from melee64); exomizer was not needed.

| Time from `LOAD` (VICE, 1541) | Fast loader | KERNAL only |
|---|---|---|
| Picture | 14 s | 28 s |
| Menu | 50 s | 127 s |

Before, the KERNAL had to load the unpacked program, about 100 s by its usual
380 B/s (not measured). A distance of
125 ms between a file's sectors is still the best one, with picture and music
as well (105 to 160 ms tried: 42.3 to 63.6 s from the start of the boot program).

**Bugs found on the way**

- The boot program's first commands to the drive and its file names were in
  ASCII: ca65 needs `-t c64` for PETSCII.
- `make vice-load` hung since M9: the test loaded the menu's second part over
  the running music player. The game silences it first; now the test does, too.
- `make soundcheck` recorded the boot program's music, too. It uses a disk
  without the boot program now.

**Release.** `make release` runs all checks and copies the image to
`c64/stuka64.d64`. The main README has a section on the C64 version.

**Tests.** `make vice-boot`, 40 recordings identical, `vice-disk`, `vice-load`,
`make test`. Memory: 363 B free below the C stack, 172 B behind the load
images.

**Still to do, on real machines (§15.5).** Nothing here has run on hardware yet:

1. Load times and saving on a real 1541, 1541-II and 1571, with a second drive
   on the bus as well.
2. The split screen, scrolling and sprites on a real VIC-II.
3. The SID by ear, 6581 and 8580: tunes, effects, balance of the voices.
4. Joystick (double tap for bombs) and keyboard.
5. SD2IEC, Ultimate, Pi1541: they should either run the drive's code or fall
   back to the KERNAL.

---

## 31. The flag at the end of the home runway

On the PC a swastika flag on a 30 px pole stands 9 px beyond the home runway, and
shows the pilot where it ends. Until now the C64 only had it in the terrain's
characters, in the ground's colours, where it could not be recognised.

- **Two sprites** (`tools/mkfx.py`): a multicolour one, the red field with the
  white disc, and before it the black cross in fine pixels. 24 × 13 px instead
  of 15 × 9, so that it can be read on a television.
- **It flutters** as on the PC, every 4 ticks: the free end is red all over, so
  two bytes of the picture are enough.
- **It takes the sprites that are left** by fighters, explosions and fires. With
  fewer than two left, or partly below the view, its characters show instead.
- `game/setup.s` works out where it hangs; `tools/mkmission.py` stops if a
  mission has no pole there. All 14 have one.

**Tests.** 40 recordings identical in VICE and on the host, `make test`,
`vice-boot`, `vice-disk`, `vice-load`; the recordings reach every line of the new
code. Memory: 255 B free below the C stack, 81 B behind the load images, 7 B in
HICODE1.

---

## 32. Freeing memory

After the flag, 81 B were left for code (the load images had to end below
`$A000`) and 255 B for code and variables together. Without a change to the
code that flies:

| Before | Now | Free |
|---|---|---|
| Behind the load images | 81 B | 936 B |
| Code and variables together | 255 B | 1427 B |
| The start-up file (3200 B at most) | 188 B | 734 B |
| The menu's parts | 206, 212 B | 206, 212, 215 B |

- **cc65's library is no longer in the program.** Only the menu needs it (489 B).
  `tools/menulib.py` finds the modules that `menu.c` uses and puts them into a
  segment of their own, the file `menu3`. It is loaded to `$9D00`, where the
  soldiers' arrays are in flight. `flow_ready` clears them before a mission, as
  before.
- **`game/start.s`** replaces cc65's `crt0`, `callmain`, `condes` and `zerobss`.
- **`game/setup.s`** has what was left of C in the start-up code (`view.c`,
  `ground.c`, `effects64.c`, `aa64.c`: 2.0 KB, now 0.9 KB). The C versions are its
  references, in `host/`. That made room there for the explosions' pictures
  (512 B), which had been a load image.
- **The hole of 213 B** before the page-aligned raster code has a table of contact
  points in it (segment GAP).
- `view.s` kept copies of two tables of `ground_start()`; the dust's arrays went to
  `$0200–$03FF`.

**`make prg` checks it.** It fails if anything but the menu calls the library. That
was not a theory: two flight routines took a parameter from the C stack and
called `popax`, which is not there in flight now. They get it in registers.

**The boot program** loads `menu3`, too, before the game starts. So the game's
load images had to end below `$9D00`, which is the limit in the first row. (Since
§39 `menu3` comes first and waits at `$0400`; the limit is `$A000` again.)

**What is left, if it gets tight again:** packing the load images (3.1 KB, about a
quarter less), and the 6502 stack's lower half (done in §39).

---

## 33. The propeller warning and the second guns

**PAST VERTICAL.** As on the PC: with the dive brakes out and a bomb on the
swinging crutch, the panel warns when the aircraft is so far past vertical that
the bomb would hit the propeller. The test is the one that decides it at the
release (`swings` in `game/player.s`), so the two cannot disagree. Only PULL UP
is more urgent.

**The second guns' rounds** are on the panel in grey, to the right of the first
ones. Seven fighters carry no wing bombs, so there is room; the Fw 190 F-8 has
both, but never more than three digits. The columns come from a small table
at the mission's start (`places` in `game/hud.s`), and the G meter moved one
column to the right.

**Found on the way.** While a gun fired, the panel only drew the rounds: a bomb
dropped meanwhile stayed there until the gun stopped. Bombs go first now.

**Tests.** New recordings: `m9prop`, `m9f8` (Fw 190 F-8), `m9e7` (Bf 109 E-7).
Memory: 851 B free for code, 1339 B for code and variables.

---

## 34. Shimmering water

The PC rotates the four colours of the water's surface. Here the waves are light
dashes on the sky's colour, and they move. A row of waves repeats itself every
4 px, which is one byte of a character, so it goes round in its byte without a
seam (`waves` in `game/effects.s`). Neighbouring rows go in opposite directions: the
water shimmers, it does not slide past. The rows of sky, soil and light in the
same characters look the same however they are turned.

- One character moves each tick, at most 8 of them, so each wave moves 3 times a
  second and no tick has more than one to do. The dashes come round in 1.3 s (PC: 0.8 s).
- `tools/mkmission.py` gives the waves the last codes, up to 115, and writes the first
  one into byte 83 of the mission. Only characters that no other ground uses are
  waves. Rivers: 1-01, 2-01, 3-01, 3-02, 5-01, 5-03 and the range.
- Hits on the water go by its height, not by its pixels, so the simulation
  does not notice.
- The other order made 5-03 pack one byte too long to unpack in place; it had fitted
  exactly. `mkmission.py` leaves 8 bytes free now, for one kind of terrain column less
  in 5-03 and on the range.

**Tests.** New recording `m9river`. `check-view` finds the position of each wave and
accepts only the four right ones, and that they all occur; it hides the home field's
flag, which it did not know. It can run on the river missions, too
(`make -j4 check-view MISSION=3-02`).

---

## 35. Rams and Il-2s

The two differences that §29 left open, measured in the unchanged code of both
programs with counters around the functions (`ld --wrap`).

**Il-2s** now destroy 1.61 of our units in two minutes (before 1.15, PC 1.71).

- *Shells:* the C64's guns fire 0.6 times the rounds, and each does more to make up
  for it. The 23 mm shells, a chance per round, were forgotten: 71 of 256 now, not 51.
- *Bombs* fell short. `falls_to` counts the fall in steps of 4 ticks and took the end
  of the last one; it takes its middle now.

**Rams.** In whole missions *with* a gunner they were as frequent as on the PC (22 and 16
in 504 flights); *without* one, as in a Bf 109, there were 33 instead of 86. Fighters
broke off too early: at 26 px plus 14 PC ticks of closing in. It is 10 now, as on the
PC. Later still, the number jumps (165 at 8 ticks), so it stays there.

| | Before | Now | PC |
|---|---|---|---|
| Rams in 504 + 504 flights, with and without a gunner | 22 + 33 | 32 + 48 | 16 + 86 |
| Damage in whole missions | × 0.92 | × 0.95 | 1 |
| The same without a gunner | × 1.01 | × 0.98 | 1 |
| 4-00 without a gunner | × 4.10 | × 1.73 | 1 |

In a fight of two against a lone Stuka that flies dead straight for a minute they still
ram less (0.21 instead of 1.0 per three fights); nobody flies like that.

**The checks.** `gauntcheck` also flies every mission without a gunner and counts the rams.
In `fightcheck` the fights at 700 px began below the Stuka instead of above it: a
mission file holds a wave's height up to 510 px, and the number wrapped round. No
mission has more than 380.

**Speed.** In `m7escort` six fighters are now in the air at once for longer, close to
the player: 10 lost frames in 28 s (0 before), 30.4 k cycles per tick on average.

---

## 36. Distant hills: rejected

**Decided by the author (23 December 2026): no hills.** Speed and low latency matter more in
this game. The design stays here only as a record of why: it would have cost up to 4 %
of a tick, and more lost pictures in crowded scenes.

The PC draws two layers of hills behind the terrain. Here it is one, from the raster
colours instead of the "pre-shifted char band" that the parity table had in mind.

- **Body.** `$D021` becomes the hills' colour 4 px above the band's top (one more entry in
  the table of the sky's colours). It shows wherever the terrain has sky pixels, so it
  fits around trees and buildings, and rivers get that colour, too.
- **Ridge.** Up to 3 character rows above the band's top, where there is only sky. Up to
  12 glyphs, in the codes of the clouds (120-134): clouds and ground are at least
  184 px apart, the view is 160 high. The glyphs are swapped in between.
- **Colour.** In the ridge's rows `$D022` is the hills' colour, below them the soil's
  again. So any colour is possible: 14 by day and in winter, 4 at dawn and dusk. With the
  terrain's own light colour runways, trucks and walls would vanish in the hills.
- **Parallax.** The ridge's rows have their own `$D016`: the splits write it, too. The
  hills move at 1/4 of the speed, as on the PC. The lowest 4 lines of the ridge are
  solid, so the change back is not visible.
- **Rounds and bombs** in these rows need the difference of the two scrolls added to
  their x, and never the role 1 (`ov_dot`). Smoke may cross the ridge.
- **Estimates.** 0.5-0.6 KB of the 1.2 KB that is left; 1-1.5 k cycles in ticks that
  redraw the ridge, few in level flight.
- To do as well: `viewref.py` and `check-view`, the host's references, `pale_y` (light
  rounds before the hills), the practice range (184 px: a ridge of 2 rows).

---

## 37. Less lag between the stick and the picture (done)

Until now a tick read the stick first, then moved everything, drew, and waited for its
time: every picture was at least 40 ms older than the stick. Now a tick is

1. `game_world()`: weapons, soldiers, guns, fighters, vehicles, rules, sound. They answer
   to where the Stuka was in the last tick. It is the same order as before, begun at
   another point; only the camera moves before the world now, not after it.
2. `hw_wait_input()` waits until the time left is what steps 3 and 4 took lately
   (`input_need`: grows at once, shrinks by an eighth of the difference) and 24 x 4 raster
   lines more.
3. `tick_input()` reads the stick's directions from the port. Fire stays with the 50 Hz
   interrupt, so that a bouncing contact is not two presses. `game_tick()`: the player,
   the aiming mark, the camera.
4. `game_draw()`.

If step 2 finds that the tick will be late, `in_late` saves drawing in this tick already,
not only in the next one. The HUD changed from odd to even ticks: as before it is not
drawn after the world's more expensive turn.

| `make profile`, 25 scenes | Before | Now |
|---|---|---|
| From the stick to the picture, average | 46.8 ms | 30.0 ms |
| - quiet flight (`m7bf`, `m7home`) | 40 ms | 22-23 ms |
| - the most crowded place (`m5dense`) | 63 ms | 39 ms |
| Pictures not on the screen for exactly 2 frames | 856 of 8 400 | 837 |
| Late ticks | about 1 800 | 1 757 |
| Lost frames | 174 | 172 |

(The late ticks were first given as 1 285 and 1 223: the game's counter has 8 bits, and two
scenes went past 255. `vicedrive.py` counts them itself since §38.)

Cost: 169 B, about 200 cycles per tick. The wait for the next tick (0-40 ms after the
stick moves) comes on top, before and now.

`make profile` prints the lag and the uneven pictures. A tick begins at `_game_world` for
the tools. The host program stops if `fi_n` is not the number of fighters; that found two
recordings (`m7home`, `m7leave`) whose pokes no longer fitted.

## 38. Crowded scenes (done)

The game rules, the pictures and the delay between stick and picture were not to change; only
the cycles. What was done, in the order of what it saves:

- **Interrupts** (`irq.s`): 4 900 to 3 300 cycles per tick. The gap under the view waited for
  its lines in one long interrupt; now there are three short ones (lines 213, 221, 224). The
  sprites' registers go to the VIC once per picture, not in both frames, and of the
  parameter block only what is used is copied.
- **Empty rows** (`view.s`): the top rows of the terrain's band are often sky all across the
  view (2 to 4 rows on average, 350 cycles each). `lead` has the number of empty rows for
  each block of 16 columns, made when the mission starts. In flight they only become
  more: craters empty cells, and no rubble, nor a field that a fighter has left, is higher than
  what stood there (checked for all 14 missions).
- **Soldiers** (`men.s`): one comparison of the high bytes drops most of those outside the
  view: 20 cycles each, not 36.
- **Ground** (`ground.s`): `map_lo/hi`, the map's address for each 256 px: 48 cycles per
  lookup, not 76.
- **Multiplication** (`math.s`): 50 cycles, not 60. The table of squares begins a page
  (`SQUARES` in `cfg/stuka64.cfg`), and its low address byte is the first factor. The hole
  between the raster code and the table holds `column` of `ground.s` (`LOWCODE`).
- **Camera, acceleration, rounds**: shifts without loops, no reading back what was just written.

The colour splits have their three colours ready in the code (`next_irq` puts them there), so
that the second and the third are written 4 and 6 cycles earlier in the line.

| `make profile`, 25 scenes | Before | Now |
|---|---|---|
| Lost frames | 172 | 101 |
| Pictures left out | 324 | 176 |
| Pictures not on the screen for exactly 2 frames, of 8 400 | 839 | 482 |
| Late ticks | 1 757 | 1 313 |
| From the stick to the picture, average | 30.0 ms | 28.2 ms |

A scene costs 500 to 4 500 cycles per tick less, but for `m4cannon`: 178 more, because it now
leaves out 7 pictures instead of 14 and draws the others. The worst one is still too much for
the C64: `m5men`, with the most soldiers, needs 42 600 of 39 312 cycles (46 500 before);
there the game slows down.

Checked: 44 recordings the same as the C reference; 562 whole pictures with their sprites
against the version before: 2 differ, by one and by three pixels on the line of a colour split
(the VIC's grey dots). `check-view` on all 14 missions: grey dots in 2 of 3 122 pictures, before
and now.

A mission can be 1 152 characters wide at most (`mkmission.py` checks it; the widest is 4-02
with 1 125). Memory: 395 B free for code, 740 B for code and variables. HICODE1 is full.

---

## 39. More soldiers, more memory (done)

`m5men` was the scene that was too much for the C64. As in §38, pictures, rules and the
delay between stick and picture were not to change.

**Speed**

- **Soldiers keep their pictures** (`men.s`, `units_host.c`). A soldier that has not moved
  was drawn anew if his rifle, his other leg or his body reached into the next character. He
  now remembers that third character, too: 1 502 of the 2 009 soldiers shown in `m5men` take
  their old picture, not 727. 48 x 3 bytes (PAGE1).
- **Rounds** (`proj.s`): own loops for ours and for theirs, and the sign of a step is worked
  out once per round.
- **Ground** (`ground.s`, `flight.s`): `_map_top` has the number of empty rows at the top of
  the terrain's band for each 256 px, made from `lead` (§38). A point above them hits nothing,
  without a look at the map. The aircraft's six points are asked together: if its lowest place is
  above all that, none is tried.
- **Characters for soldiers and rounds** (`overlay.s`), **division** (`math.s`: 8 steps, not
  16, if the first 8 bits are 0) and **sound** (`sfx.s`: values are copied once, not in every
  interrupt until the next ones come).

| `make profile`, 25 scenes | §38 | Now |
|---|---|---|
| Lost frames | 101 | 51 |
| Pictures left out | 176 | 123 |
| Pictures not on the screen for exactly 2 frames, of 8 400 | 482 | 414 |
| Late ticks | 1 313 | 972 |
| From the stick to the picture, average | 28.2 ms | 27.5 ms |
| `m5men`: cycles per tick, of 39 312 | 42 584 | 39 929 |
| `m5men`: lost frames; stick to picture | 81; 41.6 ms | 43; 38.4 ms |
| `m7hits`: cycles per tick; late ticks | 36 899; 276 | 32 944; 39 |

No scene costs over 50 cycles more than before. In `m5own` the average from the stick to the
picture is 37.1 ms, not 34.5; it leaves out 2 pictures instead of 6. `m5men` is still a little
too much where most soldiers are in view.

**Memory**

| Free | §38 | Now |
|---|---|---|
| Behind the load images | 395 B | 1 099 B |
| Code and variables together | 740 B | 855 B |
| The start-up file | 564 B | 284 B |

- **The boot program** loads `menu3` first and puts it at `$0400`; `himem.s` moves it to `$9D00`
  after the load images there have been copied. So those may end at `$A000`, not at `$9D00`.
- **PAGE1**: the lower part of the 6502 stack's page, `$0100-$01B7`. In flight the stack is
  27 bytes deep at most, interrupts included (five recordings).
- **Into the start-up file**: what only the start of a mission needs (`unit_hp`, `unit_speed`,
  `unit_kind`, `aa_mount` and five small routines).
- **The holes** are full: arrays in LOWBSS and FLIGHT, a routine each in GAP and HICODE2.

Checked: 44 recordings the same as the C reference, and the reference the same as before in
every picture of them; 562 whole pictures against the version of §37: the same two differ
as in §38. `check-view` on all 14 missions: grey dots in 2 of 3 122 pictures. The disk tests with
the new order of loading, on the 1541, the 1541-II and the 1571.
