# Scout: X-Wing and TIE Fighter on the Tanmatsu

**X-Wing: go, with cuts.** OpenXW holds a complete path for the 1994 CD-ROM game that draws menus and flight on
the CPU into an 8-bit picture of 320x200. It was built without any GPU code, started by script on the PC, and flew
133 missions with the owner's data. The busiest mission takes 3.0 million host instructions a picture (median)
and 4.8 million (95th percentile): 12 and 19 ms on the badge at the rate below. Heap peak 9.9 MB, code 1.28 MB.

**TIE Fighter: go, with cuts.** OpenTIE does the same for the 1995 CD-ROM game, in 320x200 or 640x480. All 105
missions flew at 320x200. Worst mission: 2.9 million instructions (95th percentile, 12 ms) at 320x200 and
5.4 million (22 ms) at 640x480. Heap peak 5.4 MB in flight and 6.5 MB in the opening film, code 1.00 MB.

**The cuts, for both:** the 1998 Windows edition, the remaster (GPU, C++), the settings pages, the MT-32, SC-55
and FluidSynth music. The OPL emulator must be replaced by the DOSBox one: with the engine's own emulator, sound
alone would take 68% (X-Wing) or 120% (TIE Fighter) of a core.

**One port cannot simply carry both, but one repository can:** two apps on one platform layer.

Scouted 2026-12-26 on a PC only. Nothing ran on the badge and no badge command was given. No port code exists.
Engines, unchanged submodules: `OpenXW` f9c98bd (2026-12-20) and `OpenTIE` 8b24fb9 (2026-10-04). Game data:
the owner's GOG installers, unpacked with `unzip` and never run, in `gamedata/` (git-ignored).

Words used below: **measured** = counted or built here; **read** = found in the code or a file, not run;
**estimate** = worked out from those. Milliseconds are always an estimate: host instructions times
**4.0 ms a million**, the rate that was measured on the badge for an emulator core in plain C.

## 1. Can a flight be drawn without a GPU? Yes

| | X-Wing (1994 data) | TIE Fighter (1995 data) |
|---|---|---|
| Renderer (read) | `src/xw_dos94/render/`: integer scan-line renderer, flat and Gouraud faces | `src/tie/drawpol.c`, `trace2.c`, `xtrans2.c`, `rtsvga2.c` |
| Draws into (read) | `Dos94_display->screen`, 8-bit | `vesa_buff_gbl`, 8-bit |
| Size (measured) | 320x200 | 320x200, or 640x480 (the original game's own choice, `f_res`) |
| Hand-over (read) | one 8-bit layer with 256 colours: `Dos94Display_Submit()`; menus: `XwLandruLayer_Submit()` | the same: `TieClassicLayer_Submit()` |
| x86 assembly (read) | none found | none found |

- The classic mode ends in **one** call, `Aeron_SubmitPixelLayer()`, with a pointer to 8-bit pixels and a palette.
  X-Wing adds a small RGBA picture for the mouse pointer. A port replaces that call with the panel.
- The GPU functions were replaced by stubs that report a call. X-Wing called none in the 133 missions. TIE Fighter
  called two that set the shape of the window.
- X-Wing waits at the start of a flight until the GPU remaster says that its models are loaded. A port must call
  `XwFlightLoading_End()` instead (`pc/xw_main.c`), or every flight stays black.
- `src/xw/render/sw3d.c`, named in the task, belongs to the **1998** game. It is not the file to use.

Screenshots were looked at: registration, concourse, combat room, briefing, hangar, transit films, training
course and flight in X-Wing; logo, opening film, registration, goals page and flight in both sizes in TIE Fighter.

## 2. What a build needs

| Part | Needed for the 1994/1995 path? | How it goes out |
|---|---|---|
| SDL3 GPU, shaders, shadercross, FSR, `*_remaster` (C++) | no | not in the source list |
| FFmpeg | no (1998 music from Ogg files) | not in the source list, stubs |
| zstd | no (textures of the remaster) | not in the source list |
| SC-55 (C++), MT-32 (C++), FluidSynth | no | build options of iMUSE |
| SDL3 (window, input, audio, files) | about 90 functions, all in `aeron/src` and `aeron/src/compat`; none in the games, Landru or iMUSE (measured) | the port's own platform layer |
| 1998 game code | partly: X-Wing's rules and AI (`src/xw`) serve both editions | the linker drops what is not called |
| libyaml | the settings file | can stay (40 KB) |

Upstream's CMake files have no switch for this. `pc/gen.py` reads their source lists and builds the parts that are
wanted, with **no source patch**. The changes below are patches made from outside (`pc/patch.py`).

## 3. Memory

Heap, 32-bit PC build, all allocations counted (measured):

| | X-Wing | TIE Fighter |
|---|---|---|
| Start-up and menus | 6.0 MB peak | 0.5 MB at registration, **6.5 MB peak** in the opening film (one 6.1 MB file read whole) |
| Flight, highest of all missions | **9.9 MB** (MAX101X) | 4.2 MB at 320x200, **5.4 MB** at 640x480 (B13M4MM) |
| Largest blocks | 4.2 MB pool at the start, 1.4 MB replay buffer, 1.1 MB music queue | the opening film's file; pictures of 307 KB |

Static data, RV32 link (measured), and what can go:

| | X-Wing | TIE Fighter |
|---|---|---|
| `.bss` as it is | 5.72 MB | 15.31 MB |
| of it for the GPU remaster or the 1998 game | 4.33 MB (`xw_runtime/snapshot`: `owners`, `sources`, `saved`, `slots`, `pending`) | 12.59 MB (two shade tables in `tie98_texture_cache.c`) |
| after the cut (estimate) | 1.4 MB | 2.7 MB |
| **Heap and static together, after the cut (estimate)** | **11.3 MB** | **9.2 MB** |

Both fit in 21 to 25 MB. X-Wing fits even without the cut (15.7 MB); TIE Fighter without it is at the limit
(21.8 MB). The PC test host itself is 0.95 MB of static data that these figures do not contain.

## 4. CPU

Instructions a picture (`perf_event_open`, user mode, `-m32 -O2`), one game tick and one picture every 33 ms.
`memset` and `memcpy` were replaced by loops of 32-bit stores, because the host does a kilobyte in a few vector
instructions. Each mission ran for 48 s (X-Wing) or 42 s (TIE Fighter) of game time.

| | Missions | Median mission: p50 / p95 | Busiest p50 | Busiest p95 | Highest p99 |
|---|---|---|---|---|---|
| X-Wing 320x200, with the patch below | 133 | 1.19 / 2.09 M | 3.01 M = 12 ms (T5M18WB) | 4.80 M = **19 ms** (T5M18WB) | 5.53 M = 22 ms (MAX20) |
| TIE Fighter 320x200 | 105 | 1.04 / 1.40 M | 2.09 M = 8 ms (B11M7MW) | 2.93 M = **12 ms** (B12M5MM) | 3.12 M = 12 ms |
| TIE Fighter 640x480 | 104 | 1.07 / 1.51 M | 2.60 M = 10 ms (B13M5AW) | 5.42 M = **22 ms** (B8M2DM) | 7.31 M = 29 ms (B12M5MM) |
| Menus, X-Wing | | 0.15 / 1.59 M | | 6 ms | 49.7 M once (loading) |
| Films and registration, TIE Fighter | | 0.29 / 0.82 M | | 3 ms | |

- A 60 Hz picture has 4.2 million instructions. In 132 of 133 X-Wing missions the 95th percentile is under that.
- **One easy win in X-Wing:** the renderer cleared 15 KB of face lists for every line of the picture, 2.5 MB a
  picture. Clearing only the lists in use took the busiest mission from 3.85 to 3.11 M (mean) with the same
  checksum over all pictures (measured, two missions).
- **Double precision:** none in the renderers, the game rules or iMUSE's mixing (measured: no call to the
  soft-float routines in those objects). It is in the set-up of the sound filter and in the snapshot for the GPU.
