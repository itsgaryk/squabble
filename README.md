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

*Last updated: 20 December 2026.*

**Overall: a full match is playable from the menus with a pad or keyboard.**

| Area | Status | Done | Remaining |
|---|---|---|---|
| Asset importer | ✅ Done | Package/zip reader, textures, models, levels, animations, text, fonts, XACT audio (17, 18, 19, 20, 35) | Little-people animation binary (38) |
| Engine core | 🟢 Mostly done | Main loop, managers, resources, entities, timing (21) | Allocator, async file I/O, leftovers (37) |
| Scripting (Lua 5.1) | 🟢 Mostly done | Lua bindings, data loaders, Game/Quarrel hosts (24, 39, 44) | Remaining host stubs (59) |
| Game logic | 🟢 Mostly done | Territories, battles, words, scoring, turns, state flow, challenges, transfers (25, 41, 42, 65, 98) | Spoils of war, backup troop (81) |
| AI opponents | ✅ Done | Map strategy, word skill, transfers, powerups (40, 65) | — |
| Draw engine | 🟡 In progress | Render tree, textures, particles, GLES3/GL3.3 backend, fonts (22, 45, 35) | Render-state fidelity (46, 47) |
| Level view | 🟡 In progress | Little people, game camera, intro track (60), ambient effects and effect entities (85) | Level particle emitters, quarrel cameras (86) |
| Audio | 🟢 Mostly done | SDL3 mixer, banks, music, every game sound event (23, 51, 61, 99) | XACT extras (52), on-demand loading (108), volume options (83) |
| Front end | 🟡 In progress | Main menu, match setup, challenges, settings, pause, play again (26, 66, 67) | Menu backdrop, play pal, wheel animation, help pages (68, 82, 90) |
| In-game HUD and ceremonies | 🟡 In progress | Map screen, quarrel screen, word entry, timers, turn order (67, 97) | HUD polish, ceremony stubs, text sparkles (84, 87, 88) |
| Input | 🟡 In progress | Pads and keyboard (27, 36) | Rumble and input gate (56), touch and mouse (58) |
| Tutorial | ⚪ Not started | Tutorial logic (42) | Starting it from the menus (89) |
| Xbox Live services | ⚪ Not started | — | Achievements, leaderboards, avatars as local stubs (28) |

### Ports

| Platform | Status | Ticket |
|---|---|---|
| Windows x64 | 🟡 Builds and runs; first test build played by the owner | 102 |
| Linux | 🟡 Built and passed its tests in CI (22 December 2026); runs headless; not built automatically for now | 103 |
| macOS | 🟡 Built and passed its tests in CI (21 December 2026); not yet run on a Mac; not built automatically for now | 104 |
| Web (WebGL2) | 🟠 Compiles with Emscripten; not yet run in a browser | 105 |
| Android | 🟠 APK builds; crashes on first launch on a test phone | 106 |
| iOS | ⚪ Not started | 107 |

Planned after the port: widescreen, online multiplayer, team portraits instead of
Xbox avatars (110), player name entry (111).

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
