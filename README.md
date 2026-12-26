# Cannon Fodder for Tanmatsu

[OpenFodder](https://github.com/OpenFodder/openfodder), the free engine for
Cannon Fodder and Cannon Fodder 2 (Sensible Software, 1993 and 1994), on the
[Tanmatsu](https://tanmatsu.cloud) badge (ESP32-P4, 800x480, no GPU).

**Status:** a first build. It runs on the badge at the game's own 50 pictures
a second, with the sound effects and, for Cannon Fodder 2, the music. A script has walked
through the menus into the first mission, and the owner has played the
release build on the badge ("Cannon Fodder is AWEOSME").
`NOTES.md` has what was measured and what is open.

You need your own copy of the game. The app and this repository contain no
game data.

## Game data

In the folder `/fodder` on the SD card:

| Path | What | From |
|---|---|---|
| `Data/Dos_CD/CF_ENG.DAT` | Cannon Fodder (1.2 MB) | the DOS CD or the GOG release |
| `Data/Dos2_CD/` | Cannon Fodder 2: `CF_ENG.DAT` and the 14 `.SMP` and 7 `.AMF` files (1.4 MB) | the DOS CD or the GOG release |
| `Campaigns/Cannon Fodder.ofc`, `Campaigns/Cannon Fodder 2.ofc` | the mission lists | [OpenFodder's data repository](https://github.com/OpenFodder/data) |

One of the two games is enough. The GOG installers for Linux are zip
archives: `unzip` opens them, and the files are in `data/noarch/data`.

Without the files the app says what it misses and goes back to the launcher.
Saved games go into `/fodder/Saves`, and, in a debug build, the log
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
  and the effects stay. For Cannon Fodder this is the only music: the DOS
  version's music is not in a form the engine can play. To go back to the
  DOS sound, take `JON.INS` out of the folder.

The Amiga files are part of the Amiga games. OpenFodder's data repository
has them in `Data/Dos_CD` and `Data/Dos2_CD`, with no licence: this port does
not contain them.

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

A USB mouse on the USB-A port works too.

## Build

```
git clone --recursive https://github.com/annejan/tanmatsu-fodder
cd tanmatsu-fodder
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
