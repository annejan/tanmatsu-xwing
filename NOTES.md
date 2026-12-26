# Notes: X-Wing and TIE Fighter on the Tanmatsu

State: scouted on the PC (2026-12-26), verdicts and numbers in `SCOUT.md`. No port code, nothing on the badge.

## Facts for the next session

- Submodules: OpenXW's own submodules use ssh addresses. Get them with
  `git -c url."https://github.com/".insteadOf=git@github.com: submodule update --init --recursive`.
- Game data: the owner's GOG installers. Unpack with `unzip`, never run them. X-Wing's `game.gog` is a raw CD image
  (2352 bytes a sector); the files of the CD go in `gamedata/xwcd` and `gamedata/tiecd`.
- `pc/`: the headless host and the build. `PATCH=1` = the changes of `pc/patch.py`, `DBOPL=1` = the DOSBox OPL
  emulator, read from `~/Projects/tanmatsu-blood/components/dbopl`.
- `pc/*_stubs.c` are made by `pc/stubs.sh`; each stub reports its first call.
- Escape opens upstream's settings page and the game waits for ever. Skip a film with a click.

## Open for the human

- Publish or not: see `SCOUT.md`, section 7.
- X-Wing first, as proposed?

## Lessons for the skill

- "Needs a modern GPU" in a README can hold for the remaster only. Look for the last call of the classic mode: in
  OpenXW and OpenTIE it is one function that gets 8-bit pixels and a palette. Source: `landru_layer.c`,
  `display.c`, `classic_layer.c`. Badge: no. Belongs: choosing.md.
- Build such an engine without its GPU parts by reading the source lists from its own CMake files, and let one
  generated stub for each missing symbol report its first call. A run then proves what is not needed. Source:
  `pc/gen.py`, `pc/stubs.sh`. Badge: no. Belongs: choosing.md.
- A host instruction counter hides `memset` and `memcpy`: a kilobyte is a few vector instructions. Wrap both with
  loops of 32-bit stores before you count. In X-Wing the busiest mission went from 3.07 to 3.82 million
  instructions a picture, and 2.5 MB of clearing a picture came to light. Source: `pc/hl_mem.c`. Badge: no.
  Belongs: choosing.md.
- callgrind with `--toggle-collect` on the tick function lost part of the work in a program that runs its tasks from a
  scheduler: 2.7 against 4.3 thousand million instructions from `perf_event_open`. Without the switch the two agree
  (5.81 and 5.84). Compare the totals before you trust a share. The cause was not looked for. Source: this scout.
  Badge: no. Belongs: diagnostics.md.
- Fix `time()` (`-Wl,--wrap=time`) in a scripted host run: games take the random seed from it. Then a checksum over
  all pictures proves a faster renderer draws the same. Source: `pc/hl_mem.c`, `pc/headless.c`. Badge: no.
  Belongs: diagnostics.md, "Test on the host first".
- iMUSE's nuked-opl3-fast costs 5.0 million host instructions for 33 ms of nine-voice music, at any output rate
  (the chip runs at 49716 Hz). DOSBox's emulator at 22050 Hz brings all sound from 5.7 to 0.6 million (X-Wing)
  and from 10.0 to 1.7 million (TIE Fighter, OPL3). Source: `SCOUT.md`, section 6. Badge: no. Belongs: audio.md.
- An OPL2 driver on an OPL3 emulator: do not write register 0x105. In OPL3 mode a voice is silent until its
  register 0xC0 has the left or right bit, and an OPL2 driver never sets them. The sound effects play on, so it is
  easy to miss: compare the loudness of the two renders. Source: `pc/opl3_dbopl.cpp`, `pc/loud.py`. Badge: no.
  Belongs: audio.md.
- Run every mission of a game by script, not one: 133 and 105 missions took minutes, and the busiest one cost 2.5
  times the median. Source: `pc/scripts/*_all_missions.sh`. Badge: no. Belongs: choosing.md.
- `.bss` of an engine for two editions can be mostly the other edition's: 12.6 of 15.3 MB in OpenTIE, 4.3 of
  5.7 MB in OpenXW. List it with `nm --size-sort` before you judge memory. Source: `SCOUT.md`, section 3. Badge: no.
  Belongs: choosing.md.
- Space simulators of the DOS age may have no key for steering at all. Check the key map in the scout: the port
  must make a stick out of held keys. Source: `OpenXW/resources/config.yaml`. Badge: no. Belongs: input.md.
