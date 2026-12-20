#pragma once
// Software mixer that replaces XAudio2's source and mastering voices. Voices
// play WaveData at any rate and pitch (linear-interpolation resampling) with a
// click-free gain ramp, loop a whole wave N times or forever, and can have the
// next wave queued so new-wave-on-loop variations join seamlessly.
//
// Mix() is called from the audio thread (AudioDevice) or directly by tests;
// every other method is called from the game thread. A mutex guards the voices.
#include "audio/WaveData.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace audio {

class Mixer {
public:
    using VoiceId = uint32_t;
    static constexpr VoiceId kInvalidVoice = 0;
    static constexpr int kLoopForever = 255; // XACT's XACTLOOPCOUNT_INFINITE

    explicit Mixer(int outputRate = 48000);
    ~Mixer();

    int OutputRate() const { return outputRate_; }

    // Starts `wave`. loopCount: extra plays after the first (255 = forever).
    // gain is linear; pitch is in cents (1200 = one octave up).
    VoiceId Play(WaveHandle wave, int loopCount = 0, float gain = 1.0f, float pitchCents = 0.0f, bool paused = false);
    // Wave to continue with when the current one ends (instead of looping it).
    void Queue(VoiceId voice, WaveHandle next);
    bool HasQueued(VoiceId voice) const;
    // Sets the target gain, reached linearly over rampSeconds.
    void SetGain(VoiceId voice, float gain, float rampSeconds = 0.005f);
    void SetPitch(VoiceId voice, float cents);
    void Pause(VoiceId voice, bool paused);
    // Ramps to silence over fadeSeconds (at least a few ms to avoid a click), then frees the voice.
    void Stop(VoiceId voice, float fadeSeconds = 0.0f);
    // True until the voice ended or was stopped (paused voices count as playing).
    bool IsPlaying(VoiceId voice) const;
    // How many times the voice reached the end of a wave so far.
    int LoopsCompleted(VoiceId voice) const;
    size_t ActiveVoices() const;

    void SetMasterGain(float gain);
    // Mixes `frames` stereo frames (interleaved float) into `out`, overwriting it.
    void Mix(float* out, int frames);

private:
    struct Voice;
    Voice* Find(VoiceId id) const;
    bool Advance(Voice& v); // fetch the next source frame; false at the end
    mutable std::mutex mutex_;
    std::vector<std::unique_ptr<Voice>> voices_;
    int outputRate_;
    float masterGain_ = 1.0f;
    VoiceId nextId_ = 1;
};

} // namespace audio
