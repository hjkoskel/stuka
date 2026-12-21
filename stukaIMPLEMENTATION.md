# STUKA — Implementation Plan

Designed by Henri Koskela, inspired by Triplane Turmoil.

A retro side-view dive-bomber game. The player flies a Junkers Ju 87 on the
Eastern Front (1941–1943) and attacks Soviet airfields, factories, rail lines
and armoured columns. A late campaign unlocks the Ju 87G-1 "Kanonenvogel",
which carries two 37 mm cannons and no bombs, for hunting tanks.

| Item        | Decision                                                   |
|-------------|------------------------------------------------------------|
| Language    | C89 (ANSI C, `-std=c89 -pedantic`)                         |
| Library     | raylib 5.x (window, input, audio, texture upload)          |
| Resolution  | 320×200, 256-colour indexed framebuffer, integer-scaled    |
| View        | Side view, scrolling on both axes                          |
| Tick        | Fixed 30 Hz simulation, integer and fixed-point math only  |
| Reference   | `triplane/` (Triplane Classic, GPLv3) in this directory    |

---

## 1. Goals and non-goals

**Goals**
- Make the dive feel right. A steep dive with the dive brakes out, the siren
  rising, a bomb release at the right altitude and a hard pull-out that
  darkens the screen should be the core of the game.
- Keep the arcade feel of Triplane: simple physics, readable pixel art, short
  missions, take-off and landing to rearm.
- Use an explicit, simple C89 codebase: fixed-size pools, no allocation inside
  the game loop, deterministic simulation.
- Support replays and demo mode by recording only input, which a
  deterministic simulation allows.

**Non-goals (for v1)**
- Multiplayer and split screen. Triplane supports 4 players; Stuka is solo
  only. The architecture should not rule out a 2-player mode later.
- Realistic flight simulation. Numbers below are tuned for gameplay and
  borrow from history only for flavour.
- Network play, mod support and scripting languages.

---

## 2. What to take from Triplane

Triplane is a complete game in about 21k lines of C++ written in C style. It
works mainly through global arrays indexed by player number. These are the
parts worth studying:

| Triplane file | What it teaches | Stuka use |
|---|---|---|
| `src/world/plane.cpp` `model_planes()` | Flight model: scalar speed plus angle in 1/256 degree units, gravity along the flight path, `speed -= speed/50` drag, mass from fuel/ammo/bombs, stall below a speed threshold, turn rate falling with speed, ground roll on the airfield | Basis of `flight.c`. Extend it with dive brakes, never-exceed speed, g-load and auto pull-out |
| `src/world/fobjects.cpp` | Bullets, bombs (`drop_bomb`, `do_bombs`), smoke, debris, explosions, flames, all in fixed pools | Basis of `projectile.c` and `effects.c` |
| `src/world/tripai.cpp` `do_kkbase()` | AA guns that lead the target (predicted position = position + velocity × flight time) | Soviet AA (DShK, 61-K, 52-K) |
| `src/world/tripai.cpp` `do_ai()` and the `AIM_*` modes | Enemy plane AI as a small state machine: take off, chase, evade terrain, gain speed, head home | Soviet fighters |
| `src/world/tripai.cpp` `do_infan()` | Infantry walking, shooting and dying | Soviet infantry and AA crews |
| `src/triplane.cpp` `main_engine()`, `solo_do_all()`, `airfield_checks()`, `hangarmenu_handle()` | Main loop, camera clamping, landing detection, rearm and refuel menu | Game loop, airfield logic |
| `src/world/tripmis.cpp`, `tmexept.cpp` | Missions hard-coded in C, with per-mission "exceptions" | **Replace** with data-driven mission files |
| `src/world/terrain.cpp` | Background bitmap 2400×200; collision means "pixel colour is not in sky range 112–119" | Same idea, with a material table instead of a colour range |
| `src/io/timing.cpp` | Fixed 24 fps frame limiter | Fixed 30 Hz tick with an accumulator |
| `src/util/random.cpp` | Seeded RNG for deterministic replays | Same |
| `src/gfx/bitmap.cpp` `rotate_bitmap()` | Sprites pre-rotated at load time (`planes[..][61][4][2]`: 61 angles × roll frames × upside down) | Pre-rotate the Ju 87 sprite at load time |
| `data/sfx`, `data/mod`, `data/misc/expl*`, `smoke*` | Sounds, MOD music, explosion and smoke sprites | Reused (remapped to the Stuka palette) where they fit; replaced where the WWII setting needs new art |

**Licensing (decided).** Stuka is licensed **GPLv3-or-later**, the same
licence as Triplane Classic. This means Triplane code can be ported to C89
directly and its graphics and sounds can be reused where they fit. The rules
are:

- Every source file that contains ported or translated Triplane code keeps
  the original copyright notice
  ("Copyright (C) 1996,1997,2009 Dodekaedron Software Creations Oy") and adds
  a Stuka copyright line below it.
- New files carry the standard GPLv3-or-later header.
- `COPYING` (the GPLv3 text) goes in the repository root. `README.md`
  credits Triplane Classic and its authors and lists the reused assets.
- `data/CREDITS.txt` records the origin of every asset taken from Triplane.
- Do not use the "Triplane" or "Triplane Turmoil" names or trademarks for
  Stuka, as Triplane's README asks.

**What to port rather than rewrite:** the flight model in `model_planes()`,
the bomb and bullet physics in `fobjects.cpp`, the lead-aiming in
`do_kkbase()`, the infantry logic, the `AIM_*` AI state machine, the RNG, and
the replay CRC. Porting means rewriting in C89 style (structs instead of
`[16]` arrays, no C++ default arguments or overloads). Triplane's explosion,
smoke, flame, debris and infantry sprites, its sound effects and its MOD
music may be used, remapped to the Stuka palette.

---

## 3. Technical foundation

### 3.1 C89 and raylib

`raylib.h` uses `//` comments and C99 features, so it does not compile under
`-std=c89 -pedantic`. The solution is a strict layer boundary:

```
+-------------------------------------------------------------+
|  Game code (C89, -std=c89 -pedantic -Wall -Wextra           |
|             -Wdeclaration-after-statement)                  |
|  never includes raylib.h; only includes plat.h              |
+------------------------------+------------------------------+
                               | plat.h (C89-clean API)
+------------------------------v------------------------------+
|  plat_raylib.c  (compiled as C99; only file using raylib)   |
+-------------------------------------------------------------+
```

`plat.h` exposes only what the game needs:

```c
/* plat.h -- platform API, C89 */
int   plat_init(const char *title, int scale);
void  plat_shutdown(void);
int   plat_should_quit(void);
long  plat_time_ms(void);

void  plat_set_palette(const unsigned char pal[256][3]);
void  plat_present(const unsigned char *fb);      /* 320*200 bytes */

void  plat_poll_input(InputState *out);           /* keys + gamepad */

int   plat_load_image8(const char *path, Image8 *out); /* RGBA -> palette index */
void  plat_free_image8(Image8 *img);

int   plat_sound_load(const char *path);          /* returns handle */
void  plat_sound_play(int h, int vol, int pan, int pitch_q8);
int   plat_voice_start(int h);                    /* looping voice (engine, siren) */
void  plat_voice_set(int v, int vol, int pan, int pitch_q8);
void  plat_voice_stop(int v);
int   plat_music_play(const char *path);          /* .xm / .mod via raylib */
void  plat_music_stop(void);
```

This boundary also makes the game easy to test headless: `plat_null.c` can
replace raylib in unit tests and in replay verification.

**C89 rules in the game code**
- Use `/* */` comments only. Declare variables at the top of each block.
  Avoid `inline`, `//`, `long long`, `<stdint.h>`, `<stdbool.h>` and VLAs.
- `types.h` defines `s8/u8/s16/u16/s32/u32` and checks their sizes at
  compile time with the negative-array-size trick:
  `typedef char assert_s32[(sizeof(s32) == 4) ? 1 : -1];`
- Use `bool_t` as `int` with `TRUE`/`FALSE`.
- No floating point inside the simulation. Floats are allowed only in
  tools and at load time; the trig tables are generated offline into a
  `const` C table.

### 3.2 Rendering

- The game draws into one `u8 framebuffer[320*200]`, like Triplane's `vircr`.
- `plat_present()` converts indices to RGBA through the current palette,
  uploads the result with `UpdateTexture()` and draws it scaled with
  `DrawTexturePro()`.
- Scaling uses an integer factor with letterboxing. An optional "4:3" mode
  stretches pixels to 1.2× height, as on original VGA monitors.
- Using a palette makes cheap retro effects possible:
  - g-force blackout: fade the palette toward black,
  - flash on explosion: briefly brighten all entries,
  - palette cycling for fire, river water and flak glow,
  - seasonal palettes (summer, autumn, winter snow) using the same art.

**Screen layout (320×200)**

```
y=0   +----------------------------------------------+
      |                                              |
      |              world view 320x184              |
      |   (camera follows plane with look-ahead)     |
      |                                              |
y=184 +----------------------------------------------+
      | SPD ALT DIVE° THR | FUEL | BOMBS/AMMO | DMG  |  HUD 16 px
y=199 +----------------------------------------------+
```

**Palette plan (256 entries)**

| Range   | Use |
|---------|-----|
| 0       | transparent (never drawn) |
| 1–15    | HUD and UI greys, text, warning red/amber |
| 16–47   | sky gradient (top to horizon), swappable for dawn or dusk |
| 48–63   | clouds, smoke, flak bursts |
| 64–127  | terrain: soil, grass, snow, rock, road, rail, water |
| 128–191 | units and structures: field grey, Soviet olive, rust, wood |
| 192–223 | fire, explosions (cycling range) |
| 224–255 | spare, and reserved ranges for palette effects |

A 256-entry `material[]` table marks each index as `AIR`, `SOLID`, `WATER`
or `SOFT`. Collision reads the material of the pixel, not a hard-coded colour
range as Triplane does.

### 3.3 Timing and determinism

- The simulation runs at 30 ticks per second from an accumulator:
  `while (acc >= 33) { game_tick(&input); acc -= 33; }` (using 1000/30 with a
  remainder carry). Rendering happens once per loop iteration. There is no
  interpolation, so motion stays crisp and pixel-stepped.
