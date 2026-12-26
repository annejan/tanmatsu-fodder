# Notes: Cannon Fodder 1 and 2 on the Tanmatsu (OpenFodder)

The first session wrote this on 2026-12-25, as a sub-session of the owner's coordinator session. The owner was
not there during that work. The owner played it on 2026-12-26: see "Playtest by the owner".

## The owner's answers

- "Cannon Fodder 1 and 2 from GoG in Downloads . . let's go" (through the coordinator). The installers are
  `~/Downloads/gog_cannon_fodder_2.0.0.1.sh` and `gog_cannon_fodder_2_2.0.0.1.sh`.
- Rules of the task: one CPU core for builds (`taskset -c 2`, `-j1`); the installers are not run, only unpacked
  into `gamedata/` (git-ignored); game files go nowhere else but the badge's card; no download of game files;
  no push, no GitHub repository, no tag, no store pull request; the card only in `/sd/fodder`; no other app is
  deleted from AppFS.

## Open questions for the owner

1. **The Amiga music files** (answered in part, below). They are on the badge's card for Cannon Fodder now
   (`/sd/fodder/Data/Dos_CD`: 7 `.INS` and 7 `.SNG` files, 0.5 MB), taken from the clone of
   https://github.com/OpenFodder/data that the scout made for the campaign files. That repository has no
   licence, and the files are part of the Amiga game. They are in no commit and not in `gamedata/`. Is that
   what you want on your card, and what may the README tell other people? Now it says where they are and that
   they have no licence. The same files for Cannon Fodder 2 are not on the card: with them the engine plays
   the Amiga music and not the DOS modules. They ran on the PC only.
2. **The campaign files stop the release (2026-12-26).** The game cannot start without them: the campaign
   menu lists a game only when its `.ofc` file is there (`cResourceMan::isCampaignAvailable`), `main.c` says
   "Game data not found" without one, and upstream's INSTALL.md says the campaign information "is required
   to play" and comes from its data pack. That data pack (github.com/OpenFodder/data) has no licence. The
   0.1.0 preparation keeps the files out of the repository, the release and the store entry, and the README
   sends the player to upstream's data pack, as upstream's own install text does. Is that enough to publish,
   or do you want to ask upstream for a licence first, or embed the two files?
   Earlier text of this question: **The campaign files.** `Campaigns/Cannon Fodder.ofc` and `Cannon Fodder 2.ofc` (JSON: mission names, map
   names, goals) come from https://github.com/OpenFodder/data (070a608), which has no licence file. They are
   on the badge's card now. May they go into the app or the store package, or does the user copy them?
3. **The shape of the picture.** Now: 320x200 shown as 4:3, 640x480 in the middle of the panel (pixels 1.2
   high). `--port-square` in `args.txt` gives 768x480 with square pixels. `--columns 25 --rows 15` (OpenFodder's
   own options) would give 400x240, an exact 2x on 800x480 with more of the map in view: not tried.
4. **The engine version.** The port pins tag 2.0.0 (SDL 2). `master` moved to SDL 3 with a setup wizard, a
   downloader and network play. Stay on 2.0.0?
5. **Random maps** need the Duktape JavaScript interpreter (97,000 lines), which is not built. The "RANDOM
   MAP" button of the campaign menu does nothing useful. Leave it so?
6. **Keys.** The table in `README.md` is a first guess; nobody pressed a key. The pointer speeds, and which
   badge keys give the map (M), the squads (1 2 3) and the cheats, are for a person to judge.
7. The slug is `com.annejan.fodder`, the title "Cannon Fodder", the icons are a helmet drawn by a script.

- **Music** (through the coordinator, 2026-12-25): "Amiga and AMF as option? Shouldn't be too hard". Both
  are in: see Decisions.
- "Have it uninstall after test" (through the coordinator): the app is not on the badge now.
- "let them copy their data a bit coordinated since I'm not there to put SD in PC": the data of both games
  is on the card, in `/sd/fodder`.

## Decisions

- **Music**: the engine's own rule decides, and the port adds no setting. With `JON.INS` in a game's data
  folder the engine plays the Amiga music and effects for that game (`sGameVersion::CanUseAmigaSound`,
  `Versions.cpp:275`), through its Paula mixer and `SDL_OpenAudioDevice`. Without it, Cannon Fodder 2 plays
  its `.AMF` modules through `Mix_LoadMUS`, for which the port has a player (`port/of_amf.cpp`: DSMI Advanced
  Module Format version 14, 4 channels, the 13 commands that the seven files use), and Cannon Fodder has no
  music (it asks for WAV files that no release has). The player's output has half the stereo width of the
  file (the modules are hard left and right).

