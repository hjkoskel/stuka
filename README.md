# Stuka

Designed by Henri Koskela, inspired by Triplane Turmoil.

A retro side-view dive bomber game: fly a Junkers Ju 87 on the Eastern
Front (1941–1944) and attack Soviet airfields, factories and armour, and
fly with the Finns on the Karelian Isthmus in the summer of 1944.
320×200, 256 colours, written in C89 with raylib.

See `stukaIMPLEMENTATION.md` for the design and the milestone plan.
See `HISTORY.md` for the historical facts the game states, checked against
sources, with the errors still to correct.

## Building

Requires a C compiler, make, raylib 5 or newer (found through pkg-config,
or given with `make RAYLIB_CFLAGS=... RAYLIB_LIBS=...`) and Python 3
(only to regenerate sprites). Release packages: see Releases below.

    make            # builds ./stuka and ./stuka_headless
    make test       # unit tests, scripted test flights and replays
    make replays    # record the regression replays and demos again
    ./stuka         # run from the project directory

`stuka_headless` runs without a window, for tests and screenshots:

    ./stuka_headless --script tests/dive_bomb.script --ticks 2000 \
        --trace 30 --shot 1890:boom.png

Both binaries take `--mission ID` to start a mission directly (`--brief`
shows its briefing first) and `--plane ID` to fly another aircraft.
`stuka_headless --wave la5,2,right,300` sends in a fighter wave at the start.

`--record FILE` saves the replay of the first sortie flown, and
`--replay FILE` plays one back and reports at the end whether it ended
exactly as recorded (`replay=ok` or `replay=diverged`). A replay stores
only the start (mission, aircraft, the options that change the game) and
the input of each tick: the simulation is deterministic. `make test`
plays the replays in `tests/replays/` and the demos in `data/demos/`, so
an unintended change to the game's behaviour fails the tests; after an
intended one, `make replays` records them again from the scripts.

## Releases

    make release          # make test, then all three packages
    make release-linux    # or one at a time
    make release-windows
    make release-web

The packages go to `dist/`, named after the version in the file
`VERSION` (shown on the title screen, and by `stuka --version`):

| Package | Contents | Runs on |
|---|---|---|
| `stuka-V-linux-x86_64.tar.gz` | `stuka`, `data/` | x86-64 Linux with X11 or XWayland and OpenGL 3.3 |
| `stuka-V-windows-x86_64.zip` | `stuka.exe`, `data/` | Windows 10 and 11, 64-bit; no DLLs to install |
| `stuka-V-web.zip` | `index.html`, `index.js`, `index.wasm`, `index.data` | browsers with WebGL, served over HTTP |

The web build is also copied into `docs/` (the same four files and a
`.nojekyll`), for GitHub Pages, which serves either the root of a
repository or its `docs/` folder. Commit `docs/` after `make
release-web`, and set the repository's Settings > Pages > Source to
"Deploy from a branch", your branch, folder `/docs`. Other files in
`docs/` are left alone. Each release adds about 5 MB to the
repository's history.

Each package also holds this README, `HISTORY.md` and `COPYING`. The
desktop programs find `data/` next to themselves, so they can be started
from anywhere; the high scores and options (`stuka.sav`) are kept there
too. The web version keeps them in the browser's local storage, and
takes command line options in the address
(`index.html?args=--mission%20range`). Try it locally with
`make serve-web` and <http://localhost:8000/>; opening `index.html` as a
file does not work. In the browser the page keeps the game's keys (F1 to F10,
the arrows, space, and Ctrl or Alt with a letter) from the browser;
F11 is the browser's own fullscreen, as is the fullscreen option, and
F5 and F12 still reload and open the developer tools.

`tools/release.sh` does the work. It downloads the raylib source (version
and checksum pinned in the script) into `build/deps/` once, and builds
it for each target, so a package never depends on the raylib of the
build machine. It needs:

- Linux: a C compiler, and the X11 and OpenGL headers (Debian/Ubuntu:
  `libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
  libgl1-mesa-dev`). The binary links glibc dynamically, so build on the
  oldest distribution you want it to run on.
- Windows: `x86_64-w64-mingw32-gcc` (MinGW-w64), or else `zig`
  (`zig cc -target x86_64-windows-gnu`).
