#pragma once
// Platform layer: the only code that talks to the OS. It replaces the Xbox 360
// kernel/XAM/Direct3D/XAudio2 services the original XBJam engine used.
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace platform {

// How the game takes the screen. Borderless covers it at the desktop's own
// resolution; FullScreen switches the display to the chosen one.
enum class DisplayMode { Windowed, Borderless, FullScreen };
// "windowed", "borderless" or "fullscreen".
bool ParseDisplayMode(std::string_view text, DisplayMode* mode);
// "1920x1080", from 320x180 to 7680x4320.
bool ParseResolution(std::string_view text, int* width, int* height);
// The largest size of the same shape as width x height that fits maxWidth x maxHeight.
void FitSize(int maxWidth, int maxHeight, int* width, int* height);

struct Config {
    std::string title = "Squabble";
    int width = 1280;   // original renders 1280x720
    int height = 720;
    DisplayMode mode = DisplayMode::Windowed;
    bool openGL = true; // create the window for an OpenGL (ES) context (render backend)
};

bool Init(const Config& config);
void Shutdown();

// Pumps OS events. Returns false when the user asked to quit.
bool PumpEvents();
// True once after a gamepad was unplugged or lost its connection.
bool TakeGamepadLost();

// Puts text on the clipboard.
void CopyText(const std::string& text);
// The text on the clipboard, or "". Nothing when it is not here yet: a browser asks the player first. Another
// Ctrl+V arrives when it is.
std::optional<std::string> PasteText();

// The browser's loop: calls `step` for every frame, at most 60 times a second, until it returns false, and then
// `done`. Returns at once. In other places the program has its own loop.
void RunLoop(std::function<bool()> step, std::function<void()> done);
// Whether the loop goes on while the page is out of sight (otherwise it stands still, and the sound with it).
void SetRunHidden(bool on);
// Tells the page whether a match is on, so that it can wait with what would interrupt one.
void SetInMatch(bool on);

// Seconds since Init, monotonic.
double TimeSeconds();

// Directory holding imported game assets (see tools/importer).
std::string AssetRoot();

// ---- OpenGL context (used by the GLES3 render backend) --------------------
// Creates a GL context on the main window: OpenGL ES 3.0 on mobile/web,
// a 3.3 core context on desktop (falls back to ES 3.0 where only GLES exists).
// Returns false if no window exists or no context could be made.
struct GLContextInfo {
    bool es = false;    // true when the context is OpenGL ES / WebGL
    int major = 0;
    int minor = 0;
};
bool CreateGLContext(GLContextInfo* info = nullptr);
void DestroyGLContext();
void* GLGetProcAddress(const char* name);
void GLSwapWindow();
// Size of the window's drawable in pixels (may differ from window size on HiDPI).
void DrawableSize(int* width, int* height);
// How much of that width a phone's camera or round corners take on either side, the larger of the two.
int SafeInset();
// Shows or hides the OS mouse cursor (desktop; the pad hides it).
void SetCursorVisible(bool visible);
// Whether key presses also arrive as text (SDL_EVENT_TEXT_INPUT).
void SetTextInput(bool on);

} // namespace platform

namespace platform {
// Per-user writable folder (save data, settings), with a trailing separator.
// SQUABBLE_PREF_PATH overrides it (tests).
std::string PrefPath();
} // namespace platform
