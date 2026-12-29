# Notes: X-Wing and TIE Fighter on the Tanmatsu

State (2026-12-26): X-Wing runs on the badge by script and leaves cleanly. The owner has flown it by hand. TIE Fighter
runs on the badge by script. `SCOUT.md` has the scout's
verdicts and numbers.

## On the badge, X-Wing, first slot (2026-12-26)

Test build of commit 40c352f (its log says "dd14785-dirty"), 1,811,120 bytes, crc32 9e9f6d8c. Three runs, all by script.

- `xw_play.txt`, real time, 77 s: registration, concourse, into T5M18WB, steering, firing, map, side view, settings page,
  quit to the launcher. Data comes from the CD image as staged.
- **A person's check of this run (the owner, who watched and listened): "X-Wing looks and sounds great imo".** That is a
  check of the picture and the speaker sound of the scripted run. It says nothing about keys or play by hand.
- **Keyboard and USB mouse in flight: confirmed by a person, 2026-12-26.** The owner played the same build by hand:
  "Wow ..  flying with Keyboard and mose works great !!" Later, of the same: "Looks and sounds gretat".
- **A real USB controller in X-Wing: confirmed by a person, 2026-12-26**, with the release build of b24f312 (crc32
  7e1b9a17): "X-Wing was great with controller ..  .".
- `xw_speed.txt`, fixed step in flight: 1260 frames, 18.6 ms each (measured), with the writing of 7 test pictures of
  about 0.73 s each in it. Without them 14.6 ms (calculated). The 182 frames before it: 18.8 and 14.8 ms.
- The same script on the PC (64-bit, -O2) costs 1.93 million instructions a picture without sound. So the rate is about
  **7.6 ms a million PC instructions**, between PicoDrive's 4.0 and Grim Fandango's 12.2. It is approximate: the menus
  run in real time, so the two flights are not the same one (the checksums differ). The heavier flight counted before,
  3.46 million, would take about 26 ms (estimated).
- Sound: 5 to 10 % of core 1, no block took longer than it lasts, longest gap between blocks 22 ms. A block lasts
  11.6 ms; whether the gap was heard was not looked for.
- Memory, least free: 64 KB internal, 15.7 MB PSRAM. Stack left: game 163 KB of 256, audio 7.2 KB, keys 3.6 KB.
  The mark of the USB task was not read (its task has another name or had ended).
- `xw_T5M18WB.txt` with a fixed step from the start does not work on the badge: the menus run ahead of the speech, the
  clicks come too early, and the run never leaves the concourse. Its numbers (5.7 ms) are not of a flight.

Not tested on the badge in this slot: volume keys, power button, the training levels.

## On the badge, second slot (2026-12-26)

Test builds of b24f312: TIE Fighter 1,559,328 bytes, crc32 5bd702f8; X-Wing 1,812,224 bytes, crc32 46e2e7d6. All runs by
script, in real time. Each came back to the launcher by itself, but for the one that was stopped (below).

- TIE Fighter, `tie_badge_battle.txt`, 95 s: registration, battle 1 mission 1, a flight of some seconds (nobody steers, the
  fighter hits a platform), goals, return, database. The pilot file was written; it is named `SWTE` because the script holds
  all letters at once and a repeated one merges.
- **A person's check of a scripted run (the owner, about 16:46): "Tie Fighrer looks and sounds great !".** Picture and
  sound of the test build, not play by hand.
- **First sign of a real controller in TIE Fighter (the owner, stick only): "Controller worked in Tie figher (I bumped the
  analog)".** The menu pointer of the last picture had moved. Buttons were not tried.
- TIE Fighter, `tie_badge_fight.txt`, B11M1MW, 4.9 minutes of fight: 6.5 to 9.8 ms a frame (the mean of each part), longest
  49.6 ms, 50 to 73 pictures a second at 320x200. Sound 21 % of core 1 at most, 0 slow blocks, longest gap 21.8 ms. Least free:
  100 KB internal, 15.5 MB PSRAM. The fight went another way than on the PC (real time, and the stick).
- X-Wing, `xw_badge_tour.txt`, 125 s: registration, briefing, launch, flight, settings, hyperspace, landing, debriefing.
  6.9 ms a frame in flight, 0 slow blocks, least free 65 KB internal, 15.8 MB PSRAM.
