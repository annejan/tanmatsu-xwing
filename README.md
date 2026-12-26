# X-Wing and TIE Fighter for Tanmatsu

[OpenXW](https://github.com/elyosh/OpenXW) and
[OpenTIE](https://github.com/elyosh/OpenTIE), the open engines for *Star Wars:
X-Wing* (1994) and *Star Wars: TIE Fighter* (1995), on the
[Tanmatsu](https://tanmatsu.cloud) badge (ESP32-P4, 800x480, no GPU).

One repository, two apps. The CPU draws the flights the way it did under DOS.

**Status:** in development, not released. See `NOTES.md` for what was tested.

You need your own copy of each game. The apps and this repository contain no
game data.

## Game data

Both apps read the CD image of the GOG edition as it is. Copy two files for
each game, with these names in small letters:

| Game | Folder on the SD card | Files | Size |
|---|---|---|---|
| X-Wing | `/xwing` | `game.gog`, `game.ins` | 90 MB |
| TIE Fighter | `/tiefighter` | `game.gog`, `game.ins` | 624 MB |

*X-Wing Special Edition* and *TIE Fighter Special Edition* hold more than one
edition. Take the files of the Collector's CD-ROM: X-Wing of 1994, TIE Fighter
of 1995. The Windows editions of 1998 do not work here.

The files of the CD may also lie loose in the folder. A loose file goes before
the same file in the image.

Without the data the app says what it misses and goes back to the launcher.
Your pilots and settings are in the folder `user` next to the data.

## Keys

The menus have a pointer. Move it with the arrow keys, a USB mouse or the left
stick of a game controller. The left space bar clicks.

| Key in flight | X-Wing | TIE Fighter |
|---|---|---|
| Arrow keys | steer | steer |
| Left space bar | fire | fire |
| Right space bar | hold: roll with Left and Right; tap: target in the sight | the same |
| Middle space bar | confirm an order | confirm |
| `+`, `-` | throttle up, down | throttle up, down |
| `\`, `[`, `]`, Backspace | throttle to zero, 1/3, 2/3, full | the same |
| Enter | match the speed of the target | the same |
| T, Y | next target, previous target | the same |
| R | nearest fighter | nearest fighter or mine |
| E | who attacks me | who attacks me |
| U, O | target in the sight, no target | newest craft, no target |
| W, X | next weapon, fire mode | the same |
| S | shields to the front or back | the same |
| F | S-foils | |
| B | briefing | beam weapon |
| `;`, `'` | shield energy to the lasers, laser energy to the shields | the same |
| Fn + F3, Fn + F4 (F9, F10) | charging speed of lasers, of shields | the same |
| Fn + F2 (F8) | | charging speed of the beam |
| F5, F6, Fn + F1, Fn + F2 | targets 1 to 4; with Shift: store | F5, F6, Fn + F1: targets 1 to 3 |
| 1 to 0, `.` | look around, hide the cockpit | the same |
| F1, F2, F3 | cockpit, warhead, outside view | the same |
| M, D | map, damage | map, damage |
| G, L, K | | goals, messages, help |
| Shift + A, C, E, G, H, I, R, W | orders to your wingmen | the same |
| P | pause | pause |
| H | hyperspace: leave the mission | the same |
| Q | | end the mission |
| Alt + E | eject | eject |
| Esc | settings of this app | settings of this app |

| Key everywhere | |
|---|---|
| Volume keys | volume |
| Power button | leave the game |

A USB mouse steers in flight as a stick that returns to the middle; its
buttons fire and roll. A game controller works too: left stick steers, right
stick rolls, A fires, B is the right space bar, X the next target, Y the
nearest fighter, L1 your attacker, up and down on the cross the throttle, Start
the pause.

## Settings

Esc in flight opens the settings: volume, steering speed, up and down swapped,
and the cheats of the games (no damage, unlimited ammunition). TIE Fighter can
fly in 640x480; that is slower. In TIE Fighter's menus Esc opens the game's own
computer; its button "OpenTIE Options" opens the settings.

## What is different from the engines on a PC

- Only the CD-ROM editions of 1994 and 1995, drawn by the CPU.
- No remastered graphics, no Windows editions of 1998.
- The music plays on an OPL emulator, as on a sound card of that time. No
  MT-32, SC-55 or SoundFont.

## Build

```
git clone <this repository>
git -c url."https://github.com/".insteadOf=git@github.com: submodule update --init --recursive
make build GAME=xwing          # or GAME=tie
make badgelink                 # once: gets the upload tool
make install GAME=xwing        # over badgelink, with the launcher running
```

ESP-IDF v6.0.2. `RELEASE=1` builds without log and console, `TEST=1` with the
script reader. The engines are unchanged submodules;
`components/game/prepare.py` changes copies of a few files while it builds and
stops when an update of an engine does not fit. `tools/host` builds the same
files for a PC and runs scripts of keys. `NOTES.md` has the decisions.

## Licence and origin

GPL-3.0-only, like OpenXW and OpenTIE. `LICENSE` lists the parts.

About the origin of the engines, as their own repositories state it: they are
open-source reimplementations and hold no content of the original games. Their
code calls its sources "recovered". Many of its comments name the address of the
function in the original program that a function stands for, a few name a
decompiler, and commits of OpenTIE speak of "matching" the original. This port
found no statement about permission from the owner of the original games.

Star Wars, X-Wing and TIE Fighter are trademarks of Lucasfilm Ltd. This port is
not made, endorsed or supported by Lucasfilm, Disney or the authors of the
engines.