- Web: `emcc` (activate emsdk first), or else podman or docker, with
  which the script runs emcc in the `emscripten/emsdk` container (the
  version pinned in the script; override with `EMSDK_IMAGE`).

`.github/workflows/release.yml` builds all three on GitHub for every
push and pull request, runs the tests, and when a tag `v<VERSION>` is
pushed publishes the packages as a GitHub release:

    echo 1.0.0 > VERSION      # and commit it
    git tag v1.0.0 && git push origin v1.0.0

## Playing

The title menu offers:
- **Campaign:** six chapters flown in order. Each mission opens once
  the one before it has been accomplished; losing the aircraft after the
  objectives also counts.
- **Free Flight:** the target range, plus any mission the campaign has
  opened.
- **High Scores:** the five best scores for each mission.
- **Options:**
  - difficulty (Easy: the flak and fighters aim worse and hits do less
    damage)
  - automatic pull-out and aiming aid at take-off
  - **all missions open:** no restrictions; any campaign mission,
    chapter 4 included, can be flown at once (`--all-missions` turns it
    on from the command line). Progress is kept; turning it off locks the
    unflown missions again
  - sound and music volume, and fullscreen
  - **controls:** every flight key can be rebound

Left alone, the title screen plays demo flights after 25 seconds; any
key brings it back. After a sortie, **V** on the debriefing screen plays
the whole sortie again (Enter or Esc returns early).

Airfields have a control tower, a hangar and a flag beyond the ends of
the runway: at your home field a concrete tower, a steel hangar and the
German war-time flag; at Soviet fields a wooden watchtower, a canvas
hangar and the red flag with hammer and sickle. They stand back from the
strip as scenery: you fly past them and your bombs do not hit them.