- X-Wing, `xw_badge_fight.txt`, T5M18WB, 4.9 minutes of fight (test build with the guard below, 1,812,656 bytes, crc32
  be4f1328): 5.6 to 7.2 ms a frame (the mean of each part), 66 to 70 pictures a second. The longest frames, 0.35 to 0.72 s, are
  the test pictures being written. Sound 10 % of core 1 at most, 0 slow blocks. Least free: 56 KB internal, 15.8 MB PSRAM.
  Six saved pictures show the flight.
- **The first try of that fight never flew; the owner saw it stand in the Delete Pilot window.** It was stopped over JTAG.
  Fault of the script: `type SWTEST` makes a pilot `SWTE`, `remove user/SWTEST.PLT` does not remove it, so the name existed
  and the clicks went elsewhere. The keys of the fight then worked in the menus, and Backspace there opens Delete Pilot. No
  pilot was lost. The scripts now use `SWBOT` (no letter twice), and `must fly` ends a script that is not in flight. The PC
  showed the same with the same pilot files.
- The screen for missing data, seen as a picture of its frame buffer (a throwaway build of TIE Fighter with an empty folder).
  Its text ran off the panel before 7c138b9; now the lines break. X-Wing uses the same code.
- Release builds, installed and started once each, 45 s without a restart: TIE Fighter
  1,544,528 bytes, crc32 45fb3723; X-Wing 1,797,504 bytes, crc32 43b42b8b.
- TIE Fighter makes a pilot without a name (`.tfr`) when Return is pressed on an empty name. The PC does the same.
TIE Fighter in 640x480 has not run on the badge.

## 0.1.1: the buttons (2026-12-29, PC only so far, nobody has tried it by hand)

- Two faults of 0.1.0, found by reading. HID counts the mouse's buttons left, right, middle; the engines left, middle, right:
  right and middle had changed places. And `sw_usb.c` told of a quick click in two calls, of which the second wrote over the
  first before the game looked. The space bars and the controller had the same fault.
- `sw_latch.h` keeps each change until the game has looked. X-Wing's engine keeps a press itself; TIE Fighter's does not for a
  controller, and in flight it has frames in which it does not look. So `--wrap` on the function that reads fire and roll tells
  the port of each look. After 250 ms without one the change ends anyway.
