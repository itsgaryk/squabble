#pragma once
// Decoded or compressed audio for one wave bank entry, as the importer wrote it
// (Ogg Vorbis or 16-bit WAV). Ogg stays compressed in memory and every voice
// decodes it as it plays; WAV is held as PCM.
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct stb_vorbis;

namespace audio {

struct WaveData {
    std::string name;
    int channels = 0;
    int sampleRate = 0;
    uint64_t frames = 0;
    std::vector<int16_t> pcm;   // interleaved, when loaded from WAV or synthesised
    std::vector<uint8_t> ogg;   // whole Ogg Vorbis file, when compressed

    // Builds a wave from interleaved 16-bit samples (tests, generated sounds).
    static std::shared_ptr<WaveData> FromPcm(std::vector<int16_t> samples, int channels, int sampleRate, std::string name = {});
    // Parses a RIFF WAVE (16-bit PCM) or Ogg Vorbis file. Returns null on error.
    static std::shared_ptr<WaveData> FromFile(std::vector<uint8_t> bytes, std::string name, std::string* error);
};
using WaveHandle = std::shared_ptr<const WaveData>;

// Sequential reader used by one voice. Produces float frames in the wave's own
// channel count.
class WaveReader {
public:
    explicit WaveReader(WaveHandle wave);
    ~WaveReader();
    WaveReader(const WaveReader&) = delete;
    WaveReader& operator=(const WaveReader&) = delete;

    // Reads up to `frames` frames into `out` (frames * channels floats).
    // Returns the number of frames read; 0 at the end.
    int Read(float* out, int frames);
    void Rewind();
    const WaveData& Wave() const { return *wave_; }

private:
    WaveHandle wave_;
    uint64_t pos_ = 0;
    ::stb_vorbis* vorbis_ = nullptr;
};

} // namespace audio
