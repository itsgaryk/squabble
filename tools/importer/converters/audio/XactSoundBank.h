#pragma once
// XACT 3 sound bank (.xsb) reader: cues, sounds, tracks, events and variation
// tables. Layout cross-checked against FAudio's FACT (zlib) and the game's banks.
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace squabble::import::xact {

enum class EventType : uint8_t {
    Stop = 0,
    PlayWave = 1,
    PlayWaveTrackVariation = 3,
    PlayWaveEffectVariation = 4,
    PlayWaveTrackEffectVariation = 6,
    Pitch = 7,
    Volume = 8,
    Marker = 9,
    PitchRepeating = 16,
    VolumeRepeating = 17,
    MarkerRepeating = 18,
};

// How a cue or play-wave event picks among its entries.
enum class VariationType : uint8_t {
    Ordered = 0, OrderedFromRandom = 1, Random = 2, RandomNoRepeats = 3, Shuffle = 4,
};
const char* ToString(VariationType t);

struct WaveRef {
    uint16_t waveBank = 0; // index into SoundBank::waveBankNames
    uint16_t waveIndex = 0;
    uint8_t weightMin = 0;
    uint8_t weightMax = 255;
};

struct Event {
    // Effect variation flags (XACT 3.x, as FAudio names them).
    static constexpr uint16_t kVarVolumeAdd = 0x0001;
    static constexpr uint16_t kVarPitchAdd = 0x0004;
    static constexpr uint16_t kVarPitchNewOnLoop = 0x0100;
    static constexpr uint16_t kVarVolumeNewOnLoop = 0x0200;
    static constexpr uint16_t kVarPitch = 0x1000;
    static constexpr uint16_t kVarVolume = 0x2000;
    // Stop event flags.
    static constexpr uint8_t kStopImmediate = 0x01;
    static constexpr uint8_t kStopCue = 0x02;

    EventType type = EventType::PlayWave;
    uint16_t timestampMs = 0;
    uint16_t randomOffsetMs = 0;
    uint8_t flags = 0;

    // Play-wave events.
    uint8_t loopCount = 0;     // 255 = infinite
    uint16_t position = 0;     // 3D position/angle, unused by Quarrel
    uint16_t angle = 0;
    std::vector<WaveRef> waves;
    VariationType variationType = VariationType::Ordered;
    bool newWaveOnLoop = false;
    bool hasEffectVariation = false;
    int16_t minPitch = 0, maxPitch = 0;          // cents
    float minVolumeDb = 0, maxVolumeDb = 0;
    float minFrequency = 0, maxFrequency = 0, minQ = 0, maxQ = 0;
    uint16_t variationFlags = 0;

    // Pitch / volume events.
    uint8_t valueSettings = 0;  // bit0: ramp
    float rampInitialValue = 0, rampInitialSlope = 0, rampSlopeDelta = 0;
    uint16_t rampDurationMs = 0;
    uint8_t equationFlags = 0;  // 0x01 add, 0x04 value, 0x08 random
    float value1 = 0, value2 = 0;
    uint16_t repeats = 0, frequencyMs = 0;

    // Marker events.
    uint32_t marker = 0;
};

struct Track {
    float volumeDb = 0;
    uint8_t filterType = 0xff; // 0xff = none
    uint8_t filterQ = 0;
    uint16_t filterFrequency = 0;
    std::vector<uint32_t> rpcCodes;
    std::vector<Event> events;
};

struct Sound {
    static constexpr uint8_t kFlagComplex = 0x01;
    static constexpr uint8_t kFlagRpc = 0x02;
    static constexpr uint8_t kFlagTrackRpc = 0x04;
    static constexpr uint8_t kFlagDsp = 0x10;

    uint32_t offset = 0;       // file offset, how cues and variations refer to it
    uint8_t flags = 0;
    uint16_t category = 0;
    float volumeDb = 0;
    int16_t pitchCents = 0;
    uint8_t priority = 0;
    std::vector<uint32_t> rpcCodes; // offsets into the global settings RPC table
    std::vector<uint32_t> dspCodes;
    std::vector<Track> tracks;
};

struct VariationEntry {
    std::optional<WaveRef> wave;   // wave / compact-wave tables
    int32_t sound = -1;            // index into SoundBank::sounds (sound / interactive tables)
    uint8_t weightMin = 0, weightMax = 255;
    float variableMin = 0, variableMax = 0; // interactive tables
    uint32_t linger = 0;
};

struct VariationTable {
    enum class Kind : uint8_t { Wave = 0, Sound = 1, Interactive = 3, CompactWave = 4 };
    Kind kind = Kind::Wave;
    VariationType type = VariationType::Ordered;
    int16_t variable = -1;          // interactive: global/cue variable index
    std::vector<VariationEntry> entries;
};

struct Cue {
    static constexpr uint8_t kFlagSingleSound = 0x04;
    std::string name;
    uint8_t flags = 0;
    int32_t sound = -1;             // index into sounds when single sound
    int32_t variation = -1;         // index into variations otherwise
    uint8_t instanceLimit = 255;    // 255 = unlimited
    uint16_t fadeInMs = 0, fadeOutMs = 0;
    uint8_t maxInstanceBehavior = 0; // 0 fail, 1 queue, 2 replace oldest, 3 quietest, 4 lowest priority
    bool complex = false;
};

struct SoundBank {
    bool bigEndian = true;
    uint16_t contentVersion = 0;
    uint16_t toolVersion = 0;
    uint8_t platform = 0;  // 1 = Windows, 3 = Xbox 360
    std::string name;
    std::vector<std::string> waveBankNames;
    std::vector<Sound> sounds;
    std::vector<VariationTable> variations;
    std::vector<Cue> cues; // simple cues first, then complex ones (XACT cue index order)
};

SoundBank ParseSoundBank(std::span<const uint8_t> file);

} // namespace squabble::import::xact
