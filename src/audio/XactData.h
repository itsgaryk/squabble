#pragma once
// Runtime form of the XACT data the importer converts (DECOMP-19):
// Audio/quarrel.xgs.json, Audio/<Bank>.xsb.json and Audio/<Bank>.xwb.json.
#include "audio/WaveData.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace audio::xact {

enum class InstanceBehavior : uint8_t { Fail, Queue, ReplaceOldest, ReplaceQuietest, ReplaceLowestPriority };
enum class VariationType : uint8_t { Ordered, OrderedFromRandom, Random, RandomNoRepeats, Shuffle };
enum class RpcParameter : uint8_t { Volume, Pitch, ReverbSend, FilterFrequency, FilterQ, Other };
enum class RpcCurve : uint8_t { Linear, Fast, Slow, SinCos };

struct Category {
    std::string name;
    int parent = -1;
    float volumeDb = 0;
    uint8_t instanceLimit = 255;
    InstanceBehavior behavior = InstanceBehavior::Fail;
    uint16_t fadeInMs = 0, fadeOutMs = 0;
};

struct Variable {
    std::string name;
    bool cueInstance = false;
    bool readOnly = false;
    float initial = 0, min = 0, max = 0;
};

struct RpcPoint {
    float x = 0, y = 0;
    RpcCurve curve = RpcCurve::Linear;
};

struct Rpc {
    uint32_t code = 0;
    int variable = 0;
    RpcParameter parameter = RpcParameter::Volume;
    std::vector<RpcPoint> points;
    float Evaluate(float x) const; // same curve shapes as XACT (FAudio)
};

struct GlobalSettings {
    std::vector<Category> categories;
    std::vector<Variable> variables;
    std::vector<Rpc> rpcs;
    const Rpc* FindRpc(uint32_t code) const;
    int FindVariable(std::string_view name) const;
    int FindCategory(std::string_view name) const;
};

struct WaveRef {
    int bank = 0;   // index into SoundBankData::waveBanks
    int index = 0;
    int weight = 255;
};

enum class EventType : uint8_t { Stop, PlayWave, Pitch, Volume, Marker, PitchRepeating, VolumeRepeating, MarkerRepeating };

struct Event {
    EventType type = EventType::PlayWave;
    uint32_t timestampMs = 0;
    uint32_t randomOffsetMs = 0;
    // play_wave
    int loopCount = 0;
    std::vector<WaveRef> waves;
    VariationType variation = VariationType::Ordered;
    bool trackVariation = false;
    bool newWaveOnLoop = false;
    std::optional<std::pair<float, float>> pitchCents;  // effect variation ranges
    std::optional<std::pair<float, float>> volumeDb;
    bool pitchAdd = false, volumeAdd = false;
    // stop
    bool stopImmediate = false, stopCue = false;
    // pitch / volume equation
    bool equationAdd = false, equationRandom = false;
    float value1 = 0, value2 = 0;
    bool ramp = false;
    float rampInitial = 0;
};

struct Track {
    float volumeDb = 0;
    std::vector<uint32_t> rpcs;
    std::vector<Event> events;
};

struct Sound {
    int category = 0;
    float volumeDb = 0;
    float pitchCents = 0;
    int priority = 0;
    std::vector<uint32_t> rpcs;
    std::vector<Track> tracks;
};

struct VariationEntry {
    std::optional<WaveRef> wave;
    int sound = -1;
    int weightMin = 0, weightMax = 255;
    float variableMin = 0, variableMax = 0;
};

struct Variation {
    VariationType type = VariationType::Ordered;
    int variable = -1; // interactive tables
    std::vector<VariationEntry> entries;
};

struct CueData {
    std::string name;
    int sound = -1;
    int variation = -1;
    uint8_t instanceLimit = 255;
    InstanceBehavior behavior = InstanceBehavior::Fail;
    uint16_t fadeInMs = 0, fadeOutMs = 0;
};

struct SoundBankData {
    std::string name;
    std::vector<std::string> waveBanks;
    std::vector<CueData> cues;
    std::vector<Sound> sounds;
    std::vector<Variation> variations;
    std::unordered_map<std::string, int> cueIndex;
};

struct WaveBankData {
    std::string name;
    std::vector<WaveHandle> waves; // null where a file is missing or not read yet
    // When set, reads wave i the first time it is played (it is then kept in
    // `waves`). Called on the thread that runs Engine::DoWork.
    std::function<WaveHandle(size_t)> load;

    // Wave i, reading it if need be. Null if there is no such wave or its file
    // is missing; a failed read is not tried again.
    WaveHandle RetWave(size_t i);

private:
    std::vector<bool> tried_;
};

// Parsers for the importer's JSON. Return nullopt/null and set *error on failure.
std::optional<GlobalSettings> ParseGlobalSettings(std::string_view json, std::string* error);
std::shared_ptr<SoundBankData> ParseSoundBank(std::string_view json, std::string* error);
// Wave files are read through `readFile` (path relative to the wave bank JSON's folder).
struct WaveBankFile {
    std::string name;
    std::vector<std::string> files;   // per wave, relative path
    std::vector<std::string> names;
};
std::optional<WaveBankFile> ParseWaveBank(std::string_view json, std::string* error);

} // namespace audio::xact
