#pragma once
// Replacement for the XACT 3 runtime (IXACT3Engine / IXACT3SoundBank /
// IXACT3Cue) that Quarrel's XBJam::CAudioManager and CSoundBank drive. It
// interprets the converted cue tables on top of audio::Mixer: cue and category
// volumes, RPC curves over cue variables, track and effect variations, loop
// counts, instance limits, fades, pause and stop. Only what XACT does for
// non-3D cues is modelled; 3D positioning and DSP effects are not used by Quarrel.
//
// Like XACT, the engine runs from DoWork() on the game thread.
#include "audio/Mixer.h"
#include "audio/XactData.h"

#include <cstdint>
#include <list>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace audio::xact {

// XACT_CUESTATE_* values, so callers can compare like the original did.
enum CueState : uint32_t {
    kCueCreated = 0x01,
    kCuePreparing = 0x02,
    kCuePrepared = 0x04,
    kCuePlaying = 0x08,
    kCueStopping = 0x10,
    kCueStopped = 0x20,
    kCuePaused = 0x40,
};
// XACT_FLAG_STOP_*.
constexpr uint32_t kStopRelease = 0x0;
constexpr uint32_t kStopImmediate = 0x1;
constexpr uint16_t kInvalidVariable = 0xffff; // XACTVARIABLEINDEX_INVALID
constexpr uint16_t kInvalidCue = 0xffff;      // XACTINDEX_INVALID

class Engine;
class SoundBank;

class Cue {
public:
    // IXACT3Cue
    void Stop(uint32_t flags);
    uint32_t GetState() const;
    uint16_t GetVariableIndex(std::string_view name) const;
    void SetVariable(uint16_t index, float value);
    float GetVariable(uint16_t index) const;
    void Pause(bool paused);

    const CueData& Data() const { return *data_; }
    int CueIndex() const { return cueIndex_; }
    ~Cue();

private:
    friend class Engine;
    friend class SoundBank;
    struct PendingEvent {
        const Event* event;
        double time; // seconds from cue start
        bool fired = false;
    };
    struct WaveVoice {
        Mixer::VoiceId id = Mixer::kInvalidVoice;
        const Event* event = nullptr;
        int loopsLeft = 0;          // for new-wave-on-loop: waves still to queue (-1 = forever)
        float variationPitch = 0, variationVolumeDb = 0;
    };
    struct TrackState {
        const Track* track = nullptr;
        std::vector<PendingEvent> events;
        std::vector<WaveVoice> voices;
        float eventVolumeDb = 0, eventPitch = 0;
        int lastWave = -1;
    };

    Cue(Engine& engine, SoundBank& bank, int cueIndex);
    bool Start();                 // picks the sound and schedules its events
    void Update(double dt);
    void Refresh();               // pushes gain/pitch to the voices
    void FireEvent(TrackState& t, const Event& e);
    void StartWave(TrackState& t, const Event& e);
    WaveHandle PickWave(const Event& e, int& lastIndex);
    float VolumeDb(const TrackState& t, const WaveVoice& v) const;
    float PitchCents(const TrackState& t, const WaveVoice& v) const;
    void StopVoices(float fadeSeconds);
    bool Finished() const;
    bool EffectivelyPaused() const;
    float RpcValue(const std::vector<uint32_t>& codes, RpcParameter parameter) const;
    float VariableValue(int index) const;

    Engine& engine_;
    SoundBank& bank_;
    std::shared_ptr<const SoundBankData> bankData_;
    const CueData* data_;
    int cueIndex_;
    const Sound* sound_ = nullptr;
    std::unique_ptr<Sound> ownSound_;        // variation entries that name a wave directly
    uint32_t state_ = kCuePrepared;
    bool paused_ = false;
    double time_ = 0;
    double fadeInTime_ = 0, fadeIn_ = 0;     // seconds
    double fadeOutTime_ = 0, fadeOut_ = 0;   // when stopping with a fade
    std::vector<float> variables_;           // cue-instance copies of the globals
    std::vector<TrackState> tracks_;
    uint64_t serial_ = 0;                    // play order, for replace-oldest
    bool appliedPause_ = false;
};

class SoundBank {
public:
    // IXACT3SoundBank
    uint16_t GetCueIndex(std::string_view name) const;
    std::shared_ptr<Cue> Play(uint16_t cueIndex);
    void Stop(uint16_t cueIndex, uint32_t flags);

    const SoundBankData& Data() const { return *data_; }
    std::shared_ptr<const SoundBankData> DataPtr() const { return data_; }

private:
    friend class Engine;
    friend class Cue;
    SoundBank(Engine& engine, std::shared_ptr<const SoundBankData> data)
        : engine_(engine), data_(std::move(data)), variationState_(data_->variations.size(), -1) {}
    Engine& engine_;
    std::shared_ptr<const SoundBankData> data_;
    std::vector<int> variationState_; // last entry picked, per variation table
};

class Engine {
public:
    Engine(Mixer& mixer, GlobalSettings settings, uint32_t randomSeed = 0x5eed);
    ~Engine();

    // IXACT3Engine
    void DoWork(double dtSeconds);
    std::shared_ptr<SoundBank> CreateSoundBank(std::shared_ptr<const SoundBankData> data);
    void AddWaveBank(std::shared_ptr<WaveBankData> bank);
    bool HasWaveBank(std::string_view name) const;
    uint16_t GetCategory(std::string_view name) const;
    void SetVolume(uint16_t category, float linear);
    // KEEP(volume): the player's own volume for the sounds of just this category. The game's
    // effects are in "Global" itself, the parent of "Music", so SetVolume can't tell them apart.
    void SetPlayerVolume(uint16_t category, float linear);
    void Pause(uint16_t category, bool paused);
    void Stop(uint16_t category, uint32_t flags);
    uint16_t GetGlobalVariableIndex(std::string_view name) const;
    void SetGlobalVariable(uint16_t index, float value);
    float GetGlobalVariable(uint16_t index) const;

    Mixer& GetMixer() { return mixer_; }
    const GlobalSettings& Settings() const { return settings_; }
    size_t LiveCues() const { return cues_.size(); }

private:
    friend class Cue;
    friend class SoundBank;
    WaveHandle FindWave(const SoundBankData& bank, const WaveRef& ref) const;
    float CategoryVolumeDb(int category) const;
    float CategoryGain(int category) const;
    bool CategoryPaused(int category) const;
    bool ApplyInstanceLimit(Cue& cue);
    float Random01();

    Mixer& mixer_;
    GlobalSettings settings_;
    std::vector<float> globals_;
    std::vector<float> categoryGain_;
    std::vector<float> playerGain_;
    std::vector<bool> categoryPaused_;
    std::unordered_map<std::string, std::shared_ptr<WaveBankData>> waveBanks_;
    std::list<std::shared_ptr<Cue>> cues_; // live cues (playing or stopping)
    std::mt19937 rng_;
    uint64_t serial_ = 0;
};

} // namespace audio::xact