Dawn and dusk missions are drawn in their own light. The title, menus and
briefings play the Stukalied of 1941; there is no music in flight: the engine, the
siren and the wind are the soundtrack. After a success the debriefing
plays the old German national anthem (Haydn's melody, from GERMANY.MID);
after a failure, or if the pilot was killed,
"Ich hatt' einen Kameraden" as synthwave.

`tools/audio2mod.py INPUT OUT.mod` turns a recording (anything ffmpeg
reads) into a MOD that raylib plays, for example:

    python3 tools/audio2mod.py stukalied.mp4 data/music/stukalied.mod --title "Stukalied 1941"

`tools/mid2synthwave.py TUNE.mid OUT.ogg` renders the melody of a MIDI file
as synthwave at the file's own tempo and form (numpy and ffmpeg):

    python3 tools/mid2synthwave.py ichhatt.mid data/music/kamerad.ogg

The success tune is GERMANY.MID played by fluidsynth with a Roland
Sound Canvas (SC-55) sound font, silence trimmed from both ends:

    fluidsynth -ni -g 0.6 -r 44100 -F germany.wav Roland_SC-55.sf2 GERMANY.MID
    ffmpeg -i germany.wav -af "areverse,silenceremove=start_periods=1:start_threshold=-60dB,areverse,silenceremove=start_periods=1:start_threshold=-60dB,volume=-2dB" -c:a libvorbis -q:a 5 data/music/germany.ogg

The game keeps options, progress and high scores in `stuka.sav` in the
directory it runs from. Delete the file to start the campaign again.

| Chapter | Mission | Aircraft | Task |
|---|---|---|---|
| Training (May 1941) | 0-01 Training Flight | Ju 87B-2 | Take off, bomb practice targets, land |
| Barbarossa (June 1941) | 1-01 Airfield at Dubno | Ju 87B-2 | Destroy six parked I-16s and the fuel dump |
| | 1-02 The Road to Minsk | Ju 87B-2 | Catch a retreating column on the road |
| Before Moscow (1941) | 2-01 Railway Station at Vyazma | Ju 87B-2 | Destroy two locomotives and the station |
| | 2-02 Rail Junction at Klin | Ju 87B-2 | Stop two trains in the snow, under heavy flak |
| Stalingrad (1942) | 3-01 The Tractor Factory | Ju 87B-2 | Destroy three workshop halls |
| | 3-02 The Volga Crossing | Ju 87B-2 | Sink five troop barges before they land |
| Kursk (July 1943) | 4-00 The Pakfront at Cherkasskoye | Ju 87D-5 | Silence dug-in anti-tank guns ahead of our Panzers, with a Bf 109 escort (5 July) |
| | 4-01 Tank Hunt at Kursk | Ju 87G-1 | Stop seven tanks before they reach the German lines |
| | 4-02 The Tank Field at Prokhorovka | Ju 87G-1 | Stop ten tanks in two echelons with 24 shells |
| Karelian Isthmus (June–July 1944) | 5-01 Fuel Trucks at Tali | Ju 87D-5 | Burn four fuel trucks and stop the tanks (Tali, 28 June) |
| | 5-02 Two Minutes to Four | Ju 87D-5 | Dawn strike on the start positions at Ihantala, then stop the attack (3 July) |
| | 5-03 The Vuoksi Crossing | Ju 87D-5 | Silence the Ayrapaa artillery and sink assault boats (Vuosalmi, 9 July) |

Chapter 5 follows Gefechtsverband (Lento-osasto) Kuhlmey, the Luftwaffe
battle group that flew from Immola in support of Finland from 17 June to
23 July 1944, with the Ju 87D-5s of I./SG 3. The dates, places and
events of its missions follow the Wikipedia articles on the unit and on
the battles of Tali-Ihantala and Vuosalmi (and Hannu Valtonen's book
"Lento-osasto Kuhlmey", 1991, which they cite); the forces on screen are
scaled down to a single aircraft's view.

Missions are text files in `data/missions/`, listed in
`data/missions/index.txt`, with briefings in `data/briefings/`. The
campaign's chapters, introductions and ending are in `data/campaign.txt`.
Each mission file describes the terrain, the units, the objectives and
timed or triggered events; `data/missions/2-01.txt` is a commented example.

After the briefing, Enter opens the aircraft dialog: choose one of
thirteen aircraft with Up/Down (the dialog shows the weapons and a line
about the one chosen). It opens on the aircraft the mission was planned
for (marked PLANNED FOR THIS MISSION), so Enter alone takes off in that
one; Esc goes back to the briefing.

The Ju 87D-5 is faster and tougher than the B-2 and carries the same
bombs, but two 20 mm MG 151/20 cannon replace the MG 17s: they fire
slower and hit harder. Their shells go through trucks and boats, and
also through a tank's engine deck (any T-34 from above; a KV-1 only
from close in) or a T-34's rear from close range, though never its front
plate. That is how Hans-Ulrich Rudel and other D-series pilots killed
tanks with the 20 mm: a T-34 takes about seven hits. Hits on armour say
RICOCHET, HIT or KILL. The D-5 has no siren.

The Ju 87G-1's cannon shells pierce a tank's engine deck and rear, but
glance off the front plate unless fired from close in; each hit says
RICOCHET, HIT or KILL. F2 shows where the next shell will strike (green:
it will penetrate).

### Our own tanks and the escort

Some missions are flown in support of our own troops. German tanks are
dark yellow, with a white cross on the side and a red air-recognition
panel on the rear deck; Soviet ones are olive green. Tanks and anti-tank
guns of the two sides fight each other on their own: they halt to fire,
and a dug-in gun stays unseen by our tanks until it opens fire, or they
are close. What they destroy scores nothing for you, and a lost Panzer
is announced (WE HAVE LOST A PANZER IV). Bombs and bullets that destroy
one of ours cost twice its points, as with any of our positions.

A mission may give you an escort: German fighters that join you once
you are in the air (ESCORT JOINING) and fly above and behind you, top
cover that stays high when you dive. When Soviet fighters come near they
break formation and take them on, the one on your tail first; Soviet
pilots turn on an escort that gets on their tail. Your guns and your
rear gunner never hit an escort, and green arrows at the edge of the
view show where they are (red: the enemy). They can be shot down, and
they go home when out of ammunition; while you are on the ground they
circle overhead. The debriefing counts their kills (BY YOUR ESCORT).