- **Engine**: OpenFodder at tag 2.0.0 (5eb4136), an unchanged submodule. GPL-3.0-or-later. `SCOUT.md`.
- **No SDL.** The engine has about 140 calls to SDL 2 and SDL_mixer. `components/openfodder/shim/SDL.h` and
  `SDL_mixer.h` declare those, `port/of_sdl.cpp` and `port/of_mixer.cpp` implement them on six functions of
  `port/of_platform.h`. The badge has `port/of_tanmatsu.cpp` behind that, a PC `host/host_platform.cpp`.
- **Left out**: `ScriptingEngine.cpp` and Duktape; `port/of_scripting.cpp` is an empty class in their place.
- **Changed from outside**: `main` becomes `openfodder_main` (a define on one file); `exit` and `getcwd` are
  wrapped (the engine's working folder is `/sd/fodder`); `cSurface::draw(short, short)` is wrapped
  (`port/of_surface.cpp`, below).
- **Data folder**: `/sd/fodder`, laid out as OpenFodder wants it (`README.md`). Saves in `/sd/fodder/Saves`.
- **Video**: the engine draws 8 bit pixels into a 352x364 buffer, of which 320x200 (or 320x225 with Amiga
  data) is the window. The port makes RGB565 from the 8 bit pixels with a table of 256 entries and gives
  that to `tpk_display` (PPA scale, flip without a copy). The picture is 4:3 by default.
- **Audio**: the engine asks for 22050 Hz unsigned 8 bit stereo. The port's mixer keeps chunks in that form
  and makes 44100 Hz signed 16 bit for `tpk_audio` with linear interpolation, 8 channels. Cannon Fodder's
  effects are Creative Voice files: `Mix_LoadWAV_RW` reads block types 1 and 9.
- **The AMF player was checked on the PC**: `host/amf2raw` plays a module into a file, and `ffmpeg` (with
  libopenmpt) plays the same module. Over 40 s of each of the seven files the level in steps of 0.1 s
  correlates 0.89 to 0.99, with no shift in time, and the strongest frequency of each half second is the
  same in 78 to 97% of them. The levels of the left channel agree within 10% almost everywhere; the right
  differs because of the half stereo width.
- **Tasks**: the game's main thread on core 0 (512 KB stack in PSRAM); the engine's own "interrupt" thread
  (a `std::thread`, 50 ticks a second, it draws the map and the sprites) on core 1 with a 256 KB stack in
  PSRAM, through `esp_pthread_set_cfg`.
- **Memory**: the engine's `.bss` goes to PSRAM (`linker.lf`); it is 3.6 KB. All of the engine's heap is in
  PSRAM by the sdkconfig's malloc threshold.
- **Runs with nobody there**: `/sd/fodder/args.txt` (options) and, in debug builds, `/sd/fodder/script.txt`
  (input at set times, pictures kept as `shotNNN.ppm`, an end; `port/of_script.h`). The same script runs in
  the host build.

## The badge protocol

- The badge is shared. This session used the tanmatsu MCP tools only: `badge_claim` with
  `sd_folders: ["/sd/fodder"]`, `appfs_install`, `app_start`, `console_read`, `badgelink_mode`,
  `badge_release`. Nothing was flashed over serial.
- AppFS at the start: 107 pages free. The debug build takes 27 pages.
- Another sub-session of the same coordinator (Hexen II) has the same MCP identity: its `badge_claim` took
  this session's claim away without a message, and `badge_status` shows its claim as "(yours)". See the
  lessons.

## Builds

| Build | Commit | What changed | Result |
|---|---|---|---|
| host 1 | 57b7926 | The engine with the SDL stand-in, on a PC without a window | Both games run their first mission; `SCOUT.md` |
| badge 1 | 7d00e1f (stamp 57b7926-dirty) | First badge build, debug | Started first time. Cannon Fodder mission 1 for 40 s at 45.8 to 46.0 pictures a second (the game wants 50); main thread 78% busy; clean return to the launcher |
| badge 2 | 5749750 | `cSurface::draw` replaced: 8 bit pixels and a table straight to RGB565; `scandir` errors silenced | 49.9 to 50.1 pictures a second, main thread 27% busy |
| badge 3 | e78b163 | Input script, a focus event at the start (the pointer did not move without) | The script went from the campaign menu through the recruits' hill to the briefing of mission 1 (pictures kept on the card and looked at). Cannon Fodder 2 mission 1 by options: runs, the effects heard by the microphone (-39 to -44 dBFS, the room is -54.7) |
| badge 4 | 46c793f | Three picture buffers, no wait in the present call | not installed by itself |
| release 1 | 240af7a | The script and a test record in every build | The test round below: all runs to their end |
| badge 5 | 86c1146 | The AMF player | Cannon Fodder 2 from the menu into mission 1 with its music; Cannon Fodder mission 1 with the Amiga files |

`RELEASE=1` at 240af7a (1578272 bytes, 25 pages) ran on the badge in the test round below.

The debug build of 86c1146 is 1747248 bytes, 27 pages. It was deleted from AppFS after the last run, as the
owner asked.

## Measured on the badge

All in debug builds, Cannon Fodder mission 1 started with `--skipintro --skipbriefing -c "Cannon Fodder" -m 1
-p 1`, numbers from the heartbeat line (every 4 s) on the console.

| | badge 1 | badge 2 |
|---|---|---|
| Pictures a second (the game's tick is 50) | 45.8 to 46.0 | 49.9 to 50.1 |
| Engine ticks a second | 45.8 to 46.0 | 49.9 to 50.1 |
| 8 bit to RGB565, a picture | 4.5 ms (after the engine's own 8 to 32 bit pass) | 2.25 ms (all of it) |
| Present call (hand-over to the display task) | 0.09 ms | 0.08 ms |
| Sound mixer | 3.3 to 4.7 ms a second | 2.5 to 3.4 ms a second |
| Idle, core 0 (main thread) | 22% | 73% |
| Idle, core 1 (engine's tick thread, display task) | 73% | 75% |
| Free PSRAM at the start, in the mission | 26.18 MB, 23.50 MB | 23.50 MB in the mission |
| Free internal RAM | 189.7 KB | 189.8 KB |
| Game stack left of 524288 | 515772 | 515772 |
| First picture after the start of the app | about 7.3 s | not read |

- The engine takes about 2.7 MB of PSRAM in a mission. The stacks are far too large (8.5 KB used of 512 KB):
  they can shrink.
- Where the time went in badge 1 (the kit's sampling profiler, 3714 samples in 37 s, main thread): 23% in
  `cSurface::draw` (the 8 to 32 bit pass), 11% in the `memset` that clears the 32 bit surface, 11% in a
  `memcpy`, 15% in the stand-in's 32 to 16 bit pass, 21% in yields while it waits for the tick.

Badge 5 (86c1146), from the log on the card:

| | Cannon Fodder 2, DOS sound and AMF music | Cannon Fodder, Amiga files |
|---|---|---|
| How | the script: campaign menu, hill, briefing, mission 1 | by options into mission 1 |
| Pictures and ticks a second in the mission | 50.0 to 50.1; 44.6 and 48.3 in the 4 s with a kept picture | 49.8, 48.8, 49.8; 43.8 with a kept picture |
| Sound mixer a second | 27 to 34 ms with music, 4.7 ms without | 112 to 181 ms (the engine's Paula mixer, on the audio task) |
| Idle core 0, core 1 | 72%, 76% | 74%, 58 to 66% |
| Free PSRAM in the mission | 23.07 MB | 22.83 MB |
| Free internal RAM | 191 KB | 184 KB |
| Microphone | the music from the hill on: -41 to -45 dBFS at 1.0 to 1.6 kHz, the room was -58.7 | two sounds at the start of the mission at -40.9 dBFS, the room was -53.5 |

- A kept picture (`shot` in the script) writes 192 KB to the card inside the present call: the 4 s with one
  show fewer pictures. That is the script's cost, not the game's.
- Before the three picture buffers (badge 3) the same mission ran at 41 to 45 with both cores 70% idle in
  some stretches. Badge 5 has such a stretch only where a picture was kept or a mission loaded (40.4 once).
- The briefing with the helicopter runs in the engine's "vsync" mode (the stand-in paces it to 60 Hz): 42 to
  50 ticks a second there.
- The camera (`badge_look`) gave a black picture all five times (all of this app): it does not see the
  panel today, or the panel was dark. So no picture of the panel was seen. The pictures that were looked at are the port's own
  RGB565 buffers, written to the card by the script.

## The test round with nobody there (2026-12-25, evening)

The owner asked for tests without them. The release build has no log and no console, so the input script
and a record on the card (`/sd/fodder/fodder-test.txt`, a line every 4 s) now work in every build when
`script.txt` has lines (f537d8a, 240af7a). Release build of 240af7a, 1578272 bytes, 25 pages. 27 minutes of
badge time in two claims.

| Test | Result |
|---|---|
| Release build: installs, starts | pass (it had never been installed) |
| Release, Cannon Fodder from the menu by script, 56 s | pass by the numbers: 49.1 to 49.9 ticks a second from second 30 on, with the Amiga sound at 101 to 169 ms a second; the script's end, back in the launcher. No picture: see the failure below |
| Release, Cannon Fodder 2 from the menu by script, 56 s | pass by the numbers: 48.5 to 50.2 ticks a second from second 30 on (45.7 once); back in the launcher |
| Free memory, release, in a mission | PSRAM 23.4 to 23.7 MB, least ever 23.15 MB; internal 205 KB, least ever 149 to 152 KB (128 KB in the soak) |
| Music, Amiga files, Cannon Fodder (menu, hill, briefing) | pass: -44 to -51 dBFS at 1.0 to 1.6 kHz for 14 s, the room was -59 |
| Music, AMF, Cannon Fodder 2 (hill, briefing) | pass: -40 to -45 dBFS in two stretches, -55 between them (the room was -59) |
| Exit three times in a row (the script's `quit`, as the window's close button: the engine's own `exit()`) | pass: "quitting to the launcher" 14.0 s after each start, the launcher answered each time, and each next start was a clean one (reset reason 3, no "the run before this one crashed" line; the soak was the start after the third) |
| Soak: 10.5 minutes of scripted clicks, shots, map key and space in Cannon Fodder 2 | pass: ran to the script's end at 632 s. PSRAM free 23.68 MB at the start of play, 23.54 MB from the second quarter on to the end; internal free went up (186 KB to 202 KB); game stack mark 515772 the whole run. No leak seen |
| Frame rate in the soak | median 49.9 ticks a second; 40 of 146 lines are below 48 (36.7 to 47.9). Those lines have the music's mixing time (about 26 ms a second), so they are most likely the screens between missions (briefing, "try again", loading), which run in the engine's other pacing mode. Not proven: the record does not say which screen was shown |
| A kept picture (`shot`) in the release build | **fail**, fixed after the round and not run again: the write was an argument of a log call, and the release build compiles log calls out. So the release runs have no picture as proof |
| The camera | fail: black again, also with a fixed exposure |

After the round: the app is deleted from AppFS (107 pages free, only Graceloader left), the data of both
games stays on the card, `args.txt` and `script.txt` are comment-only, `fodder-test.txt` (33 KB) is on
the card.

## Playtest by the owner

- 2026-12-26, about 01:00, on the badge: the release build of 25 December 17:29 (25 pages). The owner's
  words: "Cannon Fodder is AWEOSME".
- Asked which game, which input (keys or USB mouse) and which music, the owner said: "Both one 2 and
  everything . .". So: both games were played by the owner. Input and music are "everything", in their
  words; no single key, the mouse or one kind of music is confirmed beyond that.

## Release 0.1.0 (2026-12-26)

- The owner on the campaign files and the history: "as is unless it has "bad" things in there". The whole
  history was checked before the push (every blob by size, file names, and a search of every commit for
  game data, tokens, keys, home paths and session links): nothing found, pushed as it was.
- https://github.com/annejan/tanmatsu-fodder, tag `v0.1.0` (ae57843). CI built `fodder-tanmatsu.bin`:
  1578960 bytes, 25 pages, SHA-256 3ab9946f37f4ebe67f577e6e39a1a8e7951052bd4760a90c9a0ff99ef81ef85f. It is
  not byte-equal to a local build of the same commit (same size).
- That CI binary was installed on the badge and started once with a script that quits after 18 s: it came
  up, the microphone heard the intro's music (-48 to -52 dBFS, the room -62), it left for the launcher. It
  stays installed.
- Since the release build of 25 December 17:29 that the owner played (93435b2) no code changed: `git diff
  --stat 93435b2 v0.1.0` has README, NOTES, CHANGELOG, REUSE.toml, metadata text and the CI file.
- Store: Nicolai-Electronics/app-repository pull request 366, "Add Cannon Fodder 0.1.0", from the owner's
  fork, branch `add-fodder-0.1.0`. Not merged by this session.
- Out of the repository, the release and the store entry: the two campaign files and the Amiga music files
  (no licence). The README sends the player to OpenFodder's data pack.

## Not verified

- The owner has played both games ("Playtest by the owner": "Both one 2 and everything . ."). Not confirmed
  one by one beyond those words: each key, a USB mouse, each kind of music, a whole mission.
- The panel itself: the camera saw nothing (above). That the display task shows the buffer is known only from
  the kit's counter ("shown" rises, "replaced 0").
- The power button's way out; the pointer by the arrow keys; a USB mouse (one was plugged in and found, not
  moved). The script goes around all of the badge's own input code.
- A normal start without `args.txt` options on the last build (badge 3 did it, with a script).
- The Amiga music by the microphone in a menu, where it plays; Cannon Fodder 2 with the Amiga files on the
  badge (PC only).
- The AMF player against the original DOS player: it was compared with libopenmpt only (below).
- Saving and loading a game; the "ABOUT" screen; the intro (the runs used `--skipintro`); the map overview
  (M), which uses the shrink path of `SDL_RenderCopy`; missions beyond the first of each game.
- The release build with a person, or with a picture as proof (the round above has numbers and sound only).
- The power button: the three exit tests went through the engine's `exit()`, which is where the power
  button's quit request also ends, but nothing pressed the button.
- The Amiga sound path (`cSound_Amiga` on `SDL_OpenAudioDevice`): compiled, never run.

## Lessons for the skill

- An engine that uses little of SDL (here about 140 calls: one window, one streaming texture, events, a mutex, mixer channels) ports faster with a hand-written `SDL.h` and one `.cpp` behind it than with SDL: no SDL build, 6 platform functions, and the same stand-in runs in a headless PC build. The first badge build linked without an engine change and ran a mission on its first start. Source: components/openfodder/shim/SDL.h, port/of_sdl.cpp, port/of_platform.h (57b7926, 7d00e1f). Badge: yes. Belongs: scaffold.md, "which sibling"; choosing.md.
- Count the engine's SDL calls before choosing a sibling: `grep -oh "SDL_[A-Za-z_]*\|Mix_[A-Za-z_]*" Source | sort | uniq -c`. Under about 150 distinct uses with one texture: write the stand-in. Source: this port's scout. Badge: no. Belongs: choosing.md.
- A PC engine that converts its 8 bit picture to a 32 bit SDL surface and then to a texture pays twice on the badge: the 8 to 32 bit pass plus the clear of the surface plus the 32 to 16 bit pass took the main thread to 78% and the game from 50 to 46 pictures a second at 320x200. Replacing the engine's draw function at link time (`-Wl,--wrap=_ZN8cSurface4drawEss`, the mangled name works with `--wrap`) with one that hands the 8 bit pixels and a 256-entry RGB565 table to the stand-in gave 50.0, with the main thread at 27%. Source: port/of_surface.cpp, sources.cmake `OF_LINK_OPTIONS` (5749750). Badge: yes. Belongs: display.md, 8-bit palettes; scaffold/patching.md.
- `--wrap` of a C++ member function: `void __wrap__ZN8cSurface4drawEss(cSurface* self, short, short)` in an `extern "C"` block; protected members by `#define protected public` around the engine's header in that one port file. It only catches calls from other translation units, so check with `grep` that the function has no caller in its own file. Source: port/of_surface.cpp (5749750). Badge: yes. Belongs: scaffold/patching.md.
- ESP-IDF has no working folder. An engine that calls `getcwd()` and then builds every path from it runs unchanged with `-Wl,--wrap=getcwd` returning the data folder on the card. Source: port/of_tanmatsu.cpp `__wrap_getcwd`, components/openfodder/CMakeLists.txt (7d00e1f). Badge: yes. Belongs: scaffold/patching.md; storage-memory.md.
- An engine's own `std::thread` gets its stack from internal RAM by default. `esp_pthread_set_cfg()` just before the engine starts, with `stack_alloc_caps = MALLOC_CAP_SPIRAM`, a size, a core and a name, moves it without an engine change; it applies to threads made by the calling task. Source: port/of_tanmatsu.cpp gameTask (7d00e1f). Badge: yes. Belongs: storage-memory.md; symptoms/3-crash-at-load.md.
- ESP-IDF 6's `scandir()` logs an error line for every folder that does not exist (`E scandir: Failed to open directory`). An engine that probes for 20 data folders in two spellings fills the log: `esp_log_level_set("scandir", ESP_LOG_NONE)`. Source: port/of_tanmatsu.cpp (5749750). Badge: yes. Belongs: symptoms.md (log noise); storage-memory.md.
- An SDL game that uses relative mouse mode may ignore motion until it has seen `SDL_WINDOWEVENT_FOCUS_GAINED`: an SDL stand-in must send that event once at the start. Here the pointer stayed in the middle of the menu until it did. Found on the PC with an input script, before any badge run with input. Source: port/of_sdl.cpp `SDL_PollEvent` (e78b163); openfodder Source/Fodder.cpp, the handling of `eEvent_Focus`. Badge: no. Belongs: input.md.
- The same engine keeps only the last motion event of a poll round and drops a motion of more than 100 pixels: the stand-in adds all pointer motion since the last poll into one event and clamps it. Source: port/of_sdl.cpp `SDL_PollEvent` (57b7926). Badge: no. Belongs: input.md.
- SDL_mixer's "channel finished" callback runs on the audio thread in SDL. The engine's callback here changes a `std::vector` without a lock. In a stand-in, run it on the game's thread (at the next `Mix_PlayChannel` or poll) and not on the audio task. Source: port/of_mixer.cpp `reportEnded` (57b7926). Badge: yes (no crash in 3 runs with effects). Belongs: audio.md.
- Cannon Fodder's PC effects are Creative Voice (VOC) files inside `CF_ENG.DAT`, loaded with `Mix_LoadWAV_RW`: a stand-in for SDL_mixer needs a VOC reader (block types 1 and 9, 8 bit PCM), 60 lines. Source: port/of_mixer.cpp (57b7926). Badge: yes. Belongs: audio.md.
- One input script format for the host build and the badge's debug build (`<ms> key|move|down|up|shot|end`) lets a walk through the menus be made on the PC in seconds a try and then run unchanged on the badge, with kept pictures (PPM on the card) as proof. Source: port/of_script.h, of_script.cpp (e78b163). Badge: yes. Belongs: tanmatsu skill references/unattended.md; diagnostics.md, "Test on the host first".
- A wait for the panel in the present call can slow the whole game when the engine presents while it holds a lock that its timer thread needs: here 41 to 45 ticks a second instead of 50, with both cores 70% idle. Three picture buffers and no wait (tpk_display.h says so: "With three pictures the game always has one to draw into") gave 50. An idle CPU with a low frame rate means a wait, not work: look for it before any optimising. Source: port/of_tanmatsu.cpp `ofp_present` (46c793f); openfodder Source/Fodder.cpp `Video_Sleep`, `Interrupt_Sim`. Badge: yes. Belongs: display.md; symptoms/6-slow.md.
- A picture written to the card from the present path (a script's screenshot, 192 KB PPM) costs about 6 pictures of that 4 s heartbeat: do not read a frame rate from a heartbeat that has one. Source: fodder-log of 86c1146. Badge: yes. Belongs: tanmatsu skill references/unattended.md.
- Cannon Fodder 2's DOS music is DSMI "AMF" version 14 (`AMF\x0e`), 4-channel modules converted from MOD: a player for the 13 commands in use is 400 lines, and costs 27 to 34 ms of mixing a second at 44100 Hz on the badge. The format is described in OpenMPT's soundlib/Load_amf.cpp. Source: port/of_amf.cpp (86c1146). Badge: yes. Belongs: audio.md, music formats.
- A module player can be checked without ears: render the same file with `ffmpeg -i x.AMF -f s16le` (ffmpeg with libopenmpt) and compare the level per 0.1 s and the strongest frequency per 0.5 s. The waveforms themselves do not correlate (a 0.7% pitch difference is enough). Left and right must be compared apart: a narrower stereo width looked like a 43 times louder channel. Source: host/amf2raw.cpp; this session's tools. Badge: no. Belongs: audio.md; diagnostics.md, "Test on the host first".
- The engine's Paula mixer (from ScummVM, for the Amiga music) costs 112 to 181 ms a second on the badge at 44100 Hz, four to six times the AMF player. Source: fodder-log of 86c1146. Badge: yes. Belongs: audio.md.
- `badge_look` gave an all-black picture five times on 2026-12-25, all of this app while its log said pictures were shown: check the camera with one picture of the launcher before a run that depends on it, and have the app write its own picture to the card as the fallback. Source: this session. Badge: yes. Belongs: tanmatsu skill references/unattended.md.
- A function call with a side effect inside `ESP_LOGI(...)` does not run in a build with the log compiled out: `ESP_LOGI(TAG, "%s", write_file() ? "" : "failed")` wrote the file in the debug build and nothing in the release build. Keep work out of log arguments; test the release build for what the debug build did. Source: port/of_tanmatsu.cpp `ofp_present` (the commit after 240af7a). Badge: yes. Belongs: tanmatsu skill references/unattended.md; release.md checklist.
- A release build has no log and no console, so a test with nobody there needs its own record: here a script on the card switches on a 4 s line in a file on the card (frame rate, ticks, free and least-ever heap, stack mark, reset reason at the start, "quitting" at the end), and main.c adds a line when the crash record says the run before crashed. With that, install, both games, three exits and a 10 minute soak of the release build took 27 minutes of badge time. Source: port/of_tanmatsu.cpp `testLine`, main/main.c (f537d8a). Badge: yes. Belongs: tanmatsu skill references/unattended.md; release.md.
- OpenFodder's quit is `exit(0)` from the game thread while its timer thread still runs: on a PC build that is "terminate called without an active exception"; on the badge `-Wl,--wrap=exit` goes straight to the launcher and never runs the destructors. Source: openfodder Source/Fodder.cpp:19231; port/of_tanmatsu.cpp `__wrap_exit`. Badge: yes (three exits). Belongs: scaffold/patching.md.
- `badge_status` showed more minutes left than the claim could have (10 of 15 after 10 minutes): do not plan on its number, keep your own clock. Source: this session, 17:28. Badge: yes. Belongs: shared-badge.md; mcp/tanmatsu_mcp.py.
- The sibling CI's `fsfe/reuse-action` with `--include-submodules lint` fails a port whose LICENSES/ has a text that only the linked ESP-IDF libraries use (Apache-2.0: "unused licence"). tanmatsu-syndicate's `tools/reuse-check.sh` (reuse 6.3.0, the unused list filtered) is the step to copy. Also: `submodules: recursive` in CI and `git clone --recursive` in a README pull an engine's own submodules; OpenFodder's is its unlicensed data pack. Use one level. Source: .github/workflows/build.yml (e2fc801, ae57843); CI run 51868964723. Badge: no. Belongs: release.md, checklist; scaffold.md.
- A local release build and the CI build of the same commit were the same size and not byte-equal: the binary to test on the badge before the pull request is the CI one. Source: this release. Badge: yes. Belongs: release.md.
- A release build with no console cannot be left by a script-less start with nobody at the badge: for the "start it once" check before a release, a script on the card with one `quit` line brings the launcher back, and the card record shows the start. Source: this release. Badge: yes. Belongs: release.md; tanmatsu skill references/unattended.md.
- A GOG installer for Linux (`gog_*.sh`, makeself) is a zip archive after the script: `unzip -q installer.sh -d dir` opens it without running it (unzip warns about the extra bytes at the start and returns 1); the game is in `data/noarch/data`. Source: this port's scout. Badge: no. Belongs: choosing.md or storage-memory.md, game data.
- Two sub-sessions of one coordinator session have the same identity for the tanmatsu MCP server: `badge_claim` of the second replaces the claim of the first without an error, `badge_status` shows the other's claim as "(yours)", and the first then gets "outside the SD folders of your claim" or "claim the badge first". A sub-session must read `badge_status` and compare the holder's name with its own before each badge step, and a coordinator must give the badge to one sub-session at a time. Source: this session, 2026-12-25 13:37, fodder-port and hexen2-port. Badge: yes. Belongs: shared-badge.md; mcp/tanmatsu_mcp.py (a claim by another holder name should fail or warn).
- ImageMagick's policy on this machine refuses to write outside the current folder and to `-`: run `magick` in the folder of its output. Source: this session. Badge: no. Belongs: nowhere in the skill (machine note).
