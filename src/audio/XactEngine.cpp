#include "audio/XactEngine.h"

#include <algorithm>
#include <cmath>

namespace audio::xact {

namespace {

constexpr int kInfiniteLoop = 255;     // XACTLOOPCOUNT_INFINITE
constexpr uint8_t kNoInstanceLimit = 255; // XACTINSTANCELIMIT_INFINITE

float DbToLinear(float db) { return db <= -96.0f ? 0.0f : std::pow(10.0f, db / 20.0f); }

// Weighted pick over [0, n). `weight(i)` returns a non-negative weight; `skip`
// is excluded when there is more than one candidate (no-repeat variations).
template <typename WeightFn>
int WeightedPick(int n, WeightFn weight, int skip, float r01) {
    float total = 0;
    for (int i = 0; i < n; ++i)
        if (i != skip || n == 1) total += std::max(0.0f, float(weight(i)));
    if (total <= 0) {
        // All weights zero: fall back to a uniform pick.
        int pick = int(r01 * float(n));
        pick = std::min(pick, n - 1);
        if (n > 1 && pick == skip) pick = (pick + 1) % n;
        return pick;
    }
    float target = r01 * total;
    int last = 0;
    for (int i = 0; i < n; ++i) {
        if (i == skip && n > 1) continue;
        const float w = std::max(0.0f, float(weight(i)));
        last = i;
        if (target < w) return i;
        target -= w;
    }
    return last;
}

// Shared by track variations (waves of an event) and cue variation tables.
template <typename WeightFn>
int NextVariation(VariationType type, int n, int last, WeightFn weight, float r01) {
    if (n <= 1) return 0;
    switch (type) {
    case VariationType::Ordered: return last < 0 ? 0 : (last + 1) % n;
    case VariationType::OrderedFromRandom:
        return last < 0 ? std::min(int(r01 * float(n)), n - 1) : (last + 1) % n;
    case VariationType::Random: return WeightedPick(n, weight, -1, r01);
    case VariationType::RandomNoRepeats:
    case VariationType::Shuffle: // approximated by no-repeats; Quarrel does not author shuffle tables
        return WeightedPick(n, weight, last, r01);
    }
    return 0;
}

} // namespace

// ---------------------------------------------------------------- Cue

Cue::Cue(Engine& engine, SoundBank& bank, int cueIndex)
    : engine_(engine), bank_(bank), bankData_(bank.DataPtr()), data_(&bankData_->cues[size_t(cueIndex)]), cueIndex_(cueIndex) {
    const auto& vars = engine_.settings_.variables;
    variables_.resize(vars.size());
    for (size_t i = 0; i < vars.size(); ++i) variables_[i] = vars[i].initial;
}

Cue::~Cue() { StopVoices(0.0f); }

bool Cue::Start() {
    const SoundBankData& bank = *bankData_;
    if (data_->sound >= 0) {
        sound_ = &bank.sounds[size_t(data_->sound)];
    } else if (data_->variation >= 0) {
        const Variation& table = bank.variations[size_t(data_->variation)];
        if (table.entries.empty()) return false;
        int pick = 0;
        if (table.variable >= 0) {
            // Interactive table: the entry whose range holds the variable's value.
            const float x = VariableValue(table.variable);
            pick = -1;
            for (size_t i = 0; i < table.entries.size(); ++i) {
                if (x >= table.entries[i].variableMin && x <= table.entries[i].variableMax) {
                    pick = int(i);
                    break;
                }
            }
            if (pick < 0) return false;
        } else {
            int& last = bank_.variationState_[size_t(data_->variation)];
            pick = NextVariation(
                table.type, int(table.entries.size()), last,
                [&](int i) { return table.entries[size_t(i)].weightMax - table.entries[size_t(i)].weightMin; },
                engine_.Random01());
            last = pick;
        }
        const VariationEntry& entry = table.entries[size_t(pick)];
        if (entry.sound >= 0 && size_t(entry.sound) < bank.sounds.size()) {
            sound_ = &bank.sounds[size_t(entry.sound)];
        } else if (entry.wave) {
            // A table of bare waves: play the wave once in the Default category.
            ownSound_ = std::make_unique<Sound>();
            const int def = engine_.settings_.FindCategory("Default");
            ownSound_->category = def >= 0 ? def : 0;
            Track track;
            Event e;
            e.type = EventType::PlayWave;
            e.waves.push_back(*entry.wave);
            track.events.push_back(e);
            ownSound_->tracks.push_back(std::move(track));
            sound_ = ownSound_.get();
        }
    }
    if (!sound_) return false;

    tracks_.resize(sound_->tracks.size());
    for (size_t i = 0; i < sound_->tracks.size(); ++i) {
        TrackState& t = tracks_[i];
        t.track = &sound_->tracks[i];
        for (const Event& e : t.track->events) {
            double time = e.timestampMs / 1000.0;
            if (e.randomOffsetMs) time += engine_.Random01() * (e.randomOffsetMs / 1000.0);
            t.events.push_back({&e, time});
        }
    }
    state_ = kCuePlaying;
    Update(0.0);
    return true;
}

uint32_t Cue::GetState() const {
    uint32_t s = state_;
    if (paused_ && s != kCueStopped) s |= kCuePaused;
    return s;
}

void Cue::Stop(uint32_t flags) {
    if (state_ == kCueStopped) return;
    for (TrackState& t : tracks_)
        for (PendingEvent& p : t.events) p.fired = true; // nothing more starts
    const float fade = data_->fadeOutMs / 1000.0f;
    if ((flags & kStopImmediate) || fade <= 0.0f || paused_) {
        StopVoices(0.0f);
        for (TrackState& t : tracks_) t.voices.clear();
        state_ = kCueStopped;
    } else {
        StopVoices(fade);
        state_ = kCueStopping;
    }
}

void Cue::Pause(bool paused) {
    paused_ = paused;
    Refresh();
}

uint16_t Cue::GetVariableIndex(std::string_view name) const {
    const int i = engine_.settings_.FindVariable(name);
    if (i < 0 || !engine_.settings_.variables[size_t(i)].cueInstance) return kInvalidVariable;
    return uint16_t(i);
}

void Cue::SetVariable(uint16_t index, float value) {
    if (index >= variables_.size()) return;
    const Variable& v = engine_.settings_.variables[index];
    if (!v.cueInstance || v.readOnly) return;
    variables_[index] = std::clamp(value, v.min, v.max);
    Refresh();
}

float Cue::GetVariable(uint16_t index) const {
    if (index >= variables_.size()) return 0.0f;
    if (engine_.settings_.variables[index].name == "NumCueInstances") {
        float n = 0;
        for (const auto& c : engine_.cues_)
            if (c->bankData_ == bankData_ && c->cueIndex_ == cueIndex_ && c->state_ != kCueStopped) n += 1;
        return n;
    }
    return variables_[index];
}

float Cue::VariableValue(int index) const {
    if (index < 0 || size_t(index) >= variables_.size()) return 0.0f;
    if (engine_.settings_.variables[size_t(index)].cueInstance) return GetVariable(uint16_t(index));
    return engine_.GetGlobalVariable(uint16_t(index));
}

float Cue::RpcValue(const std::vector<uint32_t>& codes, RpcParameter parameter) const {
    float sum = 0;
    for (uint32_t code : codes) {
        const Rpc* rpc = engine_.settings_.FindRpc(code);
        if (!rpc || rpc->parameter != parameter) continue;
        sum += rpc->Evaluate(VariableValue(rpc->variable));
    }
    return sum;
}

bool Cue::EffectivelyPaused() const { return paused_ || (sound_ && engine_.CategoryPaused(sound_->category)); }

float Cue::VolumeDb(const TrackState& t, const WaveVoice& v) const {
    float db = engine_.CategoryVolumeDb(sound_->category) + sound_->volumeDb + t.track->volumeDb + t.eventVolumeDb +
               v.variationVolumeDb;
    // Volume RPCs are authored in hundredths of a decibel.
    db += (RpcValue(sound_->rpcs, RpcParameter::Volume) + RpcValue(t.track->rpcs, RpcParameter::Volume)) / 100.0f;
    return db;
}

float Cue::PitchCents(const TrackState& t, const WaveVoice& v) const {
    float cents = sound_->pitchCents + t.eventPitch + v.variationPitch;
    cents += RpcValue(sound_->rpcs, RpcParameter::Pitch) + RpcValue(t.track->rpcs, RpcParameter::Pitch);
    return std::clamp(cents, -2400.0f, 2400.0f);
}

void Cue::Refresh() {
    if (!sound_ || state_ == kCueStopped) return;
    Mixer& mixer = engine_.mixer_;
    const bool paused = EffectivelyPaused();
    float fade = 1.0f;
    if (fadeIn_ > 0 && fadeInTime_ < fadeIn_) fade = float(fadeInTime_ / fadeIn_);
    const float categoryGain = engine_.CategoryGain(sound_->category) * fade;
    for (TrackState& t : tracks_) {
        for (WaveVoice& v : t.voices) {
            if (state_ != kCueStopping) mixer.SetGain(v.id, DbToLinear(VolumeDb(t, v)) * categoryGain);
            mixer.SetPitch(v.id, PitchCents(t, v));
            if (paused != appliedPause_) mixer.Pause(v.id, paused);
        }
    }
    appliedPause_ = paused;
}

WaveHandle Cue::PickWave(const Event& e, int& lastIndex) {
    if (e.waves.empty()) return nullptr;
    const int n = int(e.waves.size());
    const int pick = e.trackVariation
                         ? NextVariation(e.variation, n, lastIndex, [&](int i) { return e.waves[size_t(i)].weight; }, engine_.Random01())
                         : 0;
    lastIndex = pick;
    return engine_.FindWave(*bankData_, e.waves[size_t(pick)]);
}

void Cue::StartWave(TrackState& t, const Event& e) {
    WaveVoice v;
    v.event = &e;
    WaveHandle wave = PickWave(e, t.lastWave);
    if (!wave) return;
    if (e.pitchCents) {
        const float r = e.pitchCents->first + engine_.Random01() * (e.pitchCents->second - e.pitchCents->first);
        v.variationPitch = r;
    }
    if (e.volumeDb) {
        const float r = e.volumeDb->first + engine_.Random01() * (e.volumeDb->second - e.volumeDb->first);
        v.variationVolumeDb = r;
    }
    int loops = e.loopCount;
    if (e.newWaveOnLoop && e.loopCount != 0) {
        // Each loop plays a freshly picked wave: play once, queue the next pick.
        v.loopsLeft = e.loopCount == kInfiniteLoop ? -1 : e.loopCount;
        loops = 0;
    }
    float fade = 1.0f;
    if (fadeIn_ > 0 && fadeInTime_ < fadeIn_) fade = float(fadeInTime_ / fadeIn_);
    const float gain = DbToLinear(VolumeDb(t, v)) * engine_.CategoryGain(sound_->category) * fade;
    v.id = engine_.mixer_.Play(std::move(wave), loops, gain, PitchCents(t, v), EffectivelyPaused());
    if (v.id != Mixer::kInvalidVoice) t.voices.push_back(v);
}

void Cue::FireEvent(TrackState& t, const Event& e) {
    switch (e.type) {
    case EventType::PlayWave: StartWave(t, e); break;
    case EventType::Stop:
        if (e.stopCue) {
            Stop(e.stopImmediate ? kStopImmediate : kStopRelease);
        } else {
            for (WaveVoice& v : t.voices) engine_.mixer_.Stop(v.id, 0.0f);
        }
        break;
    case EventType::Pitch:
    case EventType::PitchRepeating:
    case EventType::Volume:
    case EventType::VolumeRepeating: {
        float value = e.ramp ? e.rampInitial : e.value1;
        if (!e.ramp && e.equationRandom) value = e.value1 + engine_.Random01() * (e.value2 - e.value1);
        const bool pitch = e.type == EventType::Pitch || e.type == EventType::PitchRepeating;
        float& target = pitch ? t.eventPitch : t.eventVolumeDb;
        target = (!e.ramp && e.equationAdd) ? target + value : value;
        break;
    }
    case EventType::Marker:
    case EventType::MarkerRepeating: break; // markers only notify; Quarrel registers no callback
    }
}

void Cue::Update(double dt) {
    if (state_ == kCueStopped || !sound_) return;
    const bool paused = EffectivelyPaused();
    if (!paused) {
        time_ += dt;
        if (fadeIn_ > 0) fadeInTime_ += dt;
    }
    if (state_ == kCuePlaying && !paused) {
        for (TrackState& t : tracks_) {
            for (PendingEvent& p : t.events) {
                if (p.fired || p.time > time_) continue;
                p.fired = true;
                FireEvent(t, *p.event);
                if (state_ != kCuePlaying) break;
            }
        }
    }
    Mixer& mixer = engine_.mixer_;
    for (TrackState& t : tracks_) {
        for (WaveVoice& v : t.voices) {
            if (state_ != kCuePlaying || v.loopsLeft == 0 || !mixer.IsPlaying(v.id) || mixer.HasQueued(v.id)) continue;
            WaveHandle next = PickWave(*v.event, t.lastWave);
            if (!next) {
                v.loopsLeft = 0;
                continue;
            }
            mixer.Queue(v.id, std::move(next));
            if (v.loopsLeft > 0) --v.loopsLeft;
        }
        t.voices.erase(std::remove_if(t.voices.begin(), t.voices.end(), [&](const WaveVoice& v) { return !mixer.IsPlaying(v.id); }),
                       t.voices.end());
    }
    Refresh();
    if (Finished()) state_ = kCueStopped;
}

void Cue::StopVoices(float fadeSeconds) {
    for (TrackState& t : tracks_)
        for (WaveVoice& v : t.voices) engine_.mixer_.Stop(v.id, fadeSeconds);
}

bool Cue::Finished() const {
    for (const TrackState& t : tracks_) {
        if (!t.voices.empty()) return false;
        for (const PendingEvent& p : t.events)
            if (!p.fired) return false;
    }
    return true;
}

// ---------------------------------------------------------------- SoundBank

uint16_t SoundBank::GetCueIndex(std::string_view name) const {
    auto it = data_->cueIndex.find(std::string(name));
    return it == data_->cueIndex.end() ? kInvalidCue : uint16_t(it->second);
}

std::shared_ptr<Cue> SoundBank::Play(uint16_t cueIndex) {
    if (cueIndex >= data_->cues.size()) return nullptr;
    std::shared_ptr<Cue> cue(new Cue(engine_, *this, cueIndex));
    cue->serial_ = ++engine_.serial_;
    if (!engine_.ApplyInstanceLimit(*cue)) return nullptr;
    if (!cue->Start()) return nullptr;
    engine_.cues_.push_back(cue);
    return cue;
}

void SoundBank::Stop(uint16_t cueIndex, uint32_t flags) {
    for (const auto& c : engine_.cues_)
        if (c->bankData_ == data_ && c->cueIndex_ == cueIndex) c->Stop(flags);
}

// ---------------------------------------------------------------- Engine

Engine::Engine(Mixer& mixer, GlobalSettings settings, uint32_t randomSeed)
    : mixer_(mixer), settings_(std::move(settings)), rng_(randomSeed) {
    globals_.resize(settings_.variables.size());
    for (size_t i = 0; i < settings_.variables.size(); ++i) globals_[i] = settings_.variables[i].initial;
    categoryGain_.assign(settings_.categories.size(), 1.0f);
    playerGain_ = categoryGain_;
    categoryPaused_.assign(settings_.categories.size(), false);
}

Engine::~Engine() {
    for (const auto& c : cues_) c->Stop(kStopImmediate);
}

void Engine::DoWork(double dt) {
    // A cue update may stop cues but never adds to the list.
    for (const auto& c : cues_) c->Update(dt);
    cues_.remove_if([](const std::shared_ptr<Cue>& c) { return c->state_ == kCueStopped; });
}

std::shared_ptr<SoundBank> Engine::CreateSoundBank(std::shared_ptr<const SoundBankData> data) {
    if (!data) return nullptr;
    return std::shared_ptr<SoundBank>(new SoundBank(*this, std::move(data)));
}

void Engine::AddWaveBank(std::shared_ptr<WaveBankData> bank) {
    if (bank) waveBanks_[bank->name] = std::move(bank);
}

bool Engine::HasWaveBank(std::string_view name) const { return waveBanks_.count(std::string(name)) != 0; }

uint16_t Engine::GetCategory(std::string_view name) const {
    const int i = settings_.FindCategory(name);
    return i < 0 ? kInvalidCue : uint16_t(i);
}

void Engine::SetVolume(uint16_t category, float linear) {
    if (category >= categoryGain_.size()) return;
    categoryGain_[category] = std::max(0.0f, linear);
    for (const auto& c : cues_) c->Refresh();
}

void Engine::SetPlayerVolume(uint16_t category, float linear) {
    if (category >= playerGain_.size() || playerGain_[category] == linear) return;
    playerGain_[category] = std::max(0.0f, linear);
    for (const auto& c : cues_) c->Refresh();
}

void Engine::Pause(uint16_t category, bool paused) {
    if (category >= categoryPaused_.size()) return;
    categoryPaused_[category] = paused;
    for (const auto& c : cues_) c->Refresh();
}

void Engine::Stop(uint16_t category, uint32_t flags) {
    for (const auto& c : cues_) {
        if (!c->sound_) continue;
        for (int cat = c->sound_->category; cat >= 0; cat = settings_.categories[size_t(cat)].parent) {
            if (cat == category) {
                c->Stop(flags);
                break;
            }
            if (size_t(cat) >= settings_.categories.size()) break;
        }
    }
}

uint16_t Engine::GetGlobalVariableIndex(std::string_view name) const {
    const int i = settings_.FindVariable(name);
    if (i < 0 || settings_.variables[size_t(i)].cueInstance) return kInvalidVariable;
    return uint16_t(i);
}

void Engine::SetGlobalVariable(uint16_t index, float value) {
    if (index >= globals_.size()) return;
    const Variable& v = settings_.variables[index];
    if (v.cueInstance || v.readOnly) return;
    globals_[index] = std::clamp(value, v.min, v.max);
    for (const auto& c : cues_) c->Refresh();
}

float Engine::GetGlobalVariable(uint16_t index) const { return index < globals_.size() ? globals_[index] : 0.0f; }

WaveHandle Engine::FindWave(const SoundBankData& bank, const WaveRef& ref) const {
    if (ref.bank < 0 || size_t(ref.bank) >= bank.waveBanks.size()) return nullptr;
    auto it = waveBanks_.find(bank.waveBanks[size_t(ref.bank)]);
    if (it == waveBanks_.end() || ref.index < 0) return nullptr;
    return it->second->RetWave(size_t(ref.index));
}

float Engine::CategoryVolumeDb(int category) const {
    float db = 0;
    for (int c = category, guard = 0; c >= 0 && size_t(c) < settings_.categories.size() && guard < 32; ++guard) {
        db += settings_.categories[size_t(c)].volumeDb;
        c = settings_.categories[size_t(c)].parent;
    }
    return db;
}

float Engine::CategoryGain(int category) const {
    float g = category >= 0 && size_t(category) < playerGain_.size() ? playerGain_[size_t(category)] : 1.0f;
    for (int c = category, guard = 0; c >= 0 && size_t(c) < categoryGain_.size() && guard < 32; ++guard) {
        g *= categoryGain_[size_t(c)];
        c = settings_.categories[size_t(c)].parent;
    }
    return g;
}

bool Engine::CategoryPaused(int category) const {
    for (int c = category, guard = 0; c >= 0 && size_t(c) < categoryPaused_.size() && guard < 32; ++guard) {
        if (categoryPaused_[size_t(c)]) return true;
        c = settings_.categories[size_t(c)].parent;
    }
    return false;
}

bool Engine::ApplyInstanceLimit(Cue& cue) {
    // Cue-level limit only (XACT also has a per-category limit; Quarrel leaves
    // every category unlimited). Fail refuses the new cue; the replace and
    // queue behaviours stop the oldest instance, crossfading with the cue's
    // fade times like XACT does.
    const CueData& data = *cue.data_;
    if (data.instanceLimit == kNoInstanceLimit) return true;
    std::vector<Cue*> live;
    for (const auto& c : cues_)
        if (c->bankData_ == cue.bankData_ && c->cueIndex_ == cue.cueIndex_ && c->state_ == kCuePlaying) live.push_back(c.get());
    if (live.size() < data.instanceLimit) return true;
    if (data.behavior == InstanceBehavior::Fail) return false;
    Cue* oldest = *std::min_element(live.begin(), live.end(), [](Cue* a, Cue* b) { return a->serial_ < b->serial_; });
    oldest->Stop(data.fadeOutMs ? kStopRelease : kStopImmediate);
    if (data.fadeInMs) cue.fadeIn_ = data.fadeInMs / 1000.0;
    return true;
}

float Engine::Random01() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_) * 0.999999f; }

} // namespace audio::xact
