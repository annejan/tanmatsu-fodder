# Cannon Fodder for Tanmatsu

[OpenFodder](https://github.com/OpenFodder/openfodder), the free engine for
Cannon Fodder and Cannon Fodder 2 (Sensible Software, 1993 and 1994), on the
[Tanmatsu](https://tanmatsu.cloud) badge (ESP32-P4, 800x480, no GPU).

**Status:** version 0.1.0. Both games run on the badge at the game's own 50
pictures a second, with sound effects and music. The owner has played both
games on the badge; scripted runs did the measuring (`NOTES.md`). Random maps
are not in.

The app for the badge is on the
[releases page](https://github.com/annejan/tanmatsu-fodder/releases).

You need your own copy of the game. The app and this repository contain no
game data.

## Game data

Everything goes into the folder `/fodder` on the SD card. One of the two games
is enough.

**1. The game, from your own copy.** The GOG installers for Linux
(`gog_cannon_fodder_*.sh`, `gog_cannon_fodder_2_*.sh`) are zip archives:
`unzip` opens them, and the files are in `data/noarch/data`. From a DOS CD
they are the same files.

| Game | Copy | To |
|---|---|---|
| Cannon Fodder | `CF_ENG.DAT` (1.2 MB) | `/fodder/Data/Dos_CD/` |
| Cannon Fodder 2 | `CF_ENG.DAT`, the 14 `.SMP` files and the 7 `.AMF` files (1.4 MB) | `/fodder/Data/Dos2_CD/` |

**2. The campaign files, from OpenFodder.** The game does not start without
them: they hold the list of missions, which is not in the game's data files.
They are in OpenFodder's data pack
(https://github.com/OpenFodder/data, folder `Campaigns`), as OpenFodder's own
install text says. This app does not contain them: that repository has no
licence.

| Game | Copy | To |
|---|---|---|
| Cannon Fodder | `Cannon Fodder.ofc` | `/fodder/Campaigns/` |
| Cannon Fodder 2 | `Cannon Fodder 2.ofc` | `/fodder/Campaigns/` |

Without the files the app says which one it misses and goes back to the
launcher. Saved games go into `/fodder/Saves`, and, in a debug build, the log
(`fodder-log.txt`) into `/fodder`.

A `/fodder/script.txt` with lines plays input at set times, for a test with
nobody there, and keeps a record in `/fodder/fodder-test.txt`
(`components/openfodder/port/of_script.h`).

`/fodder/args.txt` can hold options, one on each line: OpenFodder's own
(`--skipintro`, `--cheats`, `--columns` and `25`, `--rows` and `15`) and
`--port-square` (square pixels, a wider picture).

## Music

The engine chooses by the files in a game's data folder:

- **Cannon Fodder 2, the DOS music**: the seven `.AMF` files of the game.
  The port has its own player for them
  (`components/openfodder/port/of_amf.cpp`).
- **The Amiga music, for either game**: when the folder also has the Amiga
  version's music files (`JON.INS`, `JON.SNG` and the others, 0.5 MB for each
  game), the engine plays those, with its own copy of the Amiga's sound chip,
  and the effects stay. To go back to the DOS sound, take `JON.INS` out of
  the folder.
- **Cannon Fodder without the Amiga files** has sound effects and no music:
  the DOS version's music is not in a form the engine can play.

The Amiga files are part of the Amiga games. OpenFodder's data pack has them
in `Data/Dos_CD` and `Data/Dos2_CD`, with no licence: this app does not
contain them. Copy them to the same folders on the card, beside `CF_ENG.DAT`.

## Keys

| Key | Does |
|---|---|
| Arrows | move the pointer (faster while held) |
| Left space bar | left mouse button: walk, select, menus |
| Right space bar | right mouse button: shoot |
| Left space bar while the right one is held | grenade or rocket |
| Middle space bar | Space: grenades or rockets |
| 1 2 3 | select a squad |
| M | the map |
| P | pause |
| Esc | abort the mission, leave a screen |
| Volume keys | volume |
| Power button | leave the game |

The pointer moves 1 pixel a step at first and faster while an arrow is held.
A USB mouse on the USB-A port works too: its left and right buttons are the
game's.

## Build

```
git clone https://github.com/annejan/tanmatsu-fodder
cd tanmatsu-fodder
git submodule update --init    # not --recursive: OpenFodder's own submodule is its data pack
make badgelink                 # once: the upload tool
make build DEVICE=tanmatsu
make install DEVICE=tanmatsu   # over badgelink, with the launcher running
```

ESP-IDF v6.0.2. `RELEASE=1` builds without log and console. The engine is an
unchanged submodule at its tag 2.0.0; `components/openfodder/sources.cmake`
says what is built of it. `components/openfodder/shim` and `port` stand in
for SDL 2 and SDL_mixer: no SDL is built.

`host/` builds the same engine and port for a PC without a window: input comes
from a script, pictures and sound go to files (`host/host_platform.cpp`,
`components/openfodder/port/of_script.h`).

`SCOUT.md` has the measurements before the port, `NOTES.md` the decisions and
the measurements on the badge.

## Licence

GPL-3.0-or-later, like OpenFodder. `LICENSE` lists the parts.

Cannon Fodder is a trademark of its owner. This port is not made, endorsed or
supported by the owners of the game or by the OpenFodder team.
