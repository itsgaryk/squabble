# Squabble

A source port of **Quarrel** (Denki, Xbox Live Arcade 2012), rebuilt from a
decompilation of the original game into portable C++20.

Targets: Windows, Linux, macOS, iOS, Android and Web.

> **No game data is included.** Squabble needs your own copy of Quarrel for Xbox 360.
> The importer converts it into the asset folder the game reads. See
> [Compatible versions of Quarrel](#compatible-versions-of-quarrel).

## What Squabble adds

Squabble plays like the original, with these additions. The full list, with what the original does
in each case, is in [docs/DIFFERENCES.md](docs/DIFFERENCES.md).

* **Online multiplayer** with friends, on their own computers: see [below](#online-multiplayer).
* **Mouse, keyboard and touch** in the menus, on the map and for making words. The match and the menus
  have buttons to press, and with a controller the original's prompts come back. See
  [docs/controls.md](docs/controls.md).
* **Wide screens**: the picture fills screens wider than 16:9, up to 2.4:1, instead of having black bars.
* **Sharper letters**: letters and troop numbers stay sharp whatever the camera looks at.
* **Your own name** in the game, set in the Settings menu or the Windows launcher.
* **Music and effects volume** in the Settings menu.
* **Offline achievements**: the original's twelve, earned by its own rules and kept on your computer.
* **Quicker to the menu**: the opening logos are skipped (`--intro` plays them).
* **A Windows launcher** that checks and imports your game file, and sets the resolution and window mode.

## Online multiplayer

The original's Xbox LIVE matches are replaced by private matches between friends. Choose **Play Online** in
the main menu, then make a match and give its code to your friends, or join one with a code.

* Two to four people play, each on their own computer. Computer players can take the empty places.
* The host chooses how the starting order is made: **Random**, or **Battle**, where everybody makes a word
  from the same letters and the best score plays first.
* Any player can pause the match, except during a battle. That player or the host resumes it.
* If somebody loses the connection, the match waits. They are brought back by themselves or with the code,
  and until then the host can let a computer player take over.
* If the host leaves during a match, another player's game takes over as host.

Everybody needs the same version of Squabble. Matches go through the project's own room server, which only
passes messages on and holds no game data. The address of another one goes in the launcher's Server box, and then
everybody in the match needs it. [docs/ROOM_SERVER.md](docs/ROOM_SERVER.md) describes the messages such a server passes.

There is no matchmaking with strangers and there are no ranked matches or leaderboards. Achievements are
for offline play.

## Compatible versions of Quarrel

| Version | Works? |
|---|---|
| Xbox 360, Xbox Live Arcade (title id `584111EA`), the "World" release | ✅ Yes. This is the copy Squabble is developed and tested with |
| Another package of the Xbox 360 game with the same title id | ❔ Not tried. The importer does not refuse it for being another release |
| Quarrel for any other system | ❌ No. The importer only reads the Xbox 360 game's files |

The game can be the Xbox 360 package itself (a long name of letters and numbers, without an extension) or a
zip with the package in it. The command-line importer also takes a folder with the extracted files. The
Windows launcher checks that the file is Quarrel, complete and undamaged before it imports it.

## Decomp progress

This is a functional (non-matching) decompilation: each system is rebuilt from the
original executable so that it behaves the same, not so that it compiles to the same
bytes. Work is tracked in Linear (team *Decomp Projects*, project *Quarrel Decomp*);
ticket numbers below are `DECOMP-n`.

*Last updated: 25 December 2026.*

**Overall: the decompilation is complete, signed off by the project owner on 22 December 2026.
All 2,530 functions the game needs are rebuilt, replaced by a library or left out for an agreed
reason. A full match and the tutorial play from start to finish.**

Complete does not mean proven identical. The large rebuilt functions were read against the
original a second time, and so were all the little people, the players' badges and the menu
set-up. What differed is fixed. Most of the other small functions were only sampled, so small
differences, mostly visual, may remain. Whatever playing the test build turns up is handled as
an ordinary fix.

| Area | Status | How it was checked | Still open |
|---|---|---|---|
| Asset importer and Windows launcher | ✅ Done | A full import: 1,250 files, no failures; the launcher run under Wine | — |
| Engine core, input, saved progress | ✅ Done | Tests; large functions read twice | — |
| Scripting (Lua 5.1) | ✅ Done | The original's ceremony and tutorial scripts run | — |
| Game logic and computer opponents | ✅ Done | Whole matches with two and four players; large functions read twice | — |
| Draw engine and level view | ✅ Done | Matches filmed; large functions read twice | — |
| Little people and cards | ✅ Done | Matches filmed; every function read twice | — |
| Quarrel screen and ceremonies | ✅ Done | Quarrels filmed; large functions read twice | — |
| Front end, play pal and tutorial | ✅ Done | The tutorial played to its end; menus filmed, also going Back; large functions read twice | — |
| Audio | ✅ Done | Tests | — |
| Online matches | ✅ Done | Tests: whole matches between up to four copies of the game, with players who drop out and come back; matches over the internet through the room server, also played by the project owner | Matchmaking with strangers is a wish for later |
| Xbox Live services | ➖ Left out | — | — |

### Ports

| Platform | Status | Ticket |
|---|---|---|
| Windows x64 | 🟢 Builds, runs and is played by the project owner; the only platform built and tested automatically for now | 102 |
| Linux | 🟡 Built and passed its tests in CI (22 December 2026); runs headless; not built automatically for now | 103 |
| macOS | 🟡 Built and passed its tests in CI (21 December 2026); not yet run on a Mac; not built automatically for now | 104 |
| Web (WebGL2) | 🟡 Runs in Chromium (23 December 2026): menus, matches, sound, saving, touch, and an online match with the PC version. Also opened on a real phone. Not yet tried in Firefox and Safari | 105 |
| Android | 🟠 APK builds; crashes on first launch on a test phone | 106 |
| iOS | ⚪ Not started | 107 |

## Building

Requirements: CMake 3.24+, a C++20 compiler, Ninja (recommended). Dependencies (SDL3, …)
are fetched at configure time.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

On Linux, install SDL3's [build dependencies](https://wiki.libsdl.org/SDL3/README-linux#build-dependencies) first.

The game also compiles with Emscripten (`emcmake cmake -S . -B build-web`). The page around it is kept elsewhere,
in a private repository that uses this one.

## Importing your game data

Check first that you have a [compatible version](#compatible-versions-of-quarrel).

On Windows, start `Squabble Launcher.exe` from the [test build](tools/launcher/README.txt). Choose your
Quarrel game file (the zip, or the package inside it) and the launcher checks it and imports it. Then
pick the window mode and resolution and press Play.

The command-line importer does the same on every desktop. It needs [FFmpeg](https://ffmpeg.org) on the
`PATH`, or named by `SQUABBLE_FFMPEG`, to convert the sound.

```sh
./build/tools/importer/squabble-import "<your Quarrel package, zip or extracted folder>" <output-dir>
```

The game looks for assets in `$SQUABBLE_ASSETS`, or in the per-user data folder
(`SDL_GetPrefPath("Squabble", "Squabble")/assets`).

## Layout

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Contributors and agents follow
[docs/WORKFLOW.md](docs/WORKFLOW.md).
Where Squabble differs from the original on purpose is in [docs/DIFFERENCES.md](docs/DIFFERENCES.md).