- One TIE Fighter mission (HG3M) is missing at 640x480: its run was cut off by an edit of the run script. It ran
  without an error afterwards.
- The missions were flown by a script that hardly fights. A long dogfight with explosions was not measured.
- **The rate is the weak point.** It comes from an emulator core with small tables. These renderers walk lists of
  edges and faces that would lie in PSRAM. At twice the time (estimate, no source) the busiest X-Wing mission is
  at 24 to 38 ms, still 26 pictures a second or more.

## 5. Code size (measured)

RV32 `-Os`, `-ffunction-sections`, linked with unused functions dropped, without ESP-IDF and BSP:

| | text and constants | data | Largest parts |
|---|---|---|---|
| X-Wing | 1,276,252 | 49,892 | game rules and 1998 rest 552 KB, 1994 renderer and menus 226 KB, runtime 184 KB |
| TIE Fighter | 1,001,326 | 53,608 | game 495 KB, runtime 115 KB, 1998 rest 65 KB |

Two files of the PC host did not compile for the badge's processor and are not in these sums. With about 0.6 MB
for ESP-IDF, BSP and the platform layer (estimate) the apps are 1.9 and 1.7 MB: **no plugin is needed**.
The compiler takes `int32_t` for `long`; the build needs it as `int` (as in tanmatsu-darkforces).

## 6. Sound

iMUSE is complete C code: adaptive music, digital effects and speech in one mixer. Instructions per 33 ms (measured)
at 22050 Hz output and share of one core (estimate):

| | Engine's emulator (nuked-opl3-fast) | DOSBox emulator (from tanmatsu-blood) |
|---|---|---|
| X-Wing, AdLib, 9 voices | 5.66 M = 23 ms, 68% | **0.61 M = 2.4 ms, 7%** |
| TIE Fighter, OPL3 | 10.0 M = 40 ms, 120% | **1.67 M = 6.7 ms, 20%** |