In 4-00, on the first day of Operation Citadel, the Panzers of
Grossdeutschland roll on Cherkasskoye. Eight anti-tank guns wait for
them, dug in and silent. Unaided, the Panzers get through, but lose two
of their five tanks; four must survive. Silence six of the guns before
the tanks arrive, with bombs or the 20 mm, and they come through. Two
Bf 109 G-6s of JG 52 fly as your escort against the La-5s and Yaks.

### Soviet aircraft

| Type | From | Top speed | How it fights |
|---|---|---|---|
| I-16 | 1941 | 466 km/h | Slow and agile: stays in a turning fight |
| Yak-1 | 1941 | 540 km/h | Diving passes, then zooms back up |
| La-5 | 1943 | 600 km/h | Diving passes; tough, with heavy guns |
| La-7 | 1944 | 660 km/h | Faster than any Stuka and most 109s, three 20 mm guns |
| Yak-3 | 1944 | 640 km/h | Small and light, the best turner of them all |
| Il-2 | 1941 | 400 km/h | Ground attack: dives on *our* tanks and troops with 23 mm cannon and bombs |

The Il-2 Shturmovik does not come after you. It goes for German units
on the ground, in shallow dives, firing its cannon and dropping its
bombs in pairs; whatever it destroys is lost to you. It is slow, but
armoured: three times the damage of a La-5 brings it down. Its gunner
looks back with a 12.7 mm machine gun, so attack from below or from the
front quarter, or with the Stuka's own 20 mm. An Il-2 attacks the Panzers
in 4-00 and the Finnish line in 5-02; shooting one down scores 150.

The La-7 and the Yak-3 are not yet in a campaign mission: they reached
the front in summer 1944, mostly away from the Karelian Isthmus where
the 5-xx missions take place. Meet them on the target range:
`stuka --mission range --wave la7,2,right,300` (or `yak3`).

### Fighters and the jet

Every mission can also be flown in a German fighter. They are faster
and more agile than any Ju 87 but carry fewer bombs, have no dive brakes
(B does nothing, and so there is no automatic pull-out), no siren and no
rear gunner. Bombs hang on an ETC rack, not on the Ju 87's swinging
crutch, so they cannot hit the propeller. The undercarriage is drawn
down on the ground and just after take-off. Where a type has two groups
of guns, Space fires both and the panel shows each (`20M800 13M950`).

| Aircraft | Guns | Bombs | Top speed | Notes |
|---|---|---|---|---|
| Bf 109 E-7 | 2 × MG 17, 2 × MG FF | SC 250 | 545 km/h | The 1941 fighter-bomber; light and agile |
| Bf 109 F-4 | MG 151/20, 2 × MG 17 | SC 250 | 610 km/h | The cleanest Bf 109 |
| Bf 109 G-6 | 2 × MG 131, MG 151/20 | SC 250 | 625 km/h | The workhorse of 1943–44 |
| Bf 109 K-4 | 2 × MG 131, MK 108 | SC 250 | 695 km/h | The last Bf 109; one 30 mm gun |
| Fw 190 A-4 | 2 × MG 151/20, 2 × MG 17 | — | 630 km/h | BMW 801 radial; rugged |
| Fw 190 A-8 | 4 × MG 151/20, 2 × MG 131 | — | 640 km/h | Heavy, tough, hard hitting |
| Fw 190 F-8 | 2 × MG 151/20, 2 × MG 131 | SC 500, 4 × SC 50 | 590 km/h | Armoured ground attack: the Ju 87's successor |
| Fw 190 D-9 | 2 × MG 151/20, 2 × MG 131 | — | 690 km/h | The long-nosed "Dora", Jumo 213 in-line engine |
| Me 262 A-1a | 4 × MK 108 | — | 870 km/h | Jet: slow off the runway, unbeatable past 550 km/h; poor in a turn |
| Me 262 A-2a | 2 × MK 108 | 2 × SC 250 | 835 km/h | The "Sturmvogel" fighter-bomber |

