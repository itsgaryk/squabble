#pragma once
// SDL3 output for audio::Mixer. Replaces the XAudio2 engine and mastering
// voice that XBJam::CAudioManager created (XAudio2Create, CreateMasteringVoice
// in the ctor at 0x82217e48). Opens the default playback device as a float
// stereo stream and pulls mixed audio from the mixer on SDL's audio thread.
#include "audio/Mixer.h"

#include <vector>

struct SDL_AudioStream;

namespace audio {

class AudioDevice {
public:
    explicit AudioDevice(Mixer& mixer);
    ~AudioDevice();
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;

    // Opens and starts the device. Returns false (and logs) when no audio
    // device is available; the game then runs silently.
    bool Open();
    void Close();
    bool IsOpen() const { return stream_ != nullptr; }

private:
    static void Callback(void* user, SDL_AudioStream* stream, int additional, int total);
    Mixer& mixer_;
    SDL_AudioStream* stream_ = nullptr;
    bool initedSubsystem_ = false;
    std::vector<float> buffer_;
};

} // namespace audio