- Use fixed point everywhere:
  - positions in 24.8 (`s32`, 1 pixel = 256 units),
  - angles in 1/256 degree (0…92159), as in Triplane,
  - `sin_tab[360]` and `cos_tab[360]` scaled by 256 (Q8), generated offline.
- One seeded RNG (`rng.c`, xorshift32). Everything random draws from it.
- **Replays.** Record the seed, level id, plane variant and one input bitmask
  per tick. Playback reproduces the mission exactly, which is useful for demo
  mode, attract screens and regression tests (compare a checksum of the
  final state).

### 3.4 Memory

- All entities live in fixed-size pools allocated once at start-up.
- The only allocations are assets and the level terrain buffer, created at
  level load and freed at level end.
- No `malloc`/`free` inside `game_tick()`.

---

## 4. World

### 4.1 Dimensions and scale

Triplane's world is 2400×200 pixels, a single screen high. A dive bomber needs
altitude, so Stuka's world is larger and scrolls on both axes:

- Typical level: **6000–12000 px wide, 1024 px high**.
- The vertical scale is exaggerated for play. The altimeter shows
  `alt_px * 4` metres, so the top of the world reads about 4000 m, roughly
  the historical dive entry altitude. Horizontal distance is not
  re-scaled.
- The sprite scale is about 0.5 m per pixel: a Ju 87 is about 24 px long and
  a T-34 is about 14 px.

### 4.2 Layers

1. **Sky**: drawn procedurally per row from the sky gradient palette, with
   ordered dithering. It is not stored as a bitmap.
2. **Far parallax**: a repeating horizon strip (forest line, distant smoke,
   steppe) at 1/4 camera speed.
3. **Clouds**: sprites at 1/2 and 1× speed. Clouds at 1× can hide the plane
   and also hide it from AA.
4. **Terrain strip**: a destructible indexed bitmap `level_w × 256` holding
   only the bottom 256 rows of the world. Everything above is air, which keeps
   memory small (10000×256 = 2.5 MB).
5. **Objects**: structures, vehicles, guns, infantry, aircraft, projectiles,
   effects.
6. **HUD**.

### 4.3 Terrain

- The level file stores a **height profile** (key points), a **surface type**
  per segment (grass, snow, road, river, rail embankment) and decoration
  stamps.
- At load time the terrain strip is generated by filling columns below the
  height line with layered soil patterns. Decorations such as trees, fences
  and craters are then stamped in.
- Bomb impacts stamp crater sprites into the strip; this is Triplane's
  `start_bomb_explo` approach. Craters are cosmetic, except that a crater on a
  runway makes it unusable (see §7.3).
- A separate `ground_y[x]` array gives the surface height for fast collision,
  AI terrain avoidance and placing vehicles. It is updated when a crater is
  stamped.

### 4.4 Camera

- Follows the player with look-ahead in the direction of flight:
  `target = pos + vel * K`.
- The camera is offset upward when diving so that the ground and the target
  stay in view. Seeing the target during the dive matters more than seeing the
  sky.
- Clamped to world bounds (as in `solo_do_all()`).
- Screen shake on nearby explosions, applied as an integer offset.

---

## 5. Aircraft

### 5.1 Variants

| Variant | Role | Forward guns | Rear | Ordnance | Notes |
|---|---|---|---|---|---|
| **Ju 87B-2** | Dive bomber (1941) | 2× MG 17 (7.92 mm) | MG 15 gunner | 1× SC 250 or SC 500 centreline + 4× SC 50 on wings | Has siren. Lightest and most agile |
| **Ju 87D-3** *(optional, mid campaign)* | Dive bomber (1942–43) | 2× MG 17 | MG 81Z twin gunner | up to SC 1000 centreline + 4× SC 50 | More armour, more power, heavier |
| **Ju 87G-1** | Tank buster (1943) | 2× BK 3.7 (37 mm), 12 rounds each | MG 81Z | none | Slower; large drag and inertia from the gun pods; each cannon shot has recoil that slows the plane |

Later additions, playable in every mission: the Ju 87D-5 (2× MG 151/20),
and the German fighters Bf 109 E-7/F-4/G-6/K-4, Fw 190 A-4/A-8/F-8/D-9
and the jets Me 262 A-1a/A-2a. Fighters have no dive brakes, no gunner
and an ETC bomb rack (`rack = 1`); a second group of guns is `gun2`, and
the Me 262 stands level on its nose wheel (`ground_att = 0`). The gun
types (MG 17, MG 131, MG FF, MG 151/20, MK 108, BK 3.7) are a table in
`src/player.c`.

Variant data lives in `data/planes.txt`, not in C arrays like Triplane's
`plane_power[]` and `plane_mass[]`:

```
[ju87b2]
name        = Ju 87B-2
sprite      = ju87b
power       = 110        ; thrust units
mass        = 260        ; empty mass units
drag_q8     = 5          ; speed -= speed*drag/256 per tick
turn        = 2300       ; base turn rate
vne         = 2600       ; never-exceed speed (speed units)
brake_drag  = 9          ; extra drag when dive brakes are out
fuel        = 2400
hp_airframe = 100
hp_engine   = 60
gun0        = mg17,2,500
rear        = mg15,1,300
hardpoint0  = centre,sc500|sc250
hardpoint1  = wings,sc50x4
siren       = 1
```

### 5.2 Flight model (`flight.c`)

This follows Triplane's `model_planes()` with additions. State per plane:
`x, y (24.8)`, `angle (1/256 deg)`, `speed`, `throttle 0..3`, `upside_down`,
`brakes_out`, `g_load`, `blackout`, `on_ground`.

Each tick:

1. `mass = base + fuel/k + ordnance + ammo`.
2. `turn = turn_base * 256 / (mass + 200)`, reduced at high speed (as in
   Triplane) and at very low speed (control authority).
3. Gravity along the path: diving (angle 180–360°) adds speed in proportion
   to the sine of the angle and to mass; climbing removes it.
4. Thrust: `speed += power * throttle_frac / mass` while fuel remains; fuel
   use scales with throttle.
5. Drag: `speed -= speed * (drag + (brakes_out ? brake_drag : 0)) / 256`.
   With the brakes out, terminal speed in a 90° dive sits safely below `vne`.
   With the brakes in, the plane passes `vne`.
6. **Overspeed**: above `vne` the airframe takes damage each tick and the
   screen shakes.
7. **Stall**: below the stall speed the nose drops and controls are disabled,
   as in Triplane's spinning logic.
8. **G-load**: `g = speed * turn_rate_actual / G_SCALE`. When it stays above a
   threshold, `blackout` rises; otherwise it recovers. The renderer fades the
   palette by `blackout`. At full blackout, pitch input is ignored for a moment.
9. Integrate position from `cos_tab`/`sin_tab`, then collide with terrain.
   Landing counts only on an airfield segment, with gear-down attitude
   (angle within ±12°) and low sink rate. Anything else is a crash.

The Ju 87 has fixed landing gear, so there is no gear state. A crash on rough
ground at very low speed can count as a forced landing (mission failed, pilot
survives) instead of a fatal crash.

### 5.3 Dive-bombing mechanics

These are what make the game about a Stuka:

- **Dive brakes** (`B` key): slats under the wings. They add drag, cap dive
  speed and make the aim steadier (the turn rate is damped slightly in the
  dive).
- **Dive angle**: the HUD shows the current angle. While diving, a canopy-style
  overlay draws reference lines for 60°, 70°, 80° and 90°.
  - Bomb accuracy and damage depend on dive angle and release altitude.
    Steeper dives give a straighter bomb path and are easier to aim.
- **Siren** (B-2 only): a looping sound whose pitch follows `speed`. While the
  siren sounds in a steep dive, nearby Soviet infantry and AA crews have a
  chance to **panic**: they scatter and stop firing for a few seconds.
- **Bomb release**: the centreline bomb is swung clear on its crutch
  (trapeze).
  - If it is released past vertical (angle > 90° past the dive, i.e. inverted
    or tucked under), the bomb strikes the propeller: heavy engine damage.
  - If it is released below the minimum safe altitude, the plane is caught in
    its own blast.
- **Auto pull-out** (Abfangvorrichtung): toggled in options, on by default for
  easy difficulty. When the plane is diving with the brakes out, releasing
  the bomb or passing the set pull-out altitude starts an automatic pull-up at
  maximum g. The player can override it with stick input. Pulling out
  retracts the brakes.
- **Altitude warning**: a horn beep plus a blinking HUD altimeter below the
  pull-out altitude while diving steeply.
- **Aiming aid** (easy difficulty only): a dotted predicted-impact marker on
  the ground. Normal difficulty uses no aid: the player lines up the nose,
  which matches how the real aircraft was aimed.

### 5.4 Guns

- **Forward MG 17**: fast-firing, low damage, limited ammo. Effective
  against infantry, trucks, parked aircraft and fighters. Bullets work as in
  Triplane's `start_shot`: inherit plane speed, small gravity, limited range.
- **BK 3.7** (G-1): one shot about every 0.5 s, alternating left and right
  gun, 12 rounds total. A high-velocity shell with little drop. Each shot has
  recoil (`speed -= k`) and pitches the nose down slightly.
- **Armour rules for tanks (G-1 design focus)**: tanks have front, top and
  rear armour values. The hit direction comes from the shell velocity
  relative to the tank's facing:
  - from the front: ricochet unless the shell is from a BK 3.7 at close range,
  - from above or behind (engine deck): kill.
  - This rewards the historical tactic of a shallow dive onto the tank from
    behind. The side view makes "from behind" easy to read on screen.
- **Rear gunner**: AI-controlled. Fires at enemy fighters within a 120° rear
  cone that is not blocked by the tail, and leads the target like Triplane's
  `do_kkbase`. The gunner can be wounded or killed, which disables the rear
  gun; the HUD shows a gunner icon.

### 5.5 Damage model

Kept small and readable:

| Component | Effect when damaged |
|---|---|
| Airframe HP | 0 means the plane breaks up |
| Engine HP | Below 50%: smoke and power loss. At 0: dead stick, so the player must glide or land |
| Fuel tank | A hit can start a leak (fuel drains). A small chance of fire, which damages the airframe until extinguished by diving fast |
| Gunner | Wounded or killed: no rear defence |
| Controls | A random hit reduces turn rate by 25% |

