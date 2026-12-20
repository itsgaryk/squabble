#include "audio/Mixer.h"

#include <algorithm>
#include <cmath>

namespace audio {

namespace {
constexpr int kChunkFrames = 256;
constexpr float kMinRampSeconds = 0.004f;
} // namespace

struct Mixer::Voice {
    VoiceId id = 0;
    WaveHandle wave;
    std::unique_ptr<WaveReader> reader;
    WaveHandle queued;
    int loopCount = 0;
    int loopsDone = 0;
    float gain = 1.0f, targetGain = 1.0f, gainStep = 0.0f;
    float pitchCents = 0.0f;
    double step = 1.0;   // source frames per output frame
    double frac = 0.0;
    float cur[2] = {0, 0}, next[2] = {0, 0};
    std::vector<float> buf;
    int bufFrames = 0, bufPos = 0;
    bool paused = false;
    bool stopping = false; // fading out to silence, then removed
    bool finished = false;
    bool primed = false;

    void UpdateStep(int outputRate) {
        step = double(wave->sampleRate) / outputRate * std::pow(2.0, pitchCents / 1200.0);
    }
};

Mixer::Mixer(int outputRate) : outputRate_(outputRate) {}
Mixer::~Mixer() = default;

Mixer::Voice* Mixer::Find(VoiceId id) const {
    for (const auto& v : voices_)
        if (v->id == id) return v.get();
    return nullptr;
}

Mixer::VoiceId Mixer::Play(WaveHandle wave, int loopCount, float gain, float pitchCents, bool paused) {
    if (!wave || wave->channels < 1 || wave->sampleRate <= 0) return kInvalidVoice;
    auto v = std::make_unique<Voice>();
    v->wave = wave;
    v->reader = std::make_unique<WaveReader>(wave);
    v->loopCount = loopCount;
    v->gain = v->targetGain = gain;
    v->pitchCents = pitchCents;
    v->paused = paused;
    v->buf.resize(size_t(kChunkFrames) * size_t(wave->channels));
    v->UpdateStep(outputRate_);
    std::lock_guard lock(mutex_);
    v->id = nextId_++;
    if (nextId_ == kInvalidVoice) nextId_ = 1;
    const VoiceId id = v->id;
    voices_.push_back(std::move(v));
    return id;
}

void Mixer::Queue(VoiceId id, WaveHandle next) {
    std::lock_guard lock(mutex_);
    if (Voice* v = Find(id)) v->queued = std::move(next);
}

bool Mixer::HasQueued(VoiceId id) const {
    std::lock_guard lock(mutex_);
    const Voice* v = Find(id);
    return v && v->queued;
}

void Mixer::SetGain(VoiceId id, float gain, float rampSeconds) {
    std::lock_guard lock(mutex_);
    Voice* v = Find(id);
    if (!v || v->stopping) return;
    v->targetGain = gain;
    const float frames = std::max(rampSeconds, kMinRampSeconds) * float(outputRate_);
    v->gainStep = (gain - v->gain) / frames;
}

void Mixer::SetPitch(VoiceId id, float cents) {
    std::lock_guard lock(mutex_);
    if (Voice* v = Find(id)) {
        v->pitchCents = cents;
        v->UpdateStep(outputRate_);
    }
}

void Mixer::Pause(VoiceId id, bool paused) {
    std::lock_guard lock(mutex_);
    if (Voice* v = Find(id)) v->paused = paused;
}

void Mixer::Stop(VoiceId id, float fadeSeconds) {
    std::lock_guard lock(mutex_);
    Voice* v = Find(id);
    if (!v) return;
    if (v->paused) {
        v->finished = true; // nothing audible to fade
        return;
    }
    v->stopping = true;
    v->targetGain = 0.0f;
    const float frames = std::max(fadeSeconds, kMinRampSeconds) * float(outputRate_);
    v->gainStep = -v->gain / frames;
}

bool Mixer::IsPlaying(VoiceId id) const {
    std::lock_guard lock(mutex_);
    const Voice* v = Find(id);
    return v && !v->finished;
}

int Mixer::LoopsCompleted(VoiceId id) const {
    std::lock_guard lock(mutex_);
    const Voice* v = Find(id);
    return v ? v->loopsDone : 0;
}

size_t Mixer::ActiveVoices() const {
    std::lock_guard lock(mutex_);
    size_t n = 0;
    for (const auto& v : voices_) n += v->finished ? 0 : 1;
    return n;
}

void Mixer::SetMasterGain(float gain) {
    std::lock_guard lock(mutex_);
    masterGain_ = gain;
}

bool Mixer::Advance(Voice& v) {
    // Moves `next` into `cur` and reads a new `next` frame.
    v.cur[0] = v.next[0];
    v.cur[1] = v.next[1];
    for (int attempts = 0; v.bufPos >= v.bufFrames; ++attempts) {
        v.bufFrames = v.reader->Read(v.buf.data(), kChunkFrames);
        v.bufPos = 0;
        if (v.bufFrames > 0) break;
        // End of the wave: continue with the queued wave, loop, or finish.
        v.loopsDone++;
        if (attempts > 1) return false; // empty wave
        if (v.queued) {
            v.wave = std::move(v.queued);
            v.reader = std::make_unique<WaveReader>(v.wave);
            v.buf.resize(size_t(kChunkFrames) * size_t(v.wave->channels));
            v.UpdateStep(outputRate_);
        } else if (v.loopCount == kLoopForever || v.loopsDone <= v.loopCount) {
            v.reader->Rewind();
        } else {
            return false;
        }
    }
    const int ch = v.wave->channels;
    const float* f = &v.buf[size_t(v.bufPos) * size_t(ch)];
    v.bufPos++;
    if (ch == 1) {
        v.next[0] = v.next[1] = f[0]; // XAudio2 maps mono to both speakers at full level
    } else {
        v.next[0] = f[0];
        v.next[1] = f[1];
    }
    return true;
}

void Mixer::Mix(float* out, int frames) {
    std::fill(out, out + size_t(frames) * 2, 0.0f);
    std::lock_guard lock(mutex_);
    for (auto& vp : voices_) {
        Voice& v = *vp;
        if (v.finished || v.paused) continue;
        if (!v.primed) {
            v.primed = true;
            if (!Advance(v) || !Advance(v)) { // loads cur and next
                v.finished = true;
                continue;
            }
        }
        for (int i = 0; i < frames; ++i) {
            if (v.gainStep != 0.0f) {
                v.gain += v.gainStep;
                if ((v.gainStep > 0 && v.gain >= v.targetGain) || (v.gainStep < 0 && v.gain <= v.targetGain)) {
                    v.gain = v.targetGain;
                    v.gainStep = 0.0f;
                }
            }
            const float t = float(v.frac);
            const float g = v.gain * masterGain_;
            out[2 * i] += (v.cur[0] + (v.next[0] - v.cur[0]) * t) * g;
            out[2 * i + 1] += (v.cur[1] + (v.next[1] - v.cur[1]) * t) * g;
            if (v.stopping && v.gainStep == 0.0f && v.gain <= 0.0f) {
                v.finished = true;
                break;
            }
            v.frac += v.step;
            bool ended = false;
            while (v.frac >= 1.0) {
                v.frac -= 1.0;
                if (!Advance(v)) {
                    ended = true;
                    break;
                }
            }
            if (ended) {
                v.finished = true;
                break;
            }
        }
    }
    // Drop finished voices; ids of finished voices then report not playing.
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const auto& v) { return v->finished; }), voices_.end());
}

} // namespace audio
