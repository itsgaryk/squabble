#pragma once
// Converts the game's XACT audio (media/Audio) into open files:
//
//   Audio/quarrel.xgs.json           categories, variables, RPC curves
//   Audio/<Bank>.xsb.json            cue table: cues, sounds, tracks, events, variations
//   Audio/<Bank>.xwb.json            wave list: name, channels, rate, length, file
//   Audio/<Bank>/<index>.ogg|.wav    one decoded file per wave entry
//
// Paths mirror the game's own ("Audio/UI.xsb" -> "Audio/UI.xsb.json") so the
// runtime can resolve the strings the game code passes.
#include "WaveDecoder.h"
#include "XactGlobalSettings.h"
#include "XactSoundBank.h"
#include "XactWaveBank.h"

#include <filesystem>
#include <functional>
#include <span>
#include <string>

namespace squabble::import::audio {

struct ConvertOptions {
    DecoderOptions decoder;
    unsigned threads = 0;      // 0 = hardware concurrency
    bool skipWaves = false;    // metadata only (no ffmpeg needed)
    std::function<void(const std::string&)> log = [](const std::string&) {};
};

struct ConvertStats {
    unsigned waveBanks = 0, soundBanks = 0, waves = 0, cues = 0, failures = 0;
};

// JSON for each file kind; exposed so tests can check them without ffmpeg.
std::string GlobalSettingsToJson(const xact::GlobalSettings& gs);
std::string SoundBankToJson(const xact::SoundBank& sb);
std::string WaveBankToJson(const xact::WaveBank& wb, const std::string& extension);

// Receives each output file (path relative to the asset root, '/'-separated).
using OutputSink = std::function<bool(const std::string& relPath, std::span<const uint8_t> data)>;

// Converts one .xgs/.xsb/.xwb file. `fileName` is its name ("UI.xwb"); outputs
// go below "Audio/". `decoder` may be null to write metadata only. Wave entries
// are decoded on `threads` threads using `scratchDir` for temporary files.
// Returns false if the file could not be parsed; failed waves are counted in
// stats.failures and logged.
bool ConvertAudioFile(const std::string& fileName, std::span<const uint8_t> data, const OutputSink& sink,
                      const WaveDecoder* decoder, unsigned threads, const std::filesystem::path& scratchDir,
                      const std::function<void(const std::string&)>& log, ConvertStats& stats,
                      const std::function<bool(double)>& progress = {});

// `audioDir` is the game's media/Audio folder; `outRoot` the asset root.
// Returns false on a fatal error (missing folder, ffmpeg unusable); per-wave
// failures are counted in stats.failures.
bool ConvertXactAudio(const std::filesystem::path& audioDir, const std::filesystem::path& outRoot,
                      const ConvertOptions& options, ConvertStats* stats);

} // namespace squabble::import::audio
