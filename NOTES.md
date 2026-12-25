# Notes: Cannon Fodder 1 and 2 on the Tanmatsu (OpenFodder)

The first session wrote this on 2026-12-25, as a sub-session of the owner's coordinator session. The owner was
not there: nobody has played this port.

## The owner's answers

- "Cannon Fodder 1 and 2 from GoG in Downloads . . let's go" (through the coordinator). The installers are
  `~/Downloads/gog_cannon_fodder_2.0.0.1.sh` and `gog_cannon_fodder_2_2.0.0.1.sh`.
- Rules of the task: one CPU core for builds (`taskset -c 2`, `-j1`); the installers are not run, only unpacked
  into `gamedata/` (git-ignored); game files go nowhere else but the badge's card; no download of game files;
  no push, no GitHub repository, no tag, no store pull request; the card only in `/sd/fodder`; no other app is
  deleted from AppFS.

## Open questions for the owner

1. **Music.** There is none now. With the PC data OpenFodder plays WAV files for Cannon Fodder (no release has
   them) and the `.AMF` modules for Cannon Fodder 2 (needs a module player; SDL_mixer has one, the port has
   not). With the Amiga's `JON.*`, `WAR.*`, `DES.*` ... files in the data folder it plays the Amiga music for
   both games with its own Paula mixer, which is in the build already (`cSound_Amiga`, not tried). OpenFodder's
   data repository has those Amiga files; they are game files that you did not give, so they were not used.
   Choose: (a) the Amiga files from OpenFodder/data, (b) an AMF player for Cannon Fodder 2 only, (c) no music.
2. **The campaign files.** `Campaigns/Cannon Fodder.ofc` and `Cannon Fodder 2.ofc` (JSON: mission names, map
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

## Decisions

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
| badge 3 | e78b163 | Input script, a focus event at the start (the pointer did not move without) | BADGE3 |

`RELEASE=1` builds and links (1565376 bytes, 24 pages); it was not installed.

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

BADGEMEASURE

## Not verified

- No person has played it: not the keys, not a USB mouse, not the sound by ear, not a whole mission.
NOTVERIFIED
- Saving and loading a game; the "ABOUT" screen; the intro (the runs used `--skipintro`); the map overview
  (M), which uses the shrink path of `SDL_RenderCopy`; missions beyond the first of each game.
- The release build on the badge.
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
- One input script format for the host build and the badge's debug build (`<ms> key|move|down|up|shot|end`) lets a walk through the menus be made on the PC in seconds a try and then run unchanged on the badge, with kept pictures (PPM on the card) as proof. Source: port/of_script.h, of_script.cpp (e78b163). Badge: BADGESCRIPT. Belongs: tanmatsu skill references/unattended.md; diagnostics.md, "Test on the host first".
- A GOG installer for Linux (`gog_*.sh`, makeself) is a zip archive after the script: `unzip -q installer.sh -d dir` opens it without running it (unzip warns about the extra bytes at the start and returns 1); the game is in `data/noarch/data`. Source: this port's scout. Badge: no. Belongs: choosing.md or storage-memory.md, game data.
- Two sub-sessions of one coordinator session have the same identity for the tanmatsu MCP server: `badge_claim` of the second replaces the claim of the first without an error, `badge_status` shows the other's claim as "(yours)", and the first then gets "outside the SD folders of your claim" or "claim the badge first". A sub-session must read `badge_status` and compare the holder's name with its own before each badge step, and a coordinator must give the badge to one sub-session at a time. Source: this session, 2026-12-25 13:37, fodder-port and hexen2-port. Badge: yes. Belongs: shared-badge.md; mcp/tanmatsu_mcp.py (a claim by another holder name should fail or warn).
- ImageMagick's policy on this machine refuses to write outside the current folder and to `-`: run `magick` in the folder of its output. Source: this session. Badge: no. Belongs: nowhere in the skill (machine note).
