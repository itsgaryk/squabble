# Architecture

Quarrel runs on Denki's in-house **XBJam** engine: C++ with an embedded Lua 5.1.4 VM,
Direct3D 9 (Xenos) rendering with HLSL effects, XAudio2 + XACT audio, and an XUI front end.
Squabble keeps the original engine's structure and names (`XBJam::CRenderManager`, …)
where they are known from the binary, and swaps only the console services underneath.

## Modules

| Directory | Replaces | Notes |
| --- | --- | --- |
| `src/platform/` | Xbox kernel, XAM, XInput, file system | SDL3: window, events, input, timing, paths. The only module that includes SDL. |
| `src/render/` | Direct3D 9 / Xenos, D3DX effects | Renderer interface; first backend OpenGL ES 3.0 / WebGL 2 (runs on all six targets). Shaders are written fresh in GLSL ES; the original HLSL is never copied. |
| `src/audio/` | XAudio2, XACT runtime | Mixer on an SDL3 audio stream; plays the cue tables the importer produces from XACT banks. |
| `src/engine/` | XBJam core | Managers (render tree, textures, buffers, entities, particles, scenes, network), main loop, memory, resources. |
| `src/input/` | XInput, XAM keystrokes | XBJam input manager (4 pads, edge detection, dead zones, keystrokes) over an SDL3 device layer: gamepads, keyboard and mouse as virtual pad 0, touch/mouse pointer events. Bindings: [controls.md](controls.md). |
| `src/script/` | Lua 5.1.4 + bindings | Vendored Lua 5.1.x; reimplemented engine tables called by the game scripts (`Script`, `Game`, `Quarrel`, `EntityManager`, `GameText`, `AIData`, …). |
| `src/game/` | Quarrel game code | Rules, territories, word validation and scoring, turns, AI players, ceremonies, challenge levels, tutorial. |
| `src/online/` | Xbox Live matches | Online matches: the referee that decides them, the events and requests that travel between the copies of the game, and the match each copy keeps from them. And the connection to the room server (`server/`). No graphics. See [Online matches](#online-matches). |
| `src/ui/` | XUI (`GameProject.xzp`) | Front-end screens rebuilt from the imported XUI scene data. |
| `tools/importer/` | — | Reads the original STFS package / zip / folder and writes open formats (PNG/KTX, WAV/OGG, JSON, Lua) to the asset folder. |
| `tools/launcher/` | — | Windows launcher: checks and imports the game file, then starts the game in the chosen window mode and resolution. `tools/ffmpeg/` builds the sound converter it ships. |

## Rules

* No original game data in this repository, including tests and fixtures.
* Deliberate differences from the original are listed in [DIFFERENCES.md](DIFFERENCES.md) and stay.
* Platform-specific code only in `src/platform/` and render/audio backends.
* Data is big-endian in the original files; the importer converts to native formats so the runtime never byte-swaps.
* Xbox Live services (leaderboards, avatars, matchmaking) are stubbed behind interfaces; achievements are earned and kept offline; online matches do not use Xbox Live (see below).

## Online matches

One **referee** (`online/Referee.h`) decides a match: it has the rules, its own random numbers, the
letters and the computer players. It writes down what happened as numbered **events**
(`online/Protocol.h`). Every copy of the game, the creator's too, applies the same events in the same
order to its own `game::CGame` (`online/MatchCore.h`), and sends the referee its player's choices as
**requests**. Copies never run the rules' random numbers themselves, and never have to run in step.

* The events of a match, from the first, are the match: they replay it, and bring a late copy up to date.
* After each decision a check event carries a print of the match's state; a copy that differs knows at once.
* A quarrel's time is measured on each player's own copy, from when the letters appear there. The others
  only hear that a word is in until all of them are.
* The clocks of a turn and of a quarrel's words start when every screen is ready, on all of them at once
  (`SClockEvent`), and go by real time. Only the current player's own clock ends the turn; the referee steps in a little later.
* Anything that changes an event, a request or a rule raises `kProtocolVersion`.
* A **room server** ([server/](../server/README.md)) passes the copies' messages on. `online/Session.h` is a
  copy's place in a room: the host's runs the referee. `app/OnlineRoom.h` puts its match on screen, where
  `app/OnlineMatch.h` lets the events (`online/Feed.h`) decide what a local match decides itself.
  `ui/OnlineScenes.h` has its menus: make a match, join with a code, and the lobby.
* Every copy keeps all the events. When the host is gone the server names another, whose copy goes on as the referee
  from them (`CReferee::GoOn`). Somebody who comes back gets them all, and their screen goes on at the last move
  (`CFeed::CatchUp`). The match waits meanwhile (`SPauseEvent`), as it does when a player pauses it: always between two
  moves, never in a quarrel. The host may have a computer player take the seat instead (`SPlayerEvent`).
* An offline match does not use any of this.

## In the browser

* **The page** (`web/page/`) asks for the player's Quarrel file once, and starts the game with what was made of it.
  Nothing of Quarrel is on the web server.
* **Importing** happens in a worker, with the desktop's importer (`web/WebImport.cpp`). A browser has no ffmpeg to
  run, so `WaveDecoder` hands each sound to the page's scripts, and `sound.wasm` converts it: FFmpeg's XMA decoder
  and libvorbis, a program of its own because of its licence (`web/sound/`). The importer goes over the sounds
  twice, first to collect them, so that several workers can convert them side by side.
* **Keeping it**: the files go into the browser's database (`storage.js`), and into the game's memory when it
  starts. Progress and settings are in another database, which Emscripten's IDBFS writes.
* **The loop** belongs to the browser, so `platform::RunLoop` calls `AppClass::Step`. Out of sight the game stands
  still, except in an online match: there a worker's timer keeps it going, because the others wait for it.
* **Online matches** use the browser's WebSocket and the same room server (`src/online/WebSocket.cpp`).

## Build layout

Each directory under `src/` builds its own static library `squabble_<module>`; `squabble_runtime`
links them all. Importer converters go in `tools/importer/converters/<area>/` with their own
`CMakeLists.txt` that adds sources to `squabble_import_lib`. Keep changes inside your module
so parallel branches rarely conflict.
