#include "platform/Platform.h"

#include <SDL3/SDL.h>
#ifdef SDL_PLATFORM_EMSCRIPTEN
#include <emscripten.h>
#endif

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace platform {
namespace {
SDL_Window* g_window = nullptr;
SDL_GLContext g_glContext = nullptr;
Uint64 g_startTicks = 0;
bool g_gamepadLost = false;

// A window must fit the desktop with its frame, or its edges can't be reached.
void FitWindowToDesktop() {
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver || !std::strcmp(driver, "dummy") || !std::strcmp(driver, "offscreen")) return;
    SDL_Rect desktop;
    int w = 0, h = 0, top = 0, left = 0, bottom = 0, right = 0;
    if (!SDL_GetDisplayUsableBounds(SDL_GetDisplayForWindow(g_window), &desktop) || !SDL_GetWindowSize(g_window, &w, &h))
        return;
    SDL_GetWindowBordersSize(g_window, &top, &left, &bottom, &right);
    const int maxW = desktop.w - left - right, maxH = desktop.h - top - bottom;
    if (maxW <= 0 || maxH <= 0 || (w <= maxW && h <= maxH)) return;
    FitSize(maxW, maxH, &w, &h);
    SDL_Log("The window is %dx%d, the largest that fits this desktop", w, h);
    SDL_SetWindowSize(g_window, w, h);
    // The position is that of the picture; its frame goes around it.
    SDL_SetWindowPosition(g_window, desktop.x + left + (maxW - w) / 2, desktop.y + top + (maxH - h) / 2);
}

void EnterFullScreen(const Config& config) {
    SDL_DisplayMode mode;
    const SDL_DisplayMode* use = nullptr;  // null: the desktop's own
    if (config.mode == DisplayMode::FullScreen) {
        if (SDL_GetClosestFullscreenDisplayMode(SDL_GetDisplayForWindow(g_window), config.width, config.height, 0.0f,
                                                false, &mode) &&
            mode.w == config.width && mode.h == config.height)
            use = &mode;
        else
            SDL_Log("This display has no %dx%d mode; using the desktop's", config.width, config.height);
    }
    if (!SDL_SetWindowFullscreenMode(g_window, use) || !SDL_SetWindowFullscreen(g_window, true))
        SDL_Log("Full screen failed: %s", SDL_GetError());
}

void ToggleFullScreen() {
    SDL_SetWindowFullscreen(g_window, !(SDL_GetWindowFlags(g_window) & SDL_WINDOW_FULLSCREEN));
}
} // namespace

bool ParseDisplayMode(std::string_view text, DisplayMode* mode) {
    if (text == "windowed") *mode = DisplayMode::Windowed;
    else if (text == "borderless") *mode = DisplayMode::Borderless;
    else if (text == "fullscreen") *mode = DisplayMode::FullScreen;
    else return false;
    return true;
}

bool ParseResolution(std::string_view text, int* width, int* height) {
    int w = 0, h = 0;
    const char* end = text.data() + text.size();
    const auto a = std::from_chars(text.data(), end, w);
    if (a.ec != std::errc() || a.ptr == end || *a.ptr != 'x') return false;
    const auto b = std::from_chars(a.ptr + 1, end, h);
    if (b.ec != std::errc() || b.ptr != end) return false;
    if (w < 320 || w > 7680 || h < 180 || h > 4320) return false;
    *width = w;
    *height = h;
    return true;
}

void FitSize(int maxWidth, int maxHeight, int* width, int* height) {
    const long long w = *width, h = *height;
    if (w <= maxWidth && h <= maxHeight) return;
    if (w * maxHeight > h * maxWidth) {
        *width = maxWidth;
        *height = int(h * maxWidth / w);
    } else {
        *width = int(w * maxHeight / h);
        *height = maxHeight;
    }
}

bool Init(const Config& config) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return false;
    }
#ifdef SDL_PLATFORM_EMSCRIPTEN
    // The whole page is the window.
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_FILL_DOCUMENT;
#else
    // Hidden until it has its final place and size.
    SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#endif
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
#ifndef SDL_PLATFORM_EMSCRIPTEN
    if (config.mode == DisplayMode::Windowed) FitWindowToDesktop();
    else EnterFullScreen(config);
#endif
    SDL_ShowWindow(g_window);
    SDL_SyncWindow(g_window);
    g_startTicks = SDL_GetTicksNS();
    return true;
}

void Shutdown() {
    DestroyGLContext();
    if (g_window) SDL_DestroyWindow(g_window);
    g_window = nullptr;
    SDL_Quit();
}

