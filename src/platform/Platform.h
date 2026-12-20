#pragma once
// Platform layer: the only code that talks to the OS. It replaces the Xbox 360
// kernel/XAM/Direct3D/XAudio2 services the original XBJam engine used.
#include <cstdint>
#include <string>

namespace platform {

struct Config {
    std::string title = "Squabble";
    int width = 1280;   // original renders 1280x720
    int height = 720;
};

bool Init(const Config& config);
void Shutdown();

// Pumps OS events. Returns false when the user asked to quit.
bool PumpEvents();

// Seconds since Init, monotonic.
double TimeSeconds();

// Directory holding imported game assets (see tools/importer).
std::string AssetRoot();

} // namespace platform

namespace platform {
// Per-user writable folder (save data, settings), with a trailing separator.
// SQUABBLE_PREF_PATH overrides it (tests).
std::string PrefPath();
} // namespace platform
