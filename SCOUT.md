# Scout: Cannon Fodder 1 and 2 on the Tanmatsu, with OpenFodder

2026-12-25. Verdict: **go**.

## The engine

- OpenFodder, https://github.com/OpenFodder/openfodder, GPL-3.0-or-later (`COPYING`, and the header of each
  source file). Active: the last commit on `master` is of 2026-12-24.
- `master` (0f14c6d) moved to SDL 3 and SDL3_mixer and grew to 2214 KB of engine source (a setup wizard, a
  downloader with libcurl, GGPO network play, console platforms). The last release tag, **2.0.0** (5eb4136,
  2025-12-16), uses SDL 2 and SDL2_mixer and has 921 KB of engine source. The port pins 2.0.0.
- It uses little of SDL: one window, one renderer, one streaming texture, events, a mutex, SDL_mixer channels
  for the PC effects and one SDL audio device for the Amiga sound. The port has its own stand-in for that
  (`components/openfodder/shim`, `port/of_sdl.cpp`, `port/of_mixer.cpp`), so no SDL is built.
- Left out: `ScriptingEngine.cpp` and the Duktape JavaScript interpreter (97,000 lines), which only make
  random maps. `port/of_scripting.cpp` has an empty class in its place. The engine is not changed.

## The data

- The owner's GOG installers, unpacked as zip archives into `gamedata/` (git-ignored), not run.
- Cannon Fodder: `CF_ENG.DAT`, 1204791 bytes, MD5 eeb82d5a6b14e7e59c8f7b5169bfcd55. This is the checksum that
  OpenFodder has for its "Dos_CD" release (`Source/Versions_Files.hpp:31`).
- Cannon Fodder 2: `CF_ENG.DAT`, 728831 bytes, MD5 8a3eb9b9f134b2997e6534d4c39b23d6, with 14 `.SMP` and 7
  `.AMF` files: OpenFodder's "Dos2_CD" release ("CD/GOG Release", `Versions_Files.hpp:34`). No message
  about an unknown checksum for any of them.
- The engine also needs a campaign file for each game (`Campaigns/Cannon Fodder.ofc`, `Cannon Fodder 2.ofc`,
  JSON, 15 and 18 KB): mission names, map names, goals. They are in OpenFodder's data repository
  (https://github.com/OpenFodder/data, 070a608), which has no licence file. They are not in the GOG release.
- Music: with PC data the engine plays WAV files for Cannon Fodder (`Data/WAV/rjp.JON(1).wav` ..., which no
  release has) and the `.AMF` modules for Cannon Fodder 2 (through SDL_mixer's module player). With the
  Amiga's music files (`JON.INS`, `JON.SNG` ...) in the data folder it plays those for both games, with its
  own Paula mixer. OpenFodder's data repository has these Amiga files in `Data/Dos_CD` and `Data/Dos2_CD`.
  They are game files that the owner did not give: the scout did not use them.

## Measured on the PC (host build, `host/`, one core, no window)

Same engine source and SDL stand-in as the badge build; x86-64, GCC 16, `-O2`.

| | Cannon Fodder, mission 1 | Cannon Fodder 2, mission 1 |
|---|---|---|
| Run | 30 s, 1493 frames | 30 s, 1479 frames |
| CPU time | 0.35 s user, 0.05 s sys: 0.27 ms a frame | 0.33 s user, 0.05 s sys |
| Peak memory (VmHWM) | 12.0 MB | 11.9 MB |
| First picture | 7 ms after start | 7 ms |

- The peak memory has 0.6 MB of the host program's own picture buffer in it.
- The game runs at 50 pictures a second by design (a 20 ms "interrupt" thread draws; the main thread
  presents). A frame that costs 0.27 ms on this PC has room on a 360 MHz RISC-V: 30 times slower is 8 ms.
- The pictures of both games were looked at: the campaign menu with both games, and each first mission with
  the squad, the sidebar and the map (`host/` writes PPM files).
- The effects are in the sound that the host build writes (peaks of 8000 of 32767 in 12 of 30 seconds).

## Code size (RV32, the badge build itself)

- `application.bin`: 1734736 bytes, 27 AppFS pages of 64 KB. The limit of the app repository is 50 pages.
- `libopenfodder.a`: 976 KB text, 27 KB data, 6.5 KB bss.
- The first badge build compiled and linked without a change to the engine (ESP-IDF v6.0.2, GCC 15.2.0).

## Risks

- Music needs a decision (above). Without it both games have effects and no music. (Later the same day: the
  owner chose both ways; `NOTES.md`.)
- The game is made for a mouse. The badge keys make a pointer; a USB mouse works as in the Syndicate port.
- The engine has unguarded data shared by its two threads (`mVideo_Ticked`, the list of playing effects).
  Upstream runs that way on a PC; the stand-in calls the "channel finished" function on the game's threads
  and not on the audio task.
