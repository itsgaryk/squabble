// Entry point: the equivalent of the XEX's main (0x82134188), which starts the
// performance counter and runs the global AppClass. The main loop itself is
// AppClass::Run (src/engine/App.cpp); the game is wired onto the engine by
// app::CGameGlobals (src/app/GameGlobals.h).
//
// Options:
//   --headless          SDL's dummy video/audio drivers and no renderer (CI, servers)
//   --offscreen         SDL's offscreen video driver: renders through EGL without a
//                       window (Mesa llvmpipe works), dummy audio
//   --frames N          quit after N frames
//   --level NAME        load Levels/NAME.json after start-up and show it
//                       (until the front end exists), e.g. Q1_Forest_2Player
//   --ceremony NAME     with --level: start the level empty and run the Lua
//                       ceremony NAME (e.g. Ceremony_LevelAssemble) as a thread
//   --screenshot PATH   save the last frame as a BMP (with --frames)
//   --no-audio          do not open an audio device
// SQUABBLE_HEADLESS=1 is the same as --headless. Assets are read from
// SQUABBLE_ASSETS (the squabble-import output folder) or the user data folder.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <cstring>
#include <string>

#include "app/GameGlobals.h"
#include "app/Screenshot.h"
#include "engine/App.h"
#include "engine/Debug.h"
#include "platform/Platform.h"

int main(int argc, char** argv) {
    bool headless = SDL_getenv("SQUABBLE_HEADLESS") != nullptr;
    bool offscreen = false;
    bool audioDevice = true;
    long frames = 0;
    std::string level;
    std::string screenshot;
    std::string ceremony;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) headless = true;
        else if (std::strcmp(argv[i], "--offscreen") == 0) offscreen = true;
        else if (std::strcmp(argv[i], "--no-audio") == 0) audioDevice = false;
        else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) frames = std::strtol(argv[++i], nullptr, 10);
        else if (std::strcmp(argv[i], "--level") == 0 && i + 1 < argc) level = argv[++i];
        else if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) screenshot = argv[++i];
        else if (std::strcmp(argv[i], "--ceremony") == 0 && i + 1 < argc) ceremony = argv[++i];
    }
    if (headless) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    } else if (offscreen) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    }

    if (!platform::Init({})) return 1;

    app::SStartupOptions options;
    options.headless = headless;
    options.audioDevice = audioDevice;
    app::CGameGlobals::Install(options);
    if (!level.empty()) {
        app::CGameGlobals::AddInitStep([level, ceremony] {
            if (!app::CGameGlobals::LoadLevel(level, !ceremony.empty())) {
                XBJam::Debug_SetChannel("Game");
                XBJam::Debug_Printf("--level %s: not found", level.c_str());
                return;
            }
            if (!ceremony.empty()) app::CGameGlobals::StartScriptThread(ceremony);
        });
    }
    long frame = 0;
    if (!screenshot.empty() && frames > 0) {
        app::CGameGlobals::AddUpdateStep([&frame, frames, screenshot](float) {
            if (++frame != frames) return;
            XBJam::CRenderManager* rm = app::CGameGlobals::RetRenderManager();
            if (!rm || !app::SaveScreenshot(*rm, screenshot)) {
                XBJam::Debug_SetChannel("Game");
                XBJam::Debug_Printf("Couldn't save the screenshot %s", screenshot.c_str());
            }
        });
    }

    auto app = AppClass::Create();
    // Frame limiter: the console's loop is paced by vsync at 60 Hz. When
    // present does not block (headless, or no render backend yet) wait out the
    // rest of the 1/60 s frame so the game sees the same frame times.
    Uint64 nextFrame = SDL_GetTicksNS();
    app->SetPump([&nextFrame] {
        if (!platform::PumpEvents()) return false;
        constexpr Uint64 kFrameNS = 1'000'000'000ull / 60;
        const Uint64 now = SDL_GetTicksNS();
        if (now < nextFrame) SDL_DelayPrecise(nextFrame - now);
        nextFrame = (now > nextFrame + kFrameNS ? now : nextFrame) + kFrameNS;
        return true;
    });
    const int result = app->Run({}, frames);
    app.reset();
    app::CGameGlobals::Uninstall();

    platform::Shutdown();
    return result;
}
