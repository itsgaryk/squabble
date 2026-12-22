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

**Overall: all 2,530 functions the game needs have been decided: rebuilt, replaced by a
library or left out for a reason. A full match and the tutorial play from start to finish.**

An independent check on 22 December 2026 read 60 of the rebuilt functions, chosen at random
with more weight on the large ones, against the original. 11 differed. Those are fixed, but
more differences of the same kind, mostly small and visual, are likely in large functions
that have not been read a second time.

| Area | Status | Confirmed by the check | Still open |
|---|---|---|---|
| Asset importer | ✅ Done | A full import: 1,250 files, no failures | — |
| Engine core, input, saved progress | ✅ Done | Tests | — |
| Scripting (Lua 5.1) | ✅ Done | The original's ceremony and tutorial scripts run | — |
| Game logic and computer opponents | ✅ Done | Whole matches with two and four players; backup troops, also in the tutorial | — |
| Draw engine and level view | 🟢 Rebuilt | Matches filmed; the camera's shots corrected | Second reading of large functions |
| Little people and cards | 🟢 Rebuilt | Matches filmed; the choice of animations corrected | Second reading of large functions |
| Quarrel screen and ceremonies | 🟢 Rebuilt | Quarrels of two and of all players, bad words, a player wiped out | Second reading of large functions |
| Front end, play pal and tutorial | 🟢 Rebuilt | The tutorial played to its end | Second reading of large functions |
| Audio | ✅ Done | Tests | Loading sounds on demand (108) |
| Xbox Live services | ➖ Left out | — | Online play is planned for later |

### Ports

| Platform | Status | Ticket |
|---|---|---|
| Windows x64 | 🟡 Builds and runs; first test build played by the owner | 102 |
| Linux | 🟡 Built and passed its tests in CI (22 December 2026); runs headless; not built automatically for now | 103 |
| macOS | 🟡 Built and passed its tests in CI (21 December 2026); not yet run on a Mac; not built automatically for now | 104 |
| Web (WebGL2) | 🟠 Compiles with Emscripten; not yet run in a browser | 105 |
| Android | 🟠 APK builds; crashes on first launch on a test phone | 106 |
| iOS | ⚪ Not started | 107 |

Planned after the port: widescreen, online multiplayer, player name entry (111).

## Building

Requirements: CMake 3.24+, a C++20 compiler, Ninja (recommended). Dependencies (SDL3, …)
are fetched at configure time.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
```

On Linux, install SDL3's [build dependencies](https://wiki.libsdl.org/SDL3/README-linux#build-dependencies) first.

## Importing your game data

```sh
./build/tools/importer/squabble-import "<your Quarrel package, zip or extracted folder>" <output-dir>
```

The game looks for assets in `$SQUABBLE_ASSETS`, or in the per-user data folder
(`SDL_GetPrefPath("Squabble", "Squabble")/assets`).

## Layout

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md). Contributors and agents follow
[docs/WORKFLOW.md](docs/WORKFLOW.md).
Where Squabble differs from the original on purpose is in [docs/DIFFERENCES.md](docs/DIFFERENCES.md).