bool TakeGamepadLost() { return std::exchange(g_gamepadLost, false); }

bool PumpEvents() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) return false;
#ifndef SDL_PLATFORM_EMSCRIPTEN  // there the page does it
        if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_F11 && !e.key.repeat) ToggleFullScreen();
#endif
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED) g_gamepadLost = true;
    }
    return true;
}

#ifdef SDL_PLATFORM_EMSCRIPTEN
namespace {
struct SLoop {
    std::function<bool()> step;
    std::function<void()> done;
    Uint64 next = 0;
};
SLoop g_loop;

void LoopFrame() {
    if (!g_loop.step) return;
    // Screens can be faster than the console's 60 Hz. A frame that is a little early is not one too many.
    constexpr Uint64 kFrameNS = 1'000'000'000ull / 60, kEarlyNS = 3'000'000;
    const Uint64 now = SDL_GetTicksNS();
    if (now + kEarlyNS < g_loop.next) return;
    g_loop.next = (now > g_loop.next + kFrameNS ? now : g_loop.next) + kFrameNS;
    if (g_loop.step()) return;
    emscripten_cancel_main_loop();
    g_loop.step = nullptr;
    std::exchange(g_loop.done, nullptr)();
    EM_ASM({ Module.onQuit?.(); });
}
} // namespace

// Browsers draw no frames for a page that is out of sight, and hold back its timers; not those of a worker.
extern "C" EMSCRIPTEN_KEEPALIVE void OnHiddenFrame() { LoopFrame(); }

void RunLoop(std::function<bool()> step, std::function<void()> done) {
    g_loop = {std::move(step), std::move(done)};
    emscripten_set_main_loop(LoopFrame, 0, false);
    EM_ASM({
        // Each tick is asked for when the frame before is done: a slow computer must not fall behind.
        const code = "let t; onmessage = (e) => { clearTimeout(t); if (e.data) t = setTimeout(postMessage, 14, 0); };";
        const ticker = new Worker(URL.createObjectURL(new Blob([code], { type: "text/javascript" })));
        const ask = () => ticker.postMessage(document.hidden && !!Module.runHidden);
        ticker.onmessage = () => {
            if (document.hidden) _OnHiddenFrame();
            ask();
        };
        Module.setHidden = () => {
            const run = !document.hidden || Module.runHidden;
            ask();
            const sound = Module.SDL3?.audioContext;
            if (run) sound?.resume();
            else sound?.suspend();
        };
        document.addEventListener("visibilitychange", Module.setHidden);
    });
}

void SetRunHidden(bool on) {
    static bool now = false;
    if (on == std::exchange(now, on)) return;
    EM_ASM({ Module.runHidden = $0; Module.setHidden?.(); }, on);
}

void SetInMatch(bool on) {
    static bool now = false;
    if (on == std::exchange(now, on)) return;
    EM_ASM({ Module.onMatch?.(!!$0); }, on);
}
#endif

double TimeSeconds() {
    return double(SDL_GetTicksNS() - g_startTicks) / 1e9;
}

namespace {
bool IsDirectory(const std::string& path) {
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY;
}

std::string PrefAssetsDir() {
    char* pref = SDL_GetPrefPath("Squabble", "Squabble");
    std::string root = pref ? std::string(pref) + "assets/" : "assets/";
    SDL_free(pref);
    return root;
}

#if defined(SDL_PLATFORM_ANDROID)
// The APK carries the imported data as assets plus assets_manifest.txt: one
// relative path per line and a "#stamp <id>" line. Game code uses plain
// filesystem paths, so unpack into the app's private storage when the stamp changes.
bool CopyApkAsset(const std::string& rel, const std::string& dest) {
    SDL_IOStream* in = SDL_IOFromFile(rel.c_str(), "rb");
    if (!in) return false;
    const size_t slash = dest.find_last_of('/');
    if (slash != std::string::npos) SDL_CreateDirectory(dest.substr(0, slash).c_str());
    SDL_IOStream* out = SDL_IOFromFile(dest.c_str(), "wb");
    if (!out) { SDL_CloseIO(in); return false; }
    static char buf[1 << 16];
    bool ok = true;
    for (;;) {
        const size_t n = SDL_ReadIO(in, buf, sizeof buf);
        if (n == 0) break;
        if (SDL_WriteIO(out, buf, n) != n) { ok = false; break; }
    }
    SDL_CloseIO(in);
    ok = SDL_CloseIO(out) && ok;
    return ok;
}

void EnsureApkAssets(const std::string& root) {
    size_t manifestSize = 0;
    char* data = static_cast<char*>(SDL_LoadFile("assets_manifest.txt", &manifestSize));
    if (!data) return;  // APK without bundled data
    std::string manifest(data, manifestSize);
    SDL_free(data);

    std::string stamp;
    std::vector<std::string> files;
    size_t pos = 0;
    while (pos < manifest.size()) {
        size_t end = manifest.find('\n', pos);
        if (end == std::string::npos) end = manifest.size();
        std::string line = manifest.substr(pos, end - pos);
        pos = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty()) continue;
        if (line.rfind("#stamp ", 0) == 0) stamp = line.substr(7);
        else if (line[0] != '#') files.push_back(line);
    }
    const std::string stampPath = root + ".stamp";
    size_t oldSize = 0;
    char* old = static_cast<char*>(SDL_LoadFile(stampPath.c_str(), &oldSize));
    const bool current = old && IsDirectory(root) && std::string(old, oldSize) == stamp;
    SDL_free(old);
    if (current) return;
    SDL_Log("Unpacking %zu asset files from the APK", files.size());
    for (const std::string& rel : files) {
        if (!CopyApkAsset("assets/" + rel, root + rel)) {
            SDL_Log("Failed to unpack %s", rel.c_str());
            return;  // no stamp written: retry next launch
        }
    }
    SDL_SaveFile(stampPath.c_str(), stamp.data(), stamp.size());
}
#endif
} // namespace