- The state of badge_hid has no changes of the cross and the analogue triggers: `--wrap=handle_gamepad_event` sees each report.
- `tools/host/input_test.sh`: from the USB state to what the engines read, 29 checks a game. 0.1.0 fails 22 of them, this
  version none (give it another version's `port` folder). In the real engines, `xw_taps.txt` and `tie_taps.txt`: five taps
  each of the mouse's left and right, both triggers and the space bar, each seen by the game once.

### The run on the badge with nobody there

`make build GAME=xwing TEST=1 AUTORUN=tools/scripts/xw_autorun.txt` (and `GAME=tie`, `tie_autorun.txt`) makes an app that plays
the script inside it as soon as it starts: menus, a flight of about 50 s, back to the launcher.

- It makes no sound (zeros, amplifier off), reads the game's files from the game's folder and writes only to `test` in it:
  `log.txt`, the pictures, and pilots and settings of its own. No key and no console is needed. After 240 s it leaves in any
  case, and a message does not wait for a key.
- `usb ...` in a script sends the bytes of a report of a made-up mouse or controller through badge_hid's decoder
  (`sw_usb_test.c`), so the swapped buttons would show. `check` compares what the game saw. The log ends with
  `RESULT: 18 good, 0 bad` and `AUTORUN done`.
- `sw_refresh.c` counts the panel's late refreshes (more than 0.9 ms over the 16.7 ms).
- On the PC, the same scripts in real time, twice each, the second time over the files of the first: 18 good, 0 bad in both games. On the badge: not run yet.

## What was tested on the PC

- The same script gives the same checksum over all pictures in a 32-bit and a 64-bit build. The badge can be compared
  with it. X-Wing, `tools/scripts/xw_T5M18WB.txt`: label T5M18WB `caefa81873f7a00f`, mission starts
  `e7b643aebda0a1f8`, mission `d4f7349d558bd759`. TIE Fighter, `tie_B11M1MW.txt`: b11m1mw
  `e00c5ec8a98cca6d`, mission `8de688b1d296547f` (32-bit, the same in three runs, with the guards of `prepare.py`). Its menus
  differ from run to run. The 64-bit build was not run again after the guards.
- Instructions a picture without sound (64-bit, -O2, measured): X-Wing T5M18WB 3.46 million; TIE Fighter B11M1MW 1.55
  million at 320x200 and 4.9 million at 640x480. Sound a second: 17.5 million (X-Wing), 43 million (TIE Fighter).
- X-Wing: registration, a tour mission with launch, flight, hyperspace, landing and debriefing, the 8 training levels
  from the training room, map and damage, 4.7 minutes of fight. TIE Fighter: registration, battle 1 mission 1 from
  briefing to the return, settings, pause. No mission was won by script.
- Address and undefined-behaviour sanitizers: clean for X-Wing's fight and tour, and TIE Fighter's battle.

- Controller, 2026-12-26: `tools/host/hid_test.sh` feeds built USB reports for the descriptors of five controllers
  (Stadia, DualShock 4 copy, Xbox Wireless, Luna, DualSense) through the badge's decoder and `sw_pad.c`: all as in the
  README's table. By script: X-Wing from the concourse to the debriefing with nothing but the controller
  (`xw_tour_pad.txt`; the name is typed), a flight of each game with every button group, a pull of the plug, keys and mouse
  next to it (`xw_pad.txt`, `tie_pad.txt`). The owner asked "would controller be a good fit for X-Wing ?".
- A pilot made in one run stands in the list of the next (`xw_menu_pad.txt` after `xw_tour.txt`, X-Wing).
- Missing data: an empty folder, half a CD image and the image of the other game each give a message and no start.
  `game.ins` alone may be missing: X-Wing runs without it. X-Wing takes TIE Fighter's image for "X-Wing (1998)". The
  screen that shows the message on the badge has not been seen yet.
- OpenTIE read before a table in the light of a face (`xtrans2.c`, index below 0). Found by the address sanitizer in a
  flight by controller. `prepare.py` guards it.
- OpenTIE's 8-bit path for turned sprites (`rotscale.c`) wrote pixels outside the picture, into other memory, after about
  four minutes of fight (`tie_fight.txt`). The 16-bit path beside it has the check. `prepare.py` adds it to the 8-bit
  path; the fight of 4.7 minutes then ran to its end with no report. On the badge this would have been a crash at some later moment. X-Wing's own version has the check.

## Decisions

- One layer for both games; `components/game/prepare.py` changes copies of engine files, never the submodules.
- The apps read GOG's CD image as it is: two files a game, no unpacking, and no folder listing on the card.
- Steering: held arrows are a stick with a ramp. The engines see one game controller.
- Escape in flight opens the port's own settings, as upstream's engines do. In the map and the like it goes back.
- Controller: the sticks and two buttons go to the engine as its joystick; all other buttons are the games' keys
  (`sw_pad.c`, one table for both games). A press that opens or closes the settings does nothing on the other side.
- TIE Fighter leaves its menu pointer to the host: `draw_pointer` in `sw_game_tie.c`.

## Facts for the next session

- Submodules: OpenXW's own submodules use ssh addresses. Get them with
  `git -c url."https://github.com/".insteadOf=git@github.com: submodule update --init --recursive`.
- Game data: the owner's GOG installers. Unpack with `unzip`, never run them. X-Wing's `game.gog` is a raw CD image
  (2352 bytes a sector); the files of the CD go in `gamedata/xwcd` and `gamedata/tiecd`.
- `pc/`: the headless host and the build. `PATCH=1` = the changes of `pc/patch.py`, `DBOPL=1` = the DOSBox OPL
  emulator, read from `~/Projects/tanmatsu-blood/components/dbopl`.
- `pc/*_stubs.c` are made by `pc/stubs.sh`; each stub reports its first call.
- Escape opens upstream's settings page and the game waits for ever. Skip a film with a click.

## Answers of the human

- Port wanted, X-Wing first, then TIE Fighter.
- Publishing: "it also doens't stop us from publishing since Lucasrarts are heavy into keeping the retro games alive".
  The README states the facts about the origin. A release waits for a test play.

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
- A port that replaces an engine's frame loop must copy its small calls too. OpenTIE's remaster draws the menu pointer
  and calls `TieInput_UpdateCursor`; without them the menus had no pointer. Source: `sw_game_tie.c`. Badge: no.
  Belongs: porting.md.
- Give the PC build and the badge build the same fixed step, constant `time()`, `-ffp-contract=off` and `-fwrapv`: a
  checksum over all pictures then compares the two CPUs. 32-bit and 64-bit x86 agree. Source: `tools/host`. Badge: not
  yet. Belongs: diagnostics.md.
- GOG's `game.gog` is a raw CD image and the engine's own ISO reader takes it: nothing to unpack for the player.
  Source: `README.md`. Badge: not yet. Belongs: release.md.
- A fixed step makes a badge run faster than real time. Speech plays in real time, so scripted menu clicks come too early.
  Run the menus in real time and switch the fixed step on in the flight; look at a picture of the run before you use its
  numbers. Source: `xw_speed.txt`. Badge: yes. Belongs: diagnostics.md.
- Test pictures written to the card cost 0.73 s each (192 KB, line by line) and add 4 ms to the mean of 1260 frames. Keep
  them out of the measured part. Source: the first slot. Badge: yes. Belongs: diagnostics.md.
- OpenXW, plain C with float and 8-bit drawing: about 7.6 ms on the badge for a million PC instructions. Badge: yes,
  approximate. Belongs: choosing.md.
- Fly every ship attitude under the address sanitizer: a flight with much roll and pitch found a read before a table that
  the plain mission had not. Source: `tie_pad.txt`. Badge: no. Belongs: diagnostics.md, "Test on the host first".
- A controller in a game with 40 keys: give the stick, fire and the second button to the engine as its joystick, and turn
  the rest into the game's own keys with one table and one shift button (Back). Take away the engine's own dead zone when
  the port has one, or the soft start of the curve is lost. Source: `sw_pad.c`. Badge: not yet. Belongs: input.md.
- A button that opens a page is still down when the page looks at it, and the other way round. Ignore what is held when the
  owner of the input changes, until it is let go. Source: `sw_pad_frame`. Badge: not yet. Belongs: input.md.
- The hid-host component's `test_native/test_descriptors.h` has descriptors of real controllers. With the port kit's
  `badge_hid_drivers.c` on the PC they test a port's table of buttons without a controller. Source: `tools/host/hid_test.c`.
  Badge: no. Belongs: input.md.
- `until ! pgrep -f name` in a shell started with that name in its command line never ends: it finds itself. Source: this
  session. Badge: no. Belongs: diagnostics.md.
- A long fight per game under the address sanitizer, not only a mission: OpenTIE wrote outside its picture after four
  minutes. Upstream draws with a GPU, so the CPU paths that a port uses are the least tested part of an engine. Source:
  `tie_fight.txt`. Badge: no. Belongs: diagnostics.md, "Test on the host first".
- A script that plays blind can press a game's destructive keys in a menu. Check that the game is in flight before the keys
  of a fight start, save an early picture, and test with the pilot files that the card holds. Source: the second slot,
  `must fly`. Badge: yes. Belongs: diagnostics.md.
- Look at the error screen itself, not only at its text in the log: `pax_draw_text` does not break lines. Dump the pax buffer
  to a file in a throwaway build with another data folder. Source: `main.c`, `wrap`. Badge: yes. Belongs: diagnostics.md.
- HID's mouse buttons are 1 left, 2 right, 4 middle. SDL and engines after it have 1 left, 2 middle, 4 right. Test each button
  by its own effect: left and movement work, so the swap does not show. Source: `sw_usb.c`. Badge: no. Belongs: input.md.
- Two calls for a press and its release do nothing when the receiver only stores the last state. Keep each change until the
  game has looked, and ask the engine when it looks: a frame of the port is not a look of the game. The same for the
  controller's triggers and cross, and for keys that act as buttons. "Let go and pressed again" must end as held. Source:
  `sw_latch.h`, `tools/host/input_test.c`. Badge: no. Belongs: input.md.
- When nobody will play a small fix, a script can stand in for the hand test: put the script in the app, feed made-up USB
  reports to the badge's own decoder (not to the port's functions behind it, which would hide a swapped button), and let the app
  compare what the engine saw. Rehearse it on the PC with the same folders as on the card: that
  found faults of the script itself. Source: `sw_usb_test.c`, `xw_autorun.txt`. Badge: not yet. Belongs: unattended.md.