Damage feedback: smoke trail (Triplane's `start_smoke`), HUD icons, sputtering
engine sound.

---

## 6. Enemies and targets

All Soviet units are data-driven from `data/units.txt` (sprite, HP, armour,
weapon, AI behaviour, points).

### 6.1 Ground targets

| Category | Units | Notes |
|---|---|---|
| **Airfield** | Hangars, control hut, fuel dump, parked I-16 / Il-2 / Yak-1, runway | Parked aircraft can **take off** when the alarm sounds (see §7.3) |
| **Factory** | Workshop halls, chimneys, storage tanks, power station, rail siding | Large HP pools; big secondary explosions from fuel and ammo stores |
| **Armour** | T-34, KV-1, T-26, BT-7 | Move along the ground, fire at German positions. Armour per §5.4 |
| **Soft vehicles** | ZiS-5 truck, fuel bowser, staff car | Easy kills, good targets for strafing |
| **Rail** | Locomotive, wagons, ammunition car | Moves; ammo car gives a chain explosion |
| **Infrastructure** | Bridges, ammo dumps, HQ | Bridge has a large HP pool and needs a direct hit with a heavy bomb |
| **Infantry** | Riflemen, AT team | Triplane-style walkers, shoot small arms at low-flying planes |

### 6.2 Anti-aircraft

| Gun | Behaviour |
|---|---|
| DShK 12.7 mm MG | Short range, high rate, tracers. Dangerous below about 600 m |
| 61-K 37 mm | Medium range, bursts of 5. Leads the target as in `do_kkbase()` |
| 52-K 85 mm | Heavy flak. Fires timed shells that **burst at the predicted altitude** (not on impact) and do area damage. Bursts leave black smoke puffs that linger as visual warnings |

- AA accuracy falls with target speed and with dive angle, so a fast steep
  dive is the safest attack, which is historically true.
- Crews can panic from the siren (§5.3).
- Destroyed guns stay as wrecks.

### 6.3 Enemy aircraft

| Type | Era | Behaviour |
|---|---|---|
| I-16 "Ishak" | 1941 | Agile, slow. Pursues in turns |
| LaGG-3 / Yak-1 | 1941–42 | Faster. Boom-and-zoom from altitude |
| La-5 | 1943 | Fast and dangerous |
| La-7 | 1944 | Faster still (660 km/h), three 20 mm guns. Boom-and-zoom (done) |
| Yak-3 | 1944 | Light, the best turner. Turn fighter (done) |
| Il-2 | 1941– | Parked target; in the air, attacks German ground units (done, `tactic = ground`) |

AI is a state machine based on Triplane's `AIM_*` modes: `TAKEOFF`, `CLIMB`,
`PATROL`, `CHASE`, `ATTACK_PASS`, `EVADE_TERRAIN`, `BREAK_OFF` and `RTB`.
Fighters avoid the Stuka's rear cone when the gunner is alive. They prefer to
attack from below and behind, or to catch the Stuka while it pulls out of a
dive, when it is slow and predictable.

### 6.4 Friendly units (done)

- **Escorts.** `Fighter.side` is `SIDE_SOVIET` or `SIDE_GERMAN`. German
  fighters (`FS_ESCORT`) hold a slot above and behind the player (top
  cover: at least 160 px above the ground), matching speed with the
  throttle; while the player is on the ground they circle over him.
  When a Soviet fighter comes within 380 px of the player they pick one
  (the one on the player's tail first, one no other escort is after) and
  chase it; they re-pick every second, give up beyond 650 px, break off
  only to avoid overshooting, and go home when out of ammunition. Soviet
  fighters turn on an escort that is after them or close
  (`soviet_pick`); without escorts their target stays the player. Escort
  bullets (`OWNER_ESCORT`) hit Soviet fighters only; Soviet bullets and
  flak hit escorts. The player's guns and the rear gunner ignore them.
  Only the player's kills score; `game.escort_kills` counts theirs.
- **The ground war.** A unit type's `fire = damage, pen, range, reload`
  arms tanks and anti-tank guns against the nearest *armed* unit of the
  other side in range: the unit halts, fires (hit chance 75% close,
  30% at full range, halved against dug-in structures), and
  `unit_hit()` applies the usual armour rule. A dug-in gun is invisible
  to enemy tanks beyond 120 px until it has fired (`revealed`).
  `units_ground_fire` is set during that damage, so
  `game_unit_destroyed()` gives no score and announces German losses.
  Unarmed units (bunkers, trucks, flak) are never targets, so missions
  without armed German units play exactly as before and old replays
  still match.
- **Units.** Panzer IV H and StuG III G (dark yellow, cross, red
  air-recognition panel) and the Soviet ZiS-3 anti-tank gun; the Soviet
  tanks got `fire` values. Mission 4-00 (Cherkasskoye, 5 July 1943) uses
  all of it.
- Not done: German infantry.

---

## 7. Missions and campaign

### 7.1 Mission file format (`data/missions/*.txt`)

This replaces Triplane's hard-coded `tripmis.cpp` and `tmexept.cpp`:

```
[mission]
id        = 1-03
title     = Railway Station at Vyazma
season    = autumn            ; selects palette and terrain set
plane     = ju87b2
loadout   = sc500,sc50x4
time      = 0                 ; 0 = no limit, else seconds
briefing  = briefings/1-03.txt

[terrain]
width     = 9000
profile   = 0:900 800:880 1600:920 2400:910 ...   ; x:ground_y
surface   = 0-1800:grass 1800-2100:road 2100-9000:grass
rail      = 3000-9000:880

[home]
airfield  = 200,900,500        ; x, y, length

[objects]
; type          x     dir  flags
hangar_s      7200    L
loco          6500    R    moving
wagon_ammo    6560    R    moving,target
aa_37mm       6900    L
aa_85mm       7600    L
dshk          7050    L
i16_parked    7400    L    target

[objectives]
destroy   tag=target  count=all
land      at=home

[events]
on_alarm  spawn=i16 count=2 from=enemy_airfield
on_time   t=120 spawn=yak1 count=2 from=right
```

- **Objective types**: `destroy` (by tag, type or count), `protect` (a
  friendly unit or area must survive), `reach` (x-range), `time` (survive or
  finish within T), `land`.
- **Events**: `on_alarm` (the first shot or bomb near the target),
  `on_time`, `on_destroyed:<tag>` and `on_enter:<x-range>`. Each event can
  `spawn`, `message` or `set_objective`.
- A small INI-style parser (`ini.c`, about 200 lines) reads all data files.

### 7.2 Mission flow

1. Briefing screen: map strip, objectives, loadout (with choices in later
   campaigns).
2. Take-off from the German airfield (Triplane-style runway roll).
3. Fly to the target, climb for the dive, attack.
4. Complete the objectives, then return to base and land for full credit.
   Ditching after the objectives are complete gives partial credit.
5. **Rearm between passes**: land at home to refuel, rearm and repair, as in
   Triplane's `hangarmenu_handle()`. This takes time, and in timed missions
   the enemy keeps moving.
6. Debriefing: targets destroyed, accuracy, damage taken, score, medal.

### 7.3 Airfield raids

- When an enemy airfield goes on alarm, parked fighters start taxiing one at
  a time. A fighter destroyed on the ground or during its take-off roll never
  becomes a threat, so a fast first strike pays off.
- Runway craters (bomb hits on the runway segment) stop further take-offs.

### 7.4 Campaign

Four chapters of 5–6 missions each, linear with re-flyable missions. Each
chapter uses its own palette set.

| Chapter | Setting | Palette | Plane | Theme |
|---|---|---|---|---|
| 1. Barbarossa (summer 1941) | Ukraine and Belarus | summer | B-2 | Airfields full of parked I-16s, columns of light tanks, bridges. Light AA. Teaches the mechanics |
| 2. Before Moscow (winter 1941–42) | Snow, short days | winter | B-2 | Rail lines, factories, more AA. Cold engine starts and fuel limits |
| 3. Stalingrad (1942) | Steppe, Volga, city ruins | autumn/steppe | D-3 | Factories in the city, river crossings, heavy flak, Yak fighters |
| 4. Kursk (summer 1943) | Steppe, mass armour | summer | **G-1** and D-3 | Tank hunting with the G-1, close support, La-5 fighters. Final mission: break an armoured breakthrough |

A tutorial mission (take-off, a practice dive on a range, landing) runs
before chapter 1.

### 7.5 Scoring

- Points per unit type (`units.txt`), with multipliers for accuracy (hits
  per bomb or shell) and dive angle at release (≥ 70° gives a bonus).
- Penalties for friendly fire, losing the gunner and losing the plane.
- High-score table per mission, saved to `stuka.sav`.

---

## 8. Controls

Keyboard defaults (rebindable in the options menu) and a gamepad mapping
through raylib:

| Action | Keyboard | Gamepad |
|---|---|---|
| Pitch up / down | ↑ / ↓ | left stick Y or D-pad |
| Throttle up / down | A / Z (or shift/ctrl) | RT / LT |
| Flip (roll upright or inverted) | ← / → (or X) | Y |
| Fire guns | Space | A |
| Drop bomb (centreline, then wing bombs) | Ctrl / Enter | B |
| Dive brakes toggle | B | RB |
| Pause | P / F4 | Start |
| Menu | Esc | Back |

Triplane's "pitch up and down rotates the plane" model is kept because it
works well in a side view. Holding up rotates counter-clockwise relative to
the plane, so `upside_down` swaps the controls, as in `model_planes()`.

---

## 9. Audio

- raylib `Sound` for one-shot effects and `Music` for MOD/XM/OGG tracks.
  raylib plays `.xm` and `.mod` natively, which fits the retro style and
  Triplane's MOD music.
- Looping voices with pitch control:
  - **Engine**: pitch follows throttle and speed; sputters when damaged.
  - **Siren**: pitch and volume follow speed above the siren threshold.
  - **Wind**: volume follows speed (the overspeed cue).
- Effects: MG fire, BK 3.7 boom, bomb whistle, small, large and huge
  explosions, flak bursts (with distance attenuation), AA guns, tank fire,
  infantry, alarm siren on enemy airfields, altitude warning horn, gunner
  shots.
- Stereo pan follows the source's x position relative to the camera (as in
  `kkbase_sound`).
- Music: menu theme, briefing theme, one track per chapter, victory and
  defeat jingles.

---

## 10. Graphics assets

- Assets are authored in a single master palette `data/stuka.pal` (also
  exported as `.gpl` for Aseprite or GIMP).
- Files are indexed or RGBA **PNG**. At load time, `plat_load_image8()` maps
  each pixel to an exact palette index through a hash; alpha 0 maps to
  index 0. An unknown colour is an error that names the file and pixel, so
  palette mistakes are caught immediately.
- **The player plane** is drawn at one angle (facing right) and
  **pre-rotated at load time** into 72 steps of 5° (Triplane uses 61 steps of
  6°). Variants: normal and upside down, brakes in and out, with and without
  bomb. That is 72 × 2 × 2 × 2 frames of about 32×32, which is small.
- Rotation uses nearest-neighbour sampling plus a rotsprite-style 2× upscale
  before rotating, to keep pixel-art edges clean.
- Effect sprites (explosions, smoke, flak puffs, debris, fire) are sprite
  sheets with frame counts in `data/sprites.txt`.
- Insignia: Balkenkreuz on the Ju 87 and red stars on Soviet units. **No
  swastikas.** The tail marking is left plain, as is common practice in games;
  this also avoids legal issues in some countries.
- Fonts: an 8×8 bitmap font for the HUD and a larger 8×12 font for menus,
  stored as PNG sheets.

---

## 11. Source layout

```
stuka/
  stukaIMPLEMENTATION.md
  COPYING                  ; GPLv3 text
  README.md                ; includes Triplane credits
  Makefile                 ; plus optional CMakeLists.txt
  src/
    main.c                 ; entry point, state machine (menu/brief/game/debrief)
    plat.h                 ; platform API (C89)
    plat_raylib.c          ; raylib implementation (only C99 file)
    plat_null.c            ; headless backend for tests and replays
    types.h                ; fixed-size ints, bool_t, compile-time asserts
    fixmath.h/.c           ; Q8 helpers, sin/cos/atan2 tables, isqrt
    trig_tab.c             ; generated tables (tools/gentrig)
    rng.h/.c               ; xorshift32
    ini.h/.c               ; INI-style data parser
    gfx.h/.c               ; framebuffer, blit, clip, palette fade, primitives
    sprite.h/.c            ; sprite sheets, rotation cache
    font.h/.c              ; bitmap text
    palette.h/.c           ; palette load, cycling, flashes, blackout
    assets.h/.c            ; asset registry, load and unload per level
    world.h/.c             ; terrain strip, ground_y, craters, material table
    camera.h/.c
    flight.h/.c            ; aircraft physics (player and AI share it)
    player.h/.c            ; input -> controls, dive logic, auto pull-out
    weapons.h/.c           ; guns, bombs, BK 3.7, ballistic projectiles
    damage.h/.c            ; HP, armour, blast radius, components
    effects.h/.c           ; explosions, smoke, debris, fire, flak puffs
    units.h/.c             ; ground units: tanks, trucks, trains, structures
    aa.h/.c                ; AA guns and flak
    infantry.h/.c
    ai_air.h/.c            ; fighter AI
    gunner.h/.c            ; rear gunner AI
    airfield.h/.c          ; take-off, landing, rearm, enemy scrambles
    mission.h/.c           ; mission loading, objectives, events
    hud.h/.c
    menu.h/.c              ; title, options, briefing, debrief, high scores
    audio.h/.c             ; game-side sound logic on top of plat_* calls
    replay.h/.c            ; input record and playback, state checksum
    save.h/.c              ; campaign progress, options, high scores
  data/
    stuka.pal
    planes.txt  units.txt  sprites.txt  campaign.txt
    missions/   briefings/
    gfx/        sfx/       music/
  tools/
    gentrig.c              ; writes src/trig_tab.c
    palcheck.c             ; verifies that PNGs use only palette colours
  tests/
    test_fixmath.c  test_flight.c  test_ini.c  replays/*.rep
```

### 11.1 Core data structures (sketch)

```c
/* flight.h */
typedef struct {
    s32 x, y;              /* 24.8 world position             */
    s32 angle;             /* 1/256 degree, 0 = right, CCW    */
    s32 speed;             /* scalar airspeed units           */
    s32 vx, vy;            /* derived each tick (24.8 / tick) */
    s16 throttle;          /* 0..256                          */
    u8  upside_down;
    u8  brakes_out;
    u8  on_ground;
    u8  stalled;
    s16 g_load;            /* Q8                              */
    s16 blackout;          /* 0..256                          */
    s32 fuel;
    const PlaneDef *def;
} Flight;

/* units.h */
typedef struct {
    u8   active, type, side, state;
    s32  x, y;             /* 24.8                            */
    s16  vx;               /* ground speed                    */
    s8   dir;              /* -1 left, +1 right               */
    s16  hp;
    u8   armour_front, armour_top, armour_rear;
    u16  tag;              /* mission tag bits                */
    u16  anim, timer;
} Unit;

#define MAX_UNITS        256
#define MAX_PROJECTILES  512
#define MAX_EFFECTS      384
#define MAX_AIRCRAFT      16
#define MAX_INFANTRY     128
```

### 11.2 Main loop

```c
/* main.c (simplified) */
while (!plat_should_quit()) {
    now = plat_time_ms();
    acc += now - last; last = now;
    if (acc > 250) acc = 250;               /* avoid spiral of death */
    while (acc >= TICK_MS) {
        plat_poll_input(&in);
        state_tick(&in);                    /* menu or game_tick() */
        acc -= TICK_MS;
    }
    state_draw(fb);                         /* into 320x200 u8 fb */
    plat_set_palette(palette_current());
    plat_present(fb);
}
```

`game_tick()` order: input → player and AI controls → `flight` for all
aircraft → weapons and projectiles → units, AA and infantry → damage
resolution → effects → mission events and objectives → camera → audio
updates.

---

## 12. Build

- **Makefile** (primary): `CFLAGS_GAME = -std=c89 -pedantic -Wall -Wextra
  -Wdeclaration-after-statement -O2`. `plat_raylib.c` is built with
  `-std=c99`. Link with `-lraylib -lm`, plus platform libraries
  (`-lGL -lpthread -ldl -lrt -lX11` on Linux).
- Optional **CMake** using `FetchContent` for raylib, for Windows and macOS.
- Targets: `make`, `make test` (headless unit tests plus replay checksums),
  `make tools`, `make dist`.
- Possible later: a Web build with emscripten. raylib supports it, and the
  fixed framebuffer design suits it.

---

## 13. Milestones

Each milestone ends with something playable or testable.

| # | Milestone | Content | Done when |
|---|---|---|---|
| M0 | Skeleton | `plat_raylib`, framebuffer, palette, fixed tick, input, Makefile with C89 checks | A window shows a palette test pattern; keys are logged; builds warning-free with `-std=c89 -pedantic` |
| M1 | Flight | Generated terrain, sky, camera, `flight.c`, take-off and landing, crash, pre-rotated Ju 87 sprite | Can take off, fly, stall, dive and land on the home airfield |
| M2 | Dive bombing | Dive brakes, Vne damage, bombs, blast and craters, explosions and smoke, dive-angle HUD, g-blackout, auto pull-out, siren | A full dive attack on a dummy target feels right. **Main feel checkpoint: tune here before continuing** |
| M3 | Targets | `units.c` with structures, trucks, tanks and trains; damage and armour; MG strafing | A target range level with mixed targets |
| M4 | Defences | AA (DShK, 37 mm, 85 mm flak), infantry, crew panic, player damage model | The target range fights back; a mission can be failed |
| M5 | Missions | INI parser, mission files, objectives, events, briefing and debrief, rearm by landing | Three playable missions loaded from data |
| M6 | Air war | Fighter AI, rear gunner, enemy scrambles from airfields | Fighters take off when an airfield is attacked; the gunner defends |
| M7 | Ju 87G-1 | BK 3.7, recoil, directional tank armour, Kursk terrain set | A tank-hunting mission is fun and readable |
| M8 | Campaign and UI | Menus, campaign progression, save, high scores, options, key rebinding, seasonal palettes | The full campaign can be played start to finish |
| M9 | Audio and polish | Final sounds and music, screen shake, palette effects, replays and attract mode, balance pass | Release candidate |

### 13.1 Status (2026-12-17)

M0–M9 are done; see the per-milestone notes below.

**M0, M1 and M2 are implemented.** The game builds warning-free with
`-std=c89 -pedantic -Wall -Wextra`, and `make test` passes: 29 unit checks
in `tests/test_flight.c` and three scripted flights.

Changes from the plan, made during implementation:

- **Movement scale.** World movement is `speed >> 2` per tick, the same as
  Triplane. The first try, `speed >> 1`, made turns about 115 px wide,
  too large for a 184 px view. The altimeter scale is **6 m per px**
  (§4.1 said 4), so a 2400 m dive start is about 400 px.
- **Dive visibility.** In a steep dive the camera moves the aircraft to the
  top of the view. Targets below the view show as red markers on its
  bottom edge, and a dotted line extends the flight path. When the
  automatic pull-out takes over after a high release, the camera follows
  the bomb down (**bomb camera**), holds on the impact and pans back.
- **Blackout.** A blackout blocks only the pilot's input. The automatic
  pull-out keeps flying, as the real device did.
- **Sprites** are ASCII-art text files (`data/gfx/sprites.spr`, generated
  by `tools/mksprites.py`) instead of PNGs. The format supports tags, so
  dive brakes, the centre bomb and the wing bombs are shown or hidden per
  variant. The 72 rotations are built at load time from a Scale2x copy.
- **Font** is a built-in 3×5 pixel font, so the windowed and headless
  builds render identically.
- **Include guards** are prefixed `STUKA_`, because `config.h` defines
  `WORLD_H` and `HUD_H` as numbers.
- `stuka_headless` takes `--script`, `--ticks`, `--shot T:FILE` and
  `--trace N`. Scripts in `tests/` declare their expected result with
  `#expect`.

**M3 is implemented.** Unit types are data in `data/units.txt` (kind,
sprite, hp, front/top/rear armour, points, speed, wheeled, burn time,
secondary explosion, smokestack).

- **Vehicles** follow a route, either one-way or a patrol that turns at
  both ends. Tracks are animated by swapping two metal colours, tanks
  raise dust, and the locomotive smokes.
- **Terrain:** trucks cannot drive through craters, while tanks can cross
  all but deep ones. A one-way unit stops at a crater and a patrol turns
  back, so bombing a road ahead of a column stops it. The test range now
  has a railway (`SURF_RAIL`).
- **Trains:** cars are coupled to the locomotive and stop when it is
  destroyed.
- **Armour:** every bullet carries a penetration value (MG 17 = 1,
  BK 3.7 = 4). The face it hits is the top when it comes down steeper than
  45°, otherwise the front or rear depending on the unit's facing. A hit
  that does not penetrate ricochets with a spark. A penetrating hit on the
  top or rear of an armoured vehicle does 1.5× damage. Blast damage is
  divided by `(2 + top armour) / 2`.
- **Result:** the G-1 has to attack tanks steeply or from behind, while the
  B-2's MG 17s kill trucks, the fuel bowser and train cars.
- **Test range:** 9 buildings, a 4-tank column advancing on the airfield,
  a 3-truck convoy, and a train with 4 cars.
- `stuka_headless --air X ALT` starts airborne for testing. Test scripts
  may give options on an `#args` line. New scripted tests:
  `strafe_convoy`, `g1_tank`.

**M4 is implemented.**

- **AA guns** are units of kind `gun`. All their weapon data is in
  `data/units.txt`: weapon (`mg`, `shell`, `flak`), range, muzzle speed,
  rate, burst, reload, damage, burst radius, spread, traverse and barrel
  geometry.
  - `aa.c` leads the target as `do_kkbase()` does, iterating the flight
    time three times. The barrel slews at the gun's traverse rate and is
    drawn at its current elevation.
  - The aiming error is `aa_error()`: base spread + range/40 +
    speed/400, plus a large term for dives steeper than 30°.
  - 85 mm shells are time-fused to burst at the predicted point. 37 mm
    shells burst on contact or self-destruct just past it. Bursts damage
    the player through fragments that fall off with distance, and leave a
    black puff (`FX_FLAK`).
- **Infantry** (`infantry.c`): riflemen wander, then stop and fire at
  aircraft below 780 m within 170 px. Gun crews stand at their posts, and
  **a gun fires only while a crew member is at it**. A short-handed crew
  fires slower and less accurately. When a gun is destroyed its crew
  become riflemen. Bullets and blasts kill soldiers (2 points each).
- **Panic:** while the siren wails (B-2 only) in a dive steeper than 40°
  within 220 px, each soldier has a per-tick chance to panic. A panicking
  soldier runs from the aircraft for 3–6 s and does not shoot. Crews leave
  their gun, which falls silent until they return. Explosions panic
  everyone within four blast radii.
- **Player damage model:** `player_hit()` picks the part that is hit:
  - airframe 50%
  - engine 15%; at 0 hp the engine is dead and the plane glides
  - fuel tank 12%: a leak that drains fuel and leaves a trail, and
    sometimes a fire. A fire eats the airframe and engine until it is put
    out by holding more than 80% of Vne for 1.5 s
  - controls 10%: turn rate −25%
  - rear gunner 8%
  Landing at home repairs everything. The HUD shows FIRE and FUEL LEAK,
  colours the AIR label when the controls are hit, and flashes ENG when
  the engine is dead. The player hitbox now rotates with the aircraft.
- **Mission result:** the mission fails if the aircraft is lost or a tank
  reaches the river bank (`game.fail_x`). It succeeds when every target is
  destroyed and the aircraft has landed at home. `R` restarts after
  either.
- **Camera:** in level flight below about 830 m it keeps the ground at
  the bottom of the view, so the guns firing at you are visible.
- **Tuning on the test range** (8 guns and 19 riflemen in about 1 km): a
  straight, level pass at 300–400 km/h dies 6.5 s after the first hit at
  420 m and 11.5 s at 1200 m. A 90° dive with brakes draws no hits; the
  slow climb-out over the belt is what hurts.
- **Testing:** `stuka_headless --no-defences` makes guns and riflemen hold
  fire, for scripts that test a mechanic rather than survival. Scripts
  may set a run length with `#ticks`. New tests: `aa_lowpass`,
  `tanks_reach_river`, and unit checks for AA error, the rotated hitbox,
  siren panic (none for the sirenless G-1), crews returning, blasts and
  silenced guns.

**M5 is implemented.** Missions are data: `data/missions/<id>.txt`, listed
in `index.txt`, with briefings in `data/briefings/`. `mission.c` reads
them with the INI parser. The format follows §7.1, with these differences:

- `[terrain]`: `profile = x:y ...` and
  `surface = x0-x1:type[/trees] ...`. Both may repeat over several lines.
  `clouds = N top-bottom`, `seed`.
- `[home]`: `runway = x0-x1` and `start = x [L|R]`.
- `[objects]`: one `obj = <type> <x> [L|R] [flags]` line per object.
  - Flags: `target`, `tag=NAME`, `route=A-B`, `patrol`, `count=N`
    `spacing=PX` (a column extending behind its leader), `cars=a,b,c`
    with an optional `cartag=NAME` (trains), `nocrew`, `german` (one of
    ours: a German unit; destroying it is friendly fire).
  - `squad X n=N spacing=PX` places riflemen. Guns get their crews
    automatically.
- `[objectives]`: the key is the type (`destroy`, `stop`, `protect`,
  `reach`, `land`) and the value its parameters: `tag=`, `count=N|all`,
  `x=`, and `text=` (the rest of the line).
  - `stop` fails when a tagged unit crosses `x`, and is done when all
    tagged units are destroyed.
  - `protect` fails when fewer than `count` survive.
  - `land` is done by landing at home after all the others.
- `[events]`: `event = <trigger> : <action>`.
  - Triggers: `time S`, `alarm` (the first bomb, hit or AA shot),
    `destroyed tag=T [count=N]`, `enter X0-X1`.
  - Actions: `message TEXT`, `spawn <object line>`, `fighters TYPE COUNT left|right ALT` (a wave arriving from that edge, ALT pixels above the ground there), `escort TYPE COUNT` (German fighters join the player from behind).
- `escort = TYPE COUNT` in `[mission]`: German fighters (any planes.txt
  type with `gun_damage`) join as escorts once the player is airborne.
  - The plan's `set_objective` action is not needed yet.
- `time` in `[mission]` is a time limit in seconds, shown in the HUD. The
  plan's `loadout` key is not used yet: the loadout comes from
  `planes.txt`.

**Results:**
- **Won:** all objectives complete, including landing.
- **Partial:** the aircraft was lost after everything but the landing was
  complete.
- **Failed:** an objective failed, the aircraft was lost earlier, or time
  ran out.
- **Bonus:** +100 per completed objective, +150 for bringing the aircraft
  home, −150 for losing it. Destroying a German unit costs twice its
  points.

**Seasons:** `season` (summer/autumn/winter) recolours grass, trees, hills
and sky through `palette_season()`.

**Screens** (`menu.c`): title → mission list → briefing → play →
debriefing.
- The briefing shows the title, date, aircraft and loadout; a map strip of
  the whole mission with targets (red), guns (yellow) and home; the
  objectives; and the briefing text. Left/Right switches the aircraft.
- After a result, Enter opens the debriefing: objectives with their
  outcome, flight time, targets, enemy units, soldiers, bombs and bomb
  accuracy, hits taken, and the score breakdown. R flies the mission
  again from its briefing.

**Missions:**
- `range`: the old hard-coded test range, moved to data. It spawns in the
  same order, so every earlier test result is unchanged.
- `1-01` Airfield at Dubno: parked I-16s and a fuel dump, light AA.
- `1-02` Railway Station at Vyazma: autumn. A train at the station and a
  second train that arrives on a timed event; 85 mm flak.
- `4-01` Tank Hunt at Kursk: G-1. Seven tanks in two waves must not reach
  the German bunkers, which must not be hit either.

New sprites: `i16` (parked), `station`, `watertower`.

**Testing:** `--mission`, `--brief` and `--title`, and scripts can press
`CONFIRM MENU UP DOWN RESTART`. The unit tests load the game data with
`game_load_assets()`. New tests:
- every listed mission starts and has objectives, targets and a briefing
- winning by landing, and a partial success after losing the aircraft
- the 1-02 second locomotive arriving on time, and train cars tagged
  apart
- friendly fire and the stop line in 4-01, and the aircraft override
- `airfield_dive`: an 80° dive with the 500 kg bomb destroys two I-16s

**M6 is implemented.** Enemy fighters, the rear gunner and airfield
scrambles.

**Fighters** (`fighters.c`, data in `data/planes.txt`):
- I-16 (turn fighter), Yak-1 and La-5 (boom and zoom). A fighter is a full
  `Flight` with the same model as the Stuka, so it stalls, overspeeds and
  crashes the same way. Measured level top speeds: I-16 466 km/h, Yak-1
  535, La-5 595; the B-2 does 420. Later added: La-7 659 and Yak-3 639
  (1944; the Yak-3 a turn fighter with the best `turn`), and the Il-2.
- **Il-2** (`tactic = ground`, `FS_STRIKE`): never chases the player. It
  picks our nearest ground unit ahead (`strike_target`), comes in about
  120 px up, and from 220 px out goes into a shallow dive at it (no
  steeper than about 35 degrees). It fires its 23 mm guns when on
  target (a ground hit one shot in six, through `unit_hit`), and
  releases a pair of FAB-100s where `predict_impact` puts them on the
  target, then pulls away and comes round again (150 ticks before the
  next pair). Out of bombs and shells, or with nothing left to attack,
  it leaves. Its bombs (`OWNER_ENEMY`) go through
  `game_enemy_bomb_impact()`: the same blast, scored like ground fire
  (nothing for the player; German losses announced), with the player's
  bomb camera and accuracy untouched. Its rear gunner (`rear_gunner`)
  fires a 12.7 mm at the player within 170 px and 55 degrees of the
  tail, in bursts. 120 airframe hit points: three La-5s' worth.
  FAB100 is appended to `bomb_types[]`, after the SC series, so old
  indices are unchanged.
- A state machine after Triplane's AIM_* modes: take-off, climb, chase,
  extend, leave (out of ammunition, or the Stuka is gone), falling.
- In the chase the fighter leads the Stuka. While the gunner can fire,
  it does not fly straight in: it first closes to a point below and
  behind the tail, then commits to a run from the blind side.
- It breaks off after two bursts, after 1.5 s inside the gunner's cone,
  or when about to overshoot. The break-off distance grows with the
  closing speed, so head-on passes do not end in a collision. Turn
  fighters dive away and come round again; boom-and-zoom fighters dive
  through and then zoom up.
- A collision is possible and damages both aircraft.
- Shooting a fighter down scores its `points` and puts it in the
  debriefing. A fighter that flies into the ground also counts.
- Off-screen fighters show as blinking red markers on the edge of the
  view.

**Rear gunner** (`gunner.c`):
- He fires at the nearest fighter inside a cone from 10° below to 75°
  above the tail line, out to 170 px. He leads like `do_kkbase`, with an
  error that grows with range and doubles when he is wounded.
- The B-2 carries an MG 15 (a round every 4 ticks); the MG 81Z fires
  twice as fast. Bursts of 10, 450 rounds, refilled by rearming.
- A hit on the gunner wounds or kills him. The HUD shows **GNR**: green,
  amber when wounded, red when dead, grey when out of ammunition, and it
  blinks white while he fires.

**Scrambles:**
- A parked aircraft unit with `flies = <plane>` in `units.txt` takes off
  as that fighter after the alarm. The first goes 5 s after the alarm,
  then one every 8 s.
- A crater anywhere on the 220 px take-off run, or a hill or water
  there, keeps it on the ground for the rest of the mission.
- A parked aircraft that took off stays a target. Shooting it down
  destroys it for the objective. If it escapes off the map it is still
  alive, so "destroy all fighters" can then no longer be won.

**Mission events:**
- `fighters TYPE COUNT left|right ALT` sends a wave in from just outside
  the view on that side of the player.
- 1-02 gets two I-16s at 2:30; 4-01 gets two La-5s at 1:00.

**Balance:** measured with a harness against a Stuka flying straight and
level, 5 seeds each plus a head-on pass:
- The gunner usually shoots down a Yak-1 or a La-5.
- An I-16 keeps to the blind spot and kills the Stuka in 30 s or more.
- A La-5 that survives kills it in about 15 s.
- Without the gunner, a La-5 kills the Stuka in about 16 s and a Yak-1
  in about 23 s. An I-16 takes 36 s or more.

**Testing:**
- `--no-defences` also stops scrambles and waves.
- New headless option `--wave SPEC`; commas may stand for spaces. The
  status line now ends with `fighters=` and `shot_down=`.
- New unit tests: the gunner cone (behind above, behind level, the blind
  spot below, forward, range, inverted, a dead gunner); a wave, a kill
  and its points; no take-off without an alarm; one-at-a-time scrambles;
  a cratered runway; the parked target counting only when shot down; and
  the 1-02 wave.
- New scripted flight `gunner_defends`: the gunner shoots down a Yak-1.

**M7 is implemented.** Tank hunting with the Ju 87G-1.

**BK 3.7:**
- Shells have penetration 6 at the muzzle. It drops by one every 4 ticks
  of flight (about 70 px, 400 m), to a floor of 3.
- Against the T-34 (front 5, top 2, rear 3), the front plate is pierced
  only from within about 400 m. The top and rear are pierced at any range.
- The KV-1's front (7) is never pierced. Its rear (4) is pierced from
  within about 800 m.
- Shells burn out after 16 ticks (about 300 px, 1.8 km), so tanks can no
  longer be killed from beyond the edge of the screen.
- Recoil (−110 speed and a 1° nose-down kick per shot) was already in
  place.

**Readability:**
- Cannon hits on armour show a rising word: **RICOCHET** (grey), **HIT**
  (white) or **KILL** (yellow). The words are outlined and drawn over the
  explosions. A new word over the same target replaces the old one.
- A shell that does not penetrate glances off upwards as a visible
  tracer, instead of just a spark.
- The aiming aid (F2) also works for the cannon. A cross marks where the
  shell will strike: green if it would penetrate the face it hits, red if
  it would ricochet, grey on the ground. There is no mark when the target
  is out of range.
- `unit_hit` returns `UH_RICOCHET`, `UH_HIT` or `UH_KILL`. `unit_face`
  and `predict_shot` are shared by the game, the aiming aid and the tests.

**Kursk terrain set:**
- `season = steppe`: bleached grass, dusty hills and a hazy sky.
- `wheat` surface: golden stalks 2–4 px tall. They are not solid, so
  shells, bullets and wheels pass through, and units stand on the soil
  beneath.
- `trenches = x x ...`: notches across the view with a parapet and
  sandbags. Trucks cannot cross them; tanks can.
- `craters = x0-x1 count`: old shell holes.
- `smoke = n`: smoke columns rising from the far parallax hills.
- The object flag `wreck` spawns a burnt-out vehicle as scenery. Some
  wrecks smoulder. Wrecks are never targets and are not counted.

**New units:**
- T-70 light tank: armour 4/1/2, hp 120, fast.
- SU-122 assault gun: armour 5/2/3, hp 200.
- A single well-placed shell kills either.

**Missions:**
- 4-01 now uses the steppe set: wheat, trenches in front of the German
  bunkers, a shell-torn no-man's-land, wrecks and distant smoke.
- New **4-02 The Tank Field at Prokhorovka**: ten tanks in two echelons
  (T-70s and T-34s first, then SU-122s, T-34s and a KV-1) against
  24 shells (12 per gun; first 6, raised to 12 as some sources give), so
  most players land and rearm. There is
  flak with each echelon, and La-5 and Yak waves. Unopposed, the first
  T-70s reach the line in about 2.5 minutes.

**Testing:** 27 new unit checks:
- penetration falloff
- hit faces
- ricochet, hit and kill against the T-34, KV-1, T-70 and SU-122
- the shot predictor (tank hit, out of range, ground)
- cannon recoil and ammunition use
- the steppe season, wheat that stops nothing, a trench, and wrecks that
  are neither solid nor targets

**M8 is implemented.** The campaign, menus, saving and options.

**Campaign** (`campaign.c`, `data/campaign.txt`):
- Five chapters (Training, Barbarossa, Before Moscow, Stalingrad, Kursk),
  each with an introduction shown before its first mission, and an
  ending shown once after the last mission.
- A mission opens when the one before it has been accomplished (WON, or
  PARTIAL: objectives done, aircraft lost). Accomplished missions can be
  flown again.
- Progress is not stored separately: it is derived from each mission's
  best result.
- The campaign has **9 missions**, not the 20–24 of §7.4 (5–6 per
  chapter): a training flight and two per chapter. More missions are
  data files only.

**New missions:**
- 0-01 Training Flight: no defences, with messages that guide the player
  through take-off, the dive and landing.
- 1-02 The Road to Minsk: a retreating column of T-26s, lorries and
  bowsers, and I-16s.
- 2-02 Rail Junction at Klin: winter, two moving trains, depots, 85 mm
  flak and Yaks.
- 3-01 The Tractor Factory: workshop halls among smoking chimneys and
  ruins, with heavy flak and Yaks.
- 3-02 The Volga Crossing: troop barges crossing the river. They must all
  be sunk before the first lands, about 150 s in.
- The old 1-02 (Vyazma) is now 2-01.

**New units:**
- `factory` (workshop hall, 520 hp)
- `chimney` (smokes all the time: `smoke = 1` on a structure)
- `barge` (a troop barge with a tug)
- The new unit keys `naval = 1` (moves only on water) and `smoke_x`.

**Saving** (`save.c`): `stuka.sav` is an INI-style text file.
- `[settings]`: difficulty, auto pull-out and aiming aid at take-off,
  volume, fullscreen, the last initials, and `key_<action> = <name>`.
- `[mission <id>]`: the best result and up to five `score = N ABC`
  lines.
- Key names are words (SPACE, LEFT CTRL, SEMICOLON), so a `;` never
  starts a comment.
- Only the interactive game uses `stuka.sav` by default. Scripted and
  timed runs (tests) save nothing unless given `--save FILE`; `--no-save`
  disables saving altogether.

**Menus:**
- The title is a menu: Campaign, Free Flight, High Scores, Options,
  Quit.
- New screens (`screens.c`): the campaign map, chapter introductions,
  high scores per mission, options, controls, initials entry and the
  ending.
- After the debriefing, a score that makes the mission's top five asks
  for initials (typed, or chosen with up/down).
- Free Flight greys out missions the campaign has not opened.
- The menu panel was made denser, and solid over the ground strip, so
  text stays readable over winter snow.

**Options:**
- **Easy** difficulty: flak aiming error ×1.5, fighter gun spread ×1.5,
  and damage to the Stuka ×2/3.
- Auto pull-out and aiming aid at take-off (C and F2 still toggle them
  in flight).
- Volume (master) and fullscreen.

**Key rebinding** (`keys.c`, `plat_bind_key`):
- Each of the ten flight actions has one rebindable key. The fixed extras
  (keypad 8/2/4/6, the other arrow for rolling, right Ctrl and Enter for
  bombs, F4 for pause) work unless they are some action's chosen key.
- Binding a key that another action uses swaps the two.
- Esc and the F-keys cannot be bound.
- Menus always use the arrows, Enter and Esc, plus new `ACT_LEFT` /
  `ACT_RIGHT`. `plat_last_key()` and `plat_last_char()` keep the last
  key and character until they are read, so a press in a frame without a
  tick is not lost.

**Fixes found on the way:**
- `mission_list` read `index.txt` with a 64-byte line buffer, so a long
  comment line turned into a bogus mission id.
- Object and event lines were limited to 96 and 112 characters, which
  cut long train definitions off. Both are now 160.

**Testing:**
- 26 new unit checks: key names and their round trip; high-score
  ranking and insertion; best results; the save file round trip for
  settings and records; campaign loading, unlocking, `campaign_next` and
  completion; barges that cross the river and stay on the water.
- New scripted tests:
  - `menu_campaign`: title → campaign → chapter introduction →
    briefing → take-off in 0-01.
  - `menu_free_flight`: a locked mission cannot be chosen, and the range
    can.
- The final status line now ends with `mission=`; scripts may press
  LEFT and RIGHT.

**After M8: the full resolution display mode.**

Flight can be drawn at the window's own resolution as well as at retro
320x200. Sprites are drawn 1:1, so a bigger window shows more of the
world. Only the UI is scaled up.

**Two layers** (`gfx.c`):
- `g_fb` is the current target; its width is the row stride.
- The frame:
  - In retro mode it is 320x200, scaled up by the platform.
  - At full resolution it has the window's size, and the world is
    drawn into it 1:1.
- The UI layer: the HUD, messages, warnings, labels and banners.
  - In retro mode it is the frame itself, so retro output is
    byte-identical to before.
  - At full resolution it is a separate `ceil(W/s) x ceil(H/s)` buffer.
    Index 0 is transparent there, and `gfx_compose()` scales it by `s`
    over the frame.
- `gfx_layout(full, w, h, ui_scale)`:
  - Called by `main.c` every frame.
  - Full resolution applies only in `ST_PLAY`; menus stay 320x200.
  - Returns whether the view size changed, so the camera can snap.
  - Automatic UI scale: `(H + 180) / 360`, about 360 UI rows, limited so
    the UI is at least 320x200.

**Runtime sizes:**
- `VIEW_W` and `VIEW_H` (the world view in frame pixels, above the
  panel) are now runtime values. They are used by the world renderers,
  draw culling, the camera and the audio listener.
- `UI_W`, `UI_H` and `UI_VIEW_H` are the HUD's coordinates. Things
  anchored to the world go through `gfx_to_ui()`: the dive marks, the
  aiming crosses, the edge markers and the RICOCHET/HIT/KILL labels
  (`effects_draw_labels`).

**Tall and wide views:**
- The camera may look above the world's top (sky). A view wider than
  the world is centred on it.
- The far hills' vertical parallax is computed from the eye height (the
  view's centre), so a tall view raises the hills as altitude would.
  With a 184-row view it reduces to the old formula.
- Fighter waves spawn at `MAX(420, VIEW_W / 2 + 60)`, outside even a
  wide view. This is the only gameplay effect of the display mode.

**Platform:**
- `plat_present` and `plat_save_png` take a size, and the texture
  follows the frame.
- `plat_window_size` and `plat_set_window_size` (headless: a pretend
  size).
- A frame without a simulation tick is not drawn again; the last
  texture is shown, which halves the cost at 60 Hz.
- 4K costs about 9 ms per frame for simulation and drawing (headless,
  -O2).

**Settings and options:**
- Save keys: `display = retro|full` and `ui_scale = 0..8`.
- Options rows: Display in flight, and UI size at full resolution.
- F10 (`ACT_DISPLAY`) switches the mode in flight.
- Command line: `--fullres`, `--ui-scale N` and `--window WxH`. The
  final status line also prints `frame=WxH`.

**Tests:**
- 12 checks: the layouts, automatic and chosen UI scale, odd sizes,
  compositing and transparency, `gfx_to_ui` rounding, and the save keys.
- `fullres_dive`: the dive-bombing run on a 4K window, with the same
  score as the retro run.
- `fullres_menus`: the menus at 320x200, then flight at 1600x900.
- `fullres_toggle`: F10 in flight.

**The felt g load.** The g on the panel used to be 1 g plus the turn
(turn rate × speed) whenever the stick was moved, in either direction:
- pushing over into a dive read +4 to +5 g, and could black the pilot
  out;
- a straight dive with the stick still read 1.0 g.

It is now the load along the pilot's spine:
- The part of gravity across the flight path (cos of the path angle,
  negated when inverted), plus the turn, positive when pulling.
- Level: 1 g. Straight dive: 0 g. Pushing over: about −2.5 to −4 g.
- A 600 km/h pull-out with the dive brakes out: about 7 g, the only
  place the blackout (above 5 g) builds.
- Turn-rate limits are unchanged, so the aircraft flies exactly the same
  paths as before.
- Negative g shows amber on the panel (`flight_g_text`).

**A second unit-test program.** `tests/test_game.c` (`build/test_game`,
run by `make test`) has 224 checks of the building blocks, alongside
`test_flight.c` (209 checks: flight, units, missions, campaign).

What it covers:
- **RNG:** reproducible from the seed, ranges, and `fx_rand` never
  disturbing the simulation.
- **INI reader:** comments, trimming, sections, `ini_ints`.
- **Math:** identities over the whole circle.
- **Drawing:** clipping, lines, dithering, the font, blits.
- **Palettes:** seasons, blackout, flash, water shimmer, materials.
- **Terrain:** surface types, edges, craters, water, slopes.
- **Projectiles:** bullet life, drop and ground, penetration fade; bomb
  gravity, the crutch swing; `predict_impact` against a real drop; the
  full pool.
- **The player's systems:** bomb order and mass, gun cycling, throttle,
  brakes, rolls, fuel burn and leaks, rearming only at home, the
  propeller strike, the automatic pull-out and its override, warnings,
  the siren, fire, engine and airframe damage, and Easy difficulty.
- **Effects:** label replacement, the full pool, and staying out of the
  simulation's random numbers.
- **Missions:**
  - tags and object lines (columns, wrecks, bad lines);
  - every event trigger;
  - reach and protect objectives;
  - a sanity pass over every mission file, including message lengths.
- **Units:** hit boxes, hidden units, blast falloff and radius, wrecks.
- **Save file:** damaged and hand-edited files (junk ignored, values
  clamped) and 20 records round-tripping.
- **Keys:** every bindable key's name leads back to it.
- **Menus:** text wrapping, initials entry, options, and rebinding
  (swaps, Esc refused, reset).

Two small hooks make this possible:
- `effects_count(type)`;
- `plat_null_key(key, ch)`, so the headless platform can type into the
  rebinding and initials screens.

Planting three bugs (craters not lowering the ground, rebinding not
swapping, leaks not draining) made the tests fail as they should.

**M9 is implemented.** Audio and polish: the release candidate.

**Replays** (`replay.h/.c`):
- A replay stores how a sortie started and its input: the mission, the
  aircraft, the options the simulation reads (difficulty, automatic
  pull-out, aiming aid, defences) and the testing starts (`--air`,
  `--wave`). Then one event per change of input (held and pressed bits,
  masked to the flight actions) and per change of the simulated view
  width.
- The view width matters because fighter waves spawn just outside the
  view. The simulation now reads `game.sim_view_w`, set from the display
  each tick or from the replay. So a sortie flown at 4K plays back
  exactly in a 320x200 window.
- The final state is checksummed with a CRC-32 over the tick, the RNG
  state, the result, the score, the player (flight state, damage, ammo),
  and every live unit, fighter, soldier, projectile and objective. Sound
  never draws from the simulation's random numbers.
- Text files (`version 1`); about 20 lines for a typical test flight.
  At most 30000 events, then the replay is marked truncated and cannot
  be watched.
- `--record FILE` saves the first sortie flown; `--replay FILE` plays one
  and quits. The status line ends `replay=ok|diverged|-`.
- `make test` plays `tests/replays/*.rep`, recorded from every flight
  script, and `data/demos/*.rep`. `make replays` (`tools/mkreplays.sh`)
  records both again after an intended change to the simulation.
- Changing one input tick of a recording is reported as `diverged`.

**Watching:**
- **V** on the debriefing replays the sortie, with a blinking REPLAY
  banner. Enter, Esc or V stops it early. The rest is then run unseen
  and silent, so the debriefing returns to the same final state.
- **Attract mode:** after 25 s untouched on the title screen, the demos
  in `data/demos/demo1..8.rep` play in turn. Any key returns to the
  title. `tools/demos.txt` lists the scripts they are recorded from: the
  1-01 airfield raid, a strafing run that ends in the flak, a G-1 attack
  and the gunner against a Yak-1.
- The player's options are put back after every playback.

**Music** (`audio_music`):
- Triplane Classic's tunes:
  - title and menus: its theme;
  - briefings and chapter introductions: the German theme;
  - debriefings: the aces tune after success, the death tune after
    failure.
- No music plays in flight.
- The OGG renderings from Triplane's `web_music/` are used. raylib's MOD
  player hangs while loading `deutch.mod`, `triplane.mod` and
  `aces.mod`: it measures a song by playing it through, and these jump
  back to their start.
- A new **Music volume** option (`music =` in the save file; 0 turns the
  music off).
- **Later:** the title, menus, chapter introductions and briefings play
  the Stukalied (1941), without restarting between them. It was made
  into `data/music/stukalied.mod` by `tools/audio2mod.py`, which cuts a
  recording into 8-bit sample chunks that the patterns trigger back to
  back.
  - The cut points follow jar_mod's own arithmetic, so the chunks join
    without gaps or clicks. A render made with jar_mod.h correlates
    0.97–0.998 with the recording and drifts 6.5 ms over 159 s.
  - jar_mod keeps a sample's length in bytes in 16 bits. A sample is
    therefore at most 64 KB, and 31 samples hold 2.5 minutes only at
    about 12 kHz (period 287), the sound of an old record.
  - The song ends by running off its last pattern, with no jump, so
    raylib can measure it; that takes about 110 ms.
  - An **All missions open** option (`all_missions =` in the save file,
  `--all-missions` on the command line) opens every campaign mission at
  once, in the campaign and in free flight; `campaign_unlocked()` honours
  it. Progress is still recorded. Test: `menu_jump_chapter4.script`.
- **Brake hint:** the dive-brake key (B) works the wheel brakes on the
  ground (it was the push key, which with Up as push made a late brake
  shove the nose into the runway; push still brakes, for old replays).
  Touchdown now says LANDED - HOLD <KEY> TO BRAKE, naming the key bound
  to push, for 2.5 s. The controls screen calls the action "PUSH / WHEEL
  BRAKE", and the README documents it. Braking stops the aircraft from
  about 300 km/h in roughly 100 px; unbraked, it rolls over 400 px.
  While the aircraft rolls faster than 600 (about 100 km/h) with the
  throttle under half and no brakes, `WARN_BRAKE` makes the HUD blink
  BRAKE: HOLD <KEY> in amber. It is off on a take-off run (throttle up)
  and while braking. Tested in `test_game`.
- **Engine sound:** it whined like a jet, for two reasons.
  - Pitch followed the airspeed (up to 1.45x and beyond in a dive). The
    Ju 87's constant-speed propeller holds its revs, so the pitch now
    follows the throttle (0.75x idle to 0.97x full) and a fast dive
    overspeeds it by at most 9%.
  - The 8-bit 11 kHz sample was played raw, and the mixer's simple
    upsampling mirrored it up to 9–11 kHz. It is now upsampled once at
    start-up to 44.1 kHz through a 3 kHz windowed-sinc low-pass, applied
    round the loop, with a cross-faded seam (`make_engine`, about 10 ms).
  - That made it too dull under power, so the engine now has two layers.
    - The soft loop (3 kHz) is the idle sound, unchanged in loudness.
    - A hard loop (pre-emphasis 0.8 into tanh saturation, drive 6, cut at
      5 kHz; spectral centroid about 1.1 kHz against 0.44 kHz) fades in
      with the throttle.
    - The pitch spans 0.88x idle to 1.37x full throttle (ENG_IDLE, ENG_RANGE in audio.c) and spools after
      the throttle over about half a second.
    - At full throttle the engine is about 1.4 times as loud as before.
- **Brake sound:** a synthesised loop (band-limited tyre scrub with a
  thin 1.5 kHz squeal) plays while the wheel brakes are on and the
  aircraft still rolls. Its volume and pitch fall with the speed, and it
  stops when the aircraft stands still (`player.wheel_braking`).
- **Pitch keys reversed (controls version 2):** like a control stick,
  Down pulls up (nose up) and Up pushes (nose down); keypad 2/8, the
  D-pad and the left stick follow. Menus still move with the arrows as
  drawn, and a rebound pitch key moves them like a stick (push = up).
  Save files now write `controls = 2`; a file without it has its pitch
  keys swapped once if they are the old defaults, and kept if the player
  rebound them. Tested in `test_game`.
- **F1 help:** F1 (`ACT_HELP`, formerly the unused `ACT_DEBUG1`) opens a
  controls screen over any state, listing the keys as bound now plus the
  fixed ones. While it is open `state_tick()` returns early: no
  simulation tick runs and none is recorded, so flights and replays
  resume exactly (`help_pause.script` ends where an uninterrupted flight
  does). F1, Esc or Enter closes it without passing the key on
  (`help_menu.script`). In flight it switches to the 320x200 layout and
  silences the loops. The title, briefing and controls screens mention
  it; the status line reports `help=`.
- **Killed-in-action music:** when the debriefing follows a sortie in
  which the aircraft was destroyed (`player.state == PS_DEAD`; the game
  has no bail-out, so the pilot is dead), it plays `MUS_KIA`,
  `data/music/kamerad.ogg`: "Ich hatt' einen Kameraden" (Uhland/Silcher,
  public domain) as synthwave in the original MIDI's form.
  `tools/mid2synthwave.py` plays the melody as `ichhatt.mid` does: its
  tempo (120 bpm, read from the file), its note lengths and its one
  verse (a pick-up and twelve bars of 4/4, 24 s), looping straight back
  to the pick-up, with nothing added before or after. Under it, in G
  major: a detuned-saw pad following half-bar chords, eighth-note bass
  and arpeggio, kick on one and three, gated-reverb snare on two and
  four, eighth hi-hats, a crash at bar 1.
  Synthesis is additive (band-limited, no scipy), with sidechain ducking
  after each kick, a dotted-eighth ping-pong delay and a convolution
  reverb. The tails wrap round onto the start, so the loop is seamless.
  Its mean level (-16 dB) matches the other tunes. The status line reports
  `music=`; `debrief_replay.script` expects 5 (killed) and
  `debrief_music.script` 4 (failed, pilot alive).
- **Airfield scenery (`src/airfield.c`):** every runway of 150 px or
  more gets a flagpole and a control tower beyond its far end and a
  hangar beyond its near end. A row that does not fit (world edge,
  water, a rail line, ground uneven by more than 8 px) moves to the other
  end, or is left out. The home field (`mission.home_x0..x1`) is German:
  `tower_de` (concrete, glass cab), `hangar_de` (steel, gable roof,
  sliding doors) and the swastika flag; any other runway is Soviet:
  `tower_su` (wooden watchtower), `hangar_su` (canvas tent hangar) and
  the hammer and sickle. The sprites and the two-frame flags (the free
  end flutters) come from `tools/mksprites.py`. They are drawn after the
  parallax and before the terrain, so the ground covers their sunk
  footings and every unit, aircraft and effect passes in front. They are
  scenery only: no collision or damage, and placing them uses no random
  numbers, so replays are unchanged (`test_airfield` checks this and the
  placement in 1-01 and the range).
- **Take-off message** names the bound keys (`player_key()`), so it says
  PULL (DOWN) after the pitch keys were reversed.
- jar_mod renders at 48 kHz. On an audio device at another rate raylib
    plays every MOD off pitch.

**Sound effects:**
- Sounds can have variants (crashes, splashes, nine soldiers' cries from
  Triplane), and each play varies its pitch a little.
- New effects:
  - a rifle shot;
  - a cry when a soldier falls (at most two per tick);
  - a heavier explosion for 500 kg and larger bombs.
- New synthesised loops:
  - **Bomb whistle:** the player's longest-falling bomb whistles, the
    tone dropping as it falls.
  - **Warning horn:** a fast beep for pull-up and a slow, low one for a
    stall.
  - **Air-raid siren:** when the alarm goes up at a field with parked
    fighters, it winds up, wails for 16 s and runs down there.
- Distance falloff and stereo pan scale with the view width, so the edge
  of a full-resolution view sounds like the edge of the retro one.

**Screen shake and palette:**
- Hits on the aircraft shake the view (1–4 px) and tint it red
  (`fx_hurt`, fading in about half a second).
- A BK 3.7 shot shakes the view by its recoil.
- Missions can set `light = dawn|dusk`. A low sun regrades the sky, the
  clouds, the smoke and the landscape; fire, flak and tracers keep their
  own colours. 1-01 (a dawn raid) and 3-02 (at dusk) use it.
- `palette_season` now starts from the base palette, so a mission's
  light never carries over to the next.

**Balance pass:**
- Measured with two probes on every campaign mission:
  - level flight over the first target at 60, 150, 300 and 500 px;
  - the airfield-dive script started over it.
- The difficulty rises through the campaign until chapter 4, which was
  the easiest: its tank columns drove away from all of their flak.
- 4-01 gains a DShK and a 61-K along the line of advance. 4-02, the last
  mission, gains two DShKs and a 61-K and now has the densest flak in
  the campaign.
- A low G-1 pass over the first echelon now costs 30–60 hits' worth of
  fire instead of none.
- Klin (2-02) stays harsh for anyone who loiters at medium height, but a
  dive survives it.

**Tests:** 14 new unit checks for replays:
- a stable checksum;
- input-change compression and menu keys left out;
- a file round trip;
- playback that ends in the recorded state;
- a different flight giving a different checksum;
- the view width in the record;
- missing files and other versions refused.

Also new: palette checks (the hit tint, dusk, fire keeping its light,
the reset), music-volume option and save-file checks, and three scripted
flights (`debrief_replay`, `attract_demo`, `attract_back`).

Next: play-testing for the release.

---

### Release tooling (done)

`tools/release.sh` (or `make release`) builds the packages in `dist/`:
Linux x86-64 (a tarball), Windows x86-64 (a zip, cross-compiled with
MinGW-w64 or `zig cc`) and the web (emscripten, natively or in the
`emscripten/emsdk` container). raylib 6.2 is built from its pinned
source for each target, so nothing but the system's GL and C libraries
is needed at run time. The version comes from the file `VERSION`
(`STUKA_VERSION`, on the title screen and `--version`).
`.github/workflows/release.yml` builds and tests all three on every
push and publishes a GitHub release for a tag `v<VERSION>`.

Platform hooks for it (plat.h): `plat_find_data()` changes to the
program's directory when `data/` is not in the working directory;
`plat_file_restore()`/`plat_file_saved()` keep the save file in the
browser's localStorage on the web, whose file system is in memory. On
the web the main loop stays as it is: built with `-sASYNCIFY`, raylib's
`WindowShouldClose()` yields to the browser every frame, and the frame
limiter is off (`SetTargetFPS(0)`), since it would only busy-wait.

## 14. Testing

- **Unit tests** (headless with `plat_null.c`): fixed-point math, trig table
  symmetry, INI parsing, flight-model invariants (terminal velocity with the
  brakes out is below `vne`; stall speed is in the expected range), blast
  damage falloff and armour direction.
- **Replay regression**: recorded `.rep` files are replayed headless and the
  final state checksum is compared, using a CRC like Triplane's
  `do_debug_trace` in `crc32_le`. Any unintended physics change breaks the
  checksum.
- **Asset check**: `tools/palcheck` runs in `make test` and checks that every
  PNG uses only palette colours.
- **Build check**: CI builds the game code with `-std=c89 -pedantic -Werror`
  under both gcc and clang.

---

## 15. Open questions

1. ~~**License**~~: decided. GPLv3-or-later (see §2).
2. **Vertical scale**: is the 1024 px high world with the ×4 altimeter right,
   or do dives need more height (1536 px)?
3. Should the **Ju 87D** be a separate variant, or should the campaign use
   B-2 and G-1 only to keep the scope down?
4. ~~**Friendly units and escorts**~~: done (§6.4).
5. **Two-player mode** (shared screen co-op, or Stuka against a Soviet
   fighter) as a stretch goal?
6. **Aspect ratio**: square pixels by default, or 4:3 VGA-style stretch by
   default?
