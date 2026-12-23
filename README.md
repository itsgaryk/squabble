# Squabble

A source port of **Quarrel** (Denki, Xbox Live Arcade 2012), rebuilt from a
decompilation of the original game into portable C++20.

Targets: Windows, Linux, macOS, iOS, Android and Web.

> **No game data is included.** Squabble needs your own copy of Quarrel for Xbox 360.
> The importer converts it into the asset folder the game reads.

## Decomp progress

This is a functional (non-matching) decompilation: each system is rebuilt from the
original executable so that it behaves the same, not so that it compiles to the same
bytes. Work is tracked in Linear (team *Decomp Projects*, project *Quarrel Decomp*);
ticket numbers below are `DECOMP-n`.

*Last updated: 22 December 2026.*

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
| Online matches | 🟠 Started | Tests: whole matches between up to four copies of the game; copies of the finished program, one of them the Windows one under Wine, play each other through the room server on the internet. Menus to make a match and to join one with a code. Players who drop out, the creator too, and come back into the match | A match between two real PCs |
| Xbox Live services | ➖ Left out | — | — |

### Ports

| Platform | Status | Ticket |
|---|---|---|
| Windows x64 | 🟡 Builds and runs; second round of testing by the owner starts with the build of 22 December 2026 | 102 |
| Linux | 🟡 Built and passed its tests in CI (22 December 2026); runs headless; not built automatically for now | 103 |
| macOS | 🟡 Built and passed its tests in CI (21 December 2026); not yet run on a Mac; not built automatically for now | 104 |
| Web (WebGL2) | 🟡 Runs in Chromium (23 December 2026): importing the game file, menus, matches, sound, saving, touch, and an online match with the PC version. Not yet tried on real phones, or in Firefox and Safari | 105 |
| Android | 🟠 APK builds; crashes on first launch on a test phone | 106 |
| iOS | ⚪ Not started | 107 |

Planned after the port: widescreen.

## Building

Requirements: CMake 3.24+, a C++20 compiler, Ninja (recommended). Dependencies (SDL3, …)
are fetched at configure time.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

On Linux, install SDL3's [build dependencies](https://wiki.libsdl.org/SDL3/README-linux#build-dependencies) first.

The web version is a page that any web server can hand out. `web/build.sh <output-dir>` builds it, and fetches
Emscripten if it is not there. Vercel does so for every change to `main` that touches it ([web/vercel.json](web/vercel.json)).

## Importing your game data

In the browser, choose your Quarrel game file on the page. It is converted on your own device, kept in the
browser and not uploaded.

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