The two emulators give the same loudness curve (correlation 0.993 and 0.984 in steps of 0.1 s); nobody has
listened. The exchange is five functions (`pc/opl3_dbopl.cpp`). An OPL2 driver must not get the OPL3 switch
(register 0x105): with it most of X-Wing's music was silent. Speech is streamed from the card: X-Wing `TALK`
53 MB, TIE Fighter `VOICE` 428 MB.

## 7. Licence and provenance

- Both engines, Landru and iMUSE are GPL-3.0 (read: `LICENSE`). That goes together with ESP-IDF's Apache-2.0.
  The app would be GPL-3.0. nuked-opl3-fast is LGPL, the DOSBox emulator GPL-2.0-or-later.
- What upstream says about the origin: the READMEs call both an "open-source reimplementation" and say that no
  content of the original game is included. The code calls its own sources "recovered"; more than 2,700 (X-Wing)
  and 1,900 (TIE Fighter) lines give the address of a function or variable in the original program;
  OpenTIE's log has commits "Improve matching of several functions with the original implementation", and a few
  comments name an "IDA decompile". No statement about permission from the rights holder was found.
- This is stated, not judged. Whether to publish is the owner's decision.

## 8. Input

- **Steering is analogue only.** No key steers in either game (read: `resources/config.yaml`; TIE Fighter has roll on
  two keys). The port must turn held arrow keys into a stick. Mouse flight works (measured in X-Wing); a USB mouse
  or pad fits as it is, with a complete default layout for a pad.
- Fire is Alt+2 in X-Wing and has no key in TIE Fighter: bind it to a large key.
- The badge has no F7 to F12 and no keypad. Needed keys on them: laser and shield recharge (F9, F10), beam recharge
  (TIE Fighter, F8), target presets (F5 to F8). The key map is a YAML file, so the port ships its own.
  Shifting energy already has `;` and `'`. The views on the keypad have the number keys too.
- The menus need a pointer: mouse, or arrow keys that move it. A pilot's name is typed.

## TIE Fighter against X-Wing

| Part | Same in both |
|---|---|
| Landru (menus, films) | same commit, 126 of 126 files |
| iMUSE | 157 of 168 files |
| Aeron (`src`) | 101 of 110 files |
| Game code | not shared: `src/tie` 111,000 lines, `src/xw` and `src/xw_dos94` 162,000 lines |

The platform layer, the sound task, the OPL exchange, the key-to-stick code and the build method serve both. The two
games define 546 global names twice, and Landru is compiled for one game or the other. So: one repository, shared
components, two apps. Joining them in one app saves about 0.4 MB (estimate) and costs renaming.

## Plan for a port

1. **Start** from tanmatsu-darkforces, the nearest sibling: LucasArts, 8-bit 320x200, iMUSE on its own task with
   its entry points locked, a LucasArts GOG data set, runs by script. Take `components/dbopl` from
   tanmatsu-blood, mouse and pad glue from tanmatsu-descent, the rest from tanmatsu-port-kit.
2. X-Wing first. Replace Aeron: file access on `/sd/xwing`, clock, input snapshot, audio stream, one 8-bit layer.
   `pc/headless.c` shows which functions are called.
3. First badge build: script run of T5M18WB with frame times. **This answers the open question, the real rate.**
4. Cuts: snapshot and its 4.33 MB, `XwFlightLoading`, settings pages; then the per-line clear.
5. Hot data to internal RAM: the sweep's lists (`Dos94Sweep`), the visibility state, the 64 KB picture.
6. Keys to stick, key map, pointer by keys; the owner plays.
7. TIE Fighter as the second app, 320x200 first, then 640x480 as a setting (drawn 1:1 in the middle of the panel).

## Risks

- **Speed from PSRAM** (above): not known until the first badge run.
- **Feel of steering with keys**: the games were made for a stick.
- **Provenance** (section 7), before anything is published.
- **Card access**: every file name is looked up without regard to case by listing folders. In X-Wing this
  took 220 million instructions in an 89 second run (measured); on the card it can be slow. Build an index once.
- **TIE Fighter's size on the card**: 520 MB, 428 MB of it speech.
- **Young upstream**: both projects change fast. Stay on the pinned commits.

## Not tested

- X-Wing's tours of duty and TIE Fighter's battles from their own menus: the script put the mission's name in.
  TIE Fighter's main menu, briefing and training rooms were not opened.
- X-Wing's eight training levels crash when the script puts their name in (no cockpit chosen); entered from
  "Pilot Proving Ground", level 1 flies.
- Saving, a mission flown to its end, a long session, memory leaks, other languages, sound by ear.

## Doing it again

`pc/build.sh xw 32`, then `pc/run.sh xw 32 <script> <csv>` and `pc/stats.py <csv>`. `PATCH=1` uses the changes of
`pc/patch.py`, `DBOPL=1` the other OPL emulator. `pc/rv32.sh xw` gives the code size. The commands of a script are
in `hl_script()` in `pc/headless.c`. The scripts for the runs above are in `pc/scripts/`. The data goes in `gamedata/xwcd` and
`gamedata/tiecd`: the files of each CD image.
