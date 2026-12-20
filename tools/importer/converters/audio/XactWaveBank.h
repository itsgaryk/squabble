#pragma once
// XACT 3 wave bank (.xwb) reader. Quarrel's banks are tool version 46,
// header version 44, big-endian ("DNBW"), every entry XMA.
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace squabble::import::xact {

enum class WaveCodec : uint8_t { Pcm = 0, Xma = 1, Adpcm = 2, Wma = 3 };

struct WaveFormat {
    WaveCodec codec = WaveCodec::Pcm;
    uint32_t channels = 0;
    uint32_t sampleRate = 0;   // as stored; XAudio2 plays the voice at this rate
    uint32_t blockAlign = 0;   // raw 8-bit field (meaning depends on codec)
    uint32_t bitsPerSample = 0; // PCM only: 8 or 16
    static WaveFormat FromMini(uint32_t mini);
};

struct WaveEntry {
    std::string name;          // empty when the bank has no name table
    uint32_t flags = 0;        // low 4 bits of dwFlagsAndDuration
    uint32_t durationSamples = 0;
    WaveFormat format;
    uint32_t playOffset = 0;   // relative to the wave data segment
    uint32_t playLength = 0;
    uint32_t loopStart = 0;    // samples (0/0 = no loop region)
    uint32_t loopLength = 0;
};

struct WaveBank {
    static constexpr uint32_t kFlagStreaming = 0x00000001;
    static constexpr uint32_t kFlagEntryNames = 0x00010000;
    static constexpr uint32_t kFlagCompact = 0x00020000;
    static constexpr uint32_t kFlagSyncDisabled = 0x00040000;
    static constexpr uint32_t kFlagSeekTables = 0x00080000;

    bool bigEndian = true;
    uint32_t version = 0;
    uint32_t headerVersion = 0;
    uint32_t flags = 0;
    std::string name;
    uint32_t alignment = 0;
    std::vector<WaveEntry> entries;
    std::span<const uint8_t> waveData; // view into the caller's buffer

    std::span<const uint8_t> EntryData(const WaveEntry& e) const;
};

// Parses `file`; the returned bank keeps a view into it, so `file` must outlive it.
// Throws FormatError on malformed input.
WaveBank ParseWaveBank(std::span<const uint8_t> file);

} // namespace squabble::import::xact
