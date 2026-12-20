#include "platform/Platform.h"

#include <SDL3/SDL.h>

namespace platform {
namespace {
SDL_Window* g_window = nullptr;
SDL_GLContext g_glContext = nullptr;
Uint64 g_startTicks = 0;
} // namespace

bool Init(const Config& config) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (config.openGL) flags |= SDL_WINDOW_OPENGL;
    g_window = SDL_CreateWindow(config.title.c_str(), config.width, config.height, flags);
    if (!g_window && config.openGL) {
        // Video drivers without GL (e.g. "dummy" for headless runs): carry on
        // without it; CreateGLContext then fails and rendering is skipped.
        SDL_Log("SDL_CreateWindow with OpenGL failed (%s); retrying without OpenGL", SDL_GetError());
        g_window = SDL_CreateWindow(config.title.c_str(), config.width, config.height, flags & ~SDL_WINDOW_OPENGL);
    }
    if (!g_window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        return false;
    }
    g_startTicks = SDL_GetTicksNS();
    return true;
}

void Shutdown() {
    DestroyGLContext();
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

namespace {
bool TryCreateGLContext(int profile, int major, int minor) {
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, profile);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    g_glContext = SDL_GL_CreateContext(g_window);
    return g_glContext != nullptr;
}
} // namespace

bool CreateGLContext(GLContextInfo* info) {
    if (!g_window) return false;
    if (g_glContext) DestroyGLContext();
    bool es = true;
#if defined(SDL_PLATFORM_ANDROID) || defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_EMSCRIPTEN)
    bool ok = TryCreateGLContext(SDL_GL_CONTEXT_PROFILE_ES, 3, 0);
#else
    // SQUABBLE_GLES=1 forces an OpenGL ES 3.0 context on desktop (tests the mobile/web path).
    const char* forceEs = SDL_getenv("SQUABBLE_GLES");
    bool ok = false;
    if (!forceEs || forceEs[0] != '1') ok = TryCreateGLContext(SDL_GL_CONTEXT_PROFILE_CORE, 3, 3);
    es = !ok;
    if (!ok) ok = TryCreateGLContext(SDL_GL_CONTEXT_PROFILE_ES, 3, 0);
#endif
    if (!ok) {
        SDL_Log("SDL_GL_CreateContext failed: %s", SDL_GetError());
        return false;
    }
    SDL_GL_MakeCurrent(g_window, g_glContext);
    SDL_GL_SetSwapInterval(1);
    if (info) {
        info->es = es;
        SDL_GL_GetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, &info->major);
        SDL_GL_GetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, &info->minor);
    }
    return true;
}

void DestroyGLContext() {
    if (g_glContext) SDL_GL_DestroyContext(g_glContext);
    g_glContext = nullptr;
}

void* GLGetProcAddress(const char* name) {
    return reinterpret_cast<void*>(SDL_GL_GetProcAddress(name));
}

void GLSwapWindow() {
    if (g_window) SDL_GL_SwapWindow(g_window);
}

void DrawableSize(int* width, int* height) {
    int w = 0, h = 0;
    if (g_window) SDL_GetWindowSizeInPixels(g_window, &w, &h);
    if (width) *width = w;
    if (height) *height = h;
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
