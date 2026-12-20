#include "audio/AudioDevice.h"

#include <SDL3/SDL.h>

#include <algorithm>

namespace audio {

AudioDevice::AudioDevice(Mixer& mixer) : mixer_(mixer) {}

AudioDevice::~AudioDevice() { Close(); }

bool AudioDevice::Open() {
    if (stream_) return true;
    if (!SDL_WasInit(SDL_INIT_AUDIO)) {
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            SDL_Log("Audio: SDL audio init failed: %s", SDL_GetError());
            return false;
        }
        initedSubsystem_ = true;
    }
    SDL_AudioSpec spec{};
    spec.format = SDL_AUDIO_F32;
    spec.channels = 2;
    spec.freq = mixer_.OutputRate();
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, &AudioDevice::Callback, this);
    if (!stream_) {
        SDL_Log("Audio: no playback device: %s", SDL_GetError());
        Close();
        return false;
    }
    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void AudioDevice::Close() {
    if (stream_) {
        SDL_DestroyAudioStream(stream_); // also closes the device and stops the callback
        stream_ = nullptr;
    }
    if (initedSubsystem_) {
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        initedSubsystem_ = false;
    }
}

void AudioDevice::Callback(void* user, SDL_AudioStream* stream, int additional, int /*total*/) {
    auto* self = static_cast<AudioDevice*>(user);
    constexpr int kFrameBytes = int(sizeof(float)) * 2;
    int frames = additional / kFrameBytes;
    while (frames > 0) {
        const int n = std::min(frames, 1024);
        self->buffer_.resize(size_t(n) * 2);
        self->mixer_.Mix(self->buffer_.data(), n);
        SDL_PutAudioStreamData(stream, self->buffer_.data(), n * kFrameBytes);
        frames -= n;
    }
}

} // namespace audio
