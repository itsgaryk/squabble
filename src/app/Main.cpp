// Entry point: the equivalent of the XEX's main (0x82134188), which starts the
// performance counter and runs the global AppClass. The main loop itself is
// AppClass::Run (src/engine/App.cpp).
//
// Options:
//   --headless     use SDL's dummy video/audio drivers (CI, tests, servers)
//   --frames N     quit after N frames
// SQUABBLE_HEADLESS=1 is the same as --headless.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <cstdlib>
#include <cstring>

#include "audio/AudioManager.h"
#include "engine/App.h"
#include "engine/Debug.h"
#include "platform/Platform.h"

int main(int argc, char** argv) {
    bool headless = SDL_getenv("SQUABBLE_HEADLESS") != nullptr;
    long frames = 0;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--headless") == 0) headless = true;
        else if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) frames = std::strtol(argv[++i], nullptr, 10);
    }
    if (headless) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    }

    if (!platform::Init({})) return 1;

    XBJam::InstallAudioManager(); // DECOMP-23: XACT replacement on SDL3 audio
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

    platform::Shutdown();
    return result;
}
