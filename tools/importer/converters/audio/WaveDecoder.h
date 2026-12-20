#pragma once
// Turns one XACT wave bank entry into a playable file.
//
// PCM is converted natively. XMA (and ADPCM) are decoded by an external
// `ffmpeg` executable that the player installs themselves: the importer wraps the
// raw entry in a RIFF/XMA2 header and runs ffmpeg as a separate process. Nothing
// from FFmpeg is linked into Squabble, so its LGPL/GPL terms never reach this repo.
#include "XactWaveBank.h"

#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace squabble::import::audio {

enum class OutputFormat { Wav, Ogg };

struct DecoderOptions {
    std::string ffmpeg = "ffmpeg"; // executable name or path
    OutputFormat format = OutputFormat::Ogg;
    int vorbisQuality = 6;         // ffmpeg -q:a for libvorbis
};

class WaveDecoder {
public:
    explicit WaveDecoder(DecoderOptions options);

    // Checks that ffmpeg runs, and that it can write Vorbis when Ogg was asked
    // for (otherwise falls back to WAV). Returns false if ffmpeg is unusable.
    bool Probe(const std::filesystem::path& scratchDir, std::string* message);

    OutputFormat Format() const { return options_.format; }
    const char* Extension() const { return options_.format == OutputFormat::Ogg ? ".ogg" : ".wav"; }

    // Writes `outFile` (extension from Extension()). `scratch` is a writable
    // per-thread temp file path prefix. Exact length = entry.durationSamples.
    bool Convert(const xact::WaveEntry& entry, std::span<const uint8_t> data,
                 const std::filesystem::path& outFile, const std::filesystem::path& scratch,
                 std::string* error) const;

    // Builds the RIFF container ffmpeg understands for an XMA/ADPCM entry.
    // Exposed for tests.
    static std::vector<uint8_t> MakeRiff(const xact::WaveEntry& entry, std::span<const uint8_t> data);
    // Plain 16-bit PCM WAV (interleaved samples).
    static std::vector<uint8_t> MakePcmWav(uint32_t channels, uint32_t sampleRate, std::span<const int16_t> samples);
    // Decodes a PCM entry (8-bit unsigned or 16-bit in the bank's byte order).
    static std::vector<int16_t> DecodePcm(const xact::WaveEntry& entry, std::span<const uint8_t> data, bool bigEndian);

private:
    bool RunFfmpeg(const std::filesystem::path& in, const std::filesystem::path& out,
                   uint32_t exactSamples, std::string* error) const;
    DecoderOptions options_;
};

// Runs a program with arguments, without a shell. Returns its exit code or -1.
int RunProcess(const std::vector<std::string>& args);

} // namespace squabble::import::audio