Top speeds are in level flight near the ground, within about ten per
cent of the real aircraft's. The 13 mm MG 131 sits between the MG 17
and the 20 mm cannon; the early MG FF is a slow 20 mm with small drums;
the 30 mm MK 108 fires slowly over a short range, but a single hit
brings down any Soviet fighter. Of the fighters' guns, the MG 151/20
and the MK 108 go through a T-34's engine deck (the MG 151/20 also
through its rear, from close in); the MG 17, MG 131 and MG FF bounce off
all tank armour. The jets' thrust
hardly falls off with speed. A propeller pulls hardest when slow, so
off the runway a piston fighter gathers speed faster, but past about
550 km/h the Me 262 out-accelerates every one of them: 600 km/h in
about two seconds from take-off speed, on to 870 km/h. Close the
throttle and the drag slows it as quickly. Its turbines spool up and
down slowly.

Each aircraft sounds like its engine: the Ju 87's Jumo 211, the
smoother, higher-revving Daimler-Benz V-12s of the Bf 109, the low,
gruff BMW 801 radial of the Fw 190 A and F, the hard Jumo 213 of the
D-9, and the Me 262's whining Jumo 004 turbojets, two turbines beating
against each other over the roar of the exhaust.

Attacking an airfield raises the alarm: its parked fighters take off one
at a time, unless craters block the runway. A fighter that got away is
still a target: the counter shows it (TARGETS 9/10, 1 IN THE AIR), and it
stays over its airfield, circling when out of ammunition, until you shoot
it down. Your rear gunner covers the
sky above and behind the tail (**GNR** on the panel); enemy pilots know
it and come in from below.

## Display

Options > Display in flight chooses how the battle is drawn:

- **Retro 320x200** (the default on Linux and Windows): the classic picture, scaled up to fill
  the window. More than about 840 m above the ground, where the aircraft
  would reach the top edge of the view, the view zooms out 2:1 (two
  world pixels to one screen pixel) to show the ground and the sky
  around you; it zooms back in only below about 600 m, so flying along
  the threshold does not make it switch back and forth. The panel and
  text stay sharp.
- **Full resolution** (the default in the browser): the battle is drawn 1:1 in the window's own
  pixels. Sprites keep their size, so a bigger window shows more of the
  battlefield; on a 4K screen you see a whole stretch of the front at
  once. Resize or maximise the window and the view follows.
  - Only the instrument panel and the text are scaled up. The UI size is
    automatic (about 3x at 1080p, 4x at 1440p, 6x at 4K) or 1x–8x, chosen
    in the options.
  - Menus and briefings stay 320x200.

F10 switches between the two in flight. The choice never changes the
game itself; only how much of it you see.

## Controls

These are the defaults; Options > Controls rebinds them. The arrow keys
and the keypad (8/2/4/6) always work as well, and so does a gamepad.
F1 shows them on screen at any time, with the keys as bound now; the
game waits behind the help until F1, Esc or Enter closes it.

Pitch works like a control stick: Down (pulling the stick back) raises
the nose, Up (pushing it forward) lowers it. On a gamepad the left stick
and the D-pad do the same. A save file from before this change has its
default pitch keys swapped once; keys you rebound yourself are kept.

| Action | Keys |
|---|---|
| Pitch: pull up (nose up) / push (nose down) | Down / Up |
| Wheel brakes (on the ground) | B, held |
| Roll over, turn around on the ground | Left / Right or X |
| Throttle | A / Z |
| Guns | Space |
| Bomb (centreline first, then wing bombs) | Ctrl or Enter |
| Dive brakes (in the air, Ju 87 only) | B |
| Automatic pull-out on/off | C |
| Aiming aid / debug info | F2 / F3 |
| Help: the controls on screen | F1 |
| Pause / menu / restart after a crash | P / Esc / R |
| New aircraft after a crash (mission goes on) | Space |
| Change aircraft (standing on the home runway) | Enter |
| Display: retro 320x200 / full resolution | F10 |
| Watch the replay (debriefing) | V |
| Fullscreen / screenshot | F11 / F12 |

**Landing:** touch down wheels first, gently and below about 450 km/h,
then hold B (the dive-brake key) to brake: on the ground it works the
wheel brakes, and the message LANDED - HOLD B TO BRAKE reminds you. It
is not the push key, so holding it through a last bounce cannot shove
the nose into the runway. While you roll faster than about 100 km/h
with the throttle back and no brakes on, the HUD blinks BRAKE: HOLD B
(the key you bound to the dive brakes). The
brakes squeal and scrub while they work, quieter as the aircraft slows. Braking
stops the aircraft from landing speed in 3–4 seconds; rolling free, it
runs off the end of the runway into the trees. Dive brakes left out
after touchdown also slow the roll.

