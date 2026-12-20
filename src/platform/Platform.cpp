#include "platform/Platform.h"

#include <SDL3/SDL.h>

namespace platform {
namespace {
SDL_Window* g_window = nullptr;
Uint64 g_startTicks = 0;
} // namespace

bool Init(const Config& config) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }
    g_window = SDL_CreateWindow(config.title.c_str(), config.width, config.height,
                                SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!g_window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }
    g_startTicks = SDL_GetTicksNS();
    return true;
}

void Shutdown() {
    if (g_window) SDL_DestroyWindow(g_window);
    g_window = nullptr;
    SDL_Quit();
}

bool PumpEvents() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) return false;
    }
    return true;
}

double TimeSeconds() {
    return double(SDL_GetTicksNS() - g_startTicks) / 1e9;
}

std::string AssetRoot() {
    if (const char* env = SDL_getenv("SQUABBLE_ASSETS")) return env;
    char* pref = SDL_GetPrefPath("Squabble", "Squabble");
    std::string root = pref ? std::string(pref) + "assets/" : "assets/";
    SDL_free(pref);
    return root;
}

} // namespace platform

namespace platform {
std::string PrefPath() {
    if (const char* env = SDL_getenv("SQUABBLE_PREF_PATH")) return env;
    char* pref = SDL_GetPrefPath("Squabble", "Squabble");
    std::string path = pref ? pref : "";
    SDL_free(pref);
    return path;
}
} // namespace platform
