# Squabble

A source port of **Quarrel** (Denki, Xbox Live Arcade 2012), rebuilt from a
decompilation of the original game into portable C++20.

Targets: Windows, Linux, macOS, iOS, Android and Web.

> **No game data is included.** Squabble needs your own copy of Quarrel for Xbox 360.
> The importer converts it into the asset folder the game reads.

## Status

Early work in progress. The decompilation is tracked in Linear
(team *Decomp Projects*, project *Quarrel Decomp*).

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