Landing and stopping on the home airfield rearms, refuels and repairs the
aircraft. Most missions are only complete once you have landed there.
After the rearm the aircraft dialog opens and the mission waits: Enter
or Esc keeps the aircraft you landed in (it is highlighted), or choose
another type with Up/Down and Enter, and it stands ready on the same
spot of the runway. The score and everything destroyed so far are kept.
Whenever the aircraft stands still on the home runway, before the first
take-off too, Enter opens the same dialog (ENTER = CHANGE AIRCRAFT shows
at the bottom of the view).

**Lost aircraft:** when you crash or are shot down, the guns key (Space)
continues the mission in a new aircraft on the home runway. The aircraft
dialog opens first, on the type you lost: Enter or Esc keeps that type,
Up/Down and Enter choose any other of the thirteen. Everything
you destroyed stays destroyed, the score is kept and the mission clock
runs on, but each lost aircraft costs 150 points; the debriefing counts
them. R starts the mission again from the beginning instead.

## Commodore 64

`c64/stuka64.d64` is **Stuka64**, a version for the **PAL Commodore 64**: the
whole campaign with its 13 missions and the target range, all 13 aircraft
and the fighters, with sound and the title music on the SID. Start it in an
emulator, for example [VICE](https://vice-emu.sourceforge.io/):

    x64sc -pal c64/stuka64.d64

or on a C64 with a joystick in port 2 and a 1541, 1541-II, 1570 or 1571:

    LOAD"*",8
    RUN

The picture comes after about 15 seconds and the menu after about 50, thanks
to a fast loader. Other drives work too, with the KERNAL's slower loading. NTSC
machines get a message: the game is timed for PAL. It has been tested in VICE,
not yet on real hardware.

| Control | |
|---|---|
| Joystick down, up | Pull up, push |
| Joystick left, right | Roll over, or turn |
| Fire | Guns |
| Fire twice quickly, or SPACE | Drop a bomb |
| C= | Dive brakes; on the ground, push for the wheel brakes |
| + and - | Throttle |
| 1 | Aiming aid |
| RUN/STOP | Pause; then Q gives up the mission |

The menus also take the cursor keys and RETURN. HOW TO FLY in the menu
explains take-off, dive and landing. Options, progress and high scores are
saved on the disk, so it must not be write-protected.

What is simpler than here: 25 instead of 30 steps per second, 304x160 pixels
in 16 colours, everything that moves is drawn at 60 % of its size, and there
are no replays. The rules, missions, aircraft data and the danger of the
defences follow this version and are checked against its code.

To build it, install cc65 2.18, VICE (for `c1541` and the tests), Python 3
with NumPy and Pillow, and what this version needs:

    cd c64
    make d64        # build/stuka64.d64
    make run        # in VICE
    make test       # the C64 code's references on the PC, and the balance
    make vice-test  # the 6502 code against the references, in VICE
    make release    # all disk tests, then stuka64.d64

`C64PORTPLAN.md` describes the design and what was built.

## Credits and licence

Stuka was designed by Henri Koskela, inspired by Triplane Turmoil
(Dodekaedron Software Creations, 1996).

Stuka is free software under the GNU General Public License version 3 or
later; see `COPYING`.

Stuka uses Triplane Classic as its reference and reuses parts of it.
Triplane Classic is a port of Triplane Turmoil by Markku Rankala,
Teemu J. Takanen and Henrikki Merikallio, with contributions from Risto
Puhakka, Antti Lehtoranta and Mikko Kinnunen; the SDL port is by Timo
Juhani Lindfors, Teemu J. Takanen and Riku Saikkonen, and the SDL2 port by
the Suomipelit organisation. Copyright (C) 1996, 1997, 2009 Dodekaedron
Software Creations Oy, licensed under the GNU GPL version 3 or later.
Reused assets are listed in `data/CREDITS.txt`.

Stuka is not Triplane Turmoil and is not endorsed by its authors.