std::string AssetRoot() {
    if (const char* env = SDL_getenv("SQUABBLE_ASSETS")) return env;
    // Next to the executable (Windows zip / portable install).
    if (const char* base = SDL_GetBasePath()) {
        const std::string beside = std::string(base) + "assets/";
        if (IsDirectory(beside)) return beside;
    }
    const std::string root = PrefAssetsDir();
#if defined(SDL_PLATFORM_ANDROID)
    static bool unpacked = false;
    if (!unpacked) { unpacked = true; EnsureApkAssets(root); }
#endif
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

void SetTextInput(bool on) {
    if (!g_window || SDL_TextInputActive(g_window) == on) return;
    if (on) SDL_StartTextInput(g_window);
    else SDL_StopTextInput(g_window);
}

#ifdef SDL_PLATFORM_EMSCRIPTEN
void CopyText(const std::string& text) {
    EM_ASM({ navigator.clipboard?.writeText(UTF8ToString($0)).catch((e) => console.warn(e)); }, text.c_str());
}

namespace {
std::optional<std::string> g_pasted;
}

extern "C" EMSCRIPTEN_KEEPALIVE void OnPasted(char* text) {
    g_pasted = text;
    std::free(text);
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_V;
    e.key.key = SDLK_V;
    e.key.mod = SDL_KMOD_LCTRL;
    e.key.down = true;
    SDL_PushEvent(&e);
}

EM_JS_DEPS(paste, "$stringToNewUTF8");

std::optional<std::string> PasteText() {
    if (g_pasted) return std::exchange(g_pasted, std::nullopt);
    EM_ASM({
        const give = (text) => _OnPasted(stringToNewUTF8(text));
        // Refused, or not there: as if the clipboard were empty.
        if (navigator.clipboard?.readText) navigator.clipboard.readText().then(give, () => give(""));
        else setTimeout(give, 0, "");
    });
    return std::nullopt;
}
#else
void CopyText(const std::string& text) { SDL_SetClipboardText(text.c_str()); }

std::optional<std::string> PasteText() {
    char* text = SDL_GetClipboardText();
    std::string result = text ? text : "";
    SDL_free(text);
    return result;
}
#endif

void SetCursorVisible(bool visible) {
    if (visible) SDL_ShowCursor();
    else SDL_HideCursor();
}

void DrawableSize(int* width, int* height) {
    int w = 0, h = 0;
    if (g_window) SDL_GetWindowSizeInPixels(g_window, &w, &h);
    if (width) *width = w;
    if (height) *height = h;
}

int SafeInset() {
    int width = 0;
    DrawableSize(&width, nullptr);
#ifdef SDL_PLATFORM_EMSCRIPTEN
    // The page knows it (a part of its width); SDL does not.
    return static_cast<int>(EM_ASM_DOUBLE({ return Module["safeInset"] || 0; }) * width);
#else
    SDL_Rect safe{};
    int points = 0;
    if (!g_window || !SDL_GetWindowSafeArea(g_window, &safe) || !SDL_GetWindowSize(g_window, &points, nullptr) || points <= 0)
        return 0;
    return std::max({safe.x, points - safe.x - safe.w, 0}) * width / points;
#endif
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
