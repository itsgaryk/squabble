// Entry point. Owns the main loop; game code lives in engine/ and game/.
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "platform/Platform.h"

int main(int, char**) {
    if (!platform::Init({})) return 1;
    while (platform::PumpEvents()) {
        // TODO(DECOMP): XBJam main loop: update, render, present.
        SDL_Delay(16);
    }
    platform::Shutdown();
    return 0;
}
