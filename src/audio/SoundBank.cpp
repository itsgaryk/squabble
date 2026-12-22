#include "audio/SoundBank.h"

#include "engine/Debug.h"

namespace XBJam {

namespace {
constexpr const char* kFile = "..\\Source\\Audio\\CSoundBank.cpp";
} // namespace

// 0x82222ae8 XBJam::CSoundBank::CSoundBank
CSoundBank::CSoundBank(std::shared_ptr<audio::xact::SoundBank> bank) : mpBank(std::move(bank)) {}

CSoundBank::~CSoundBank() {
    for (SCue& c : mCues)
        if (c.cue) c.cue->Stop(audio::xact::kStopImmediate);
}

bool CSoundBank::CheckThread(const char* function) const {
    if (miThreadID != std::this_thread::get_id()) {
        Assert("miThreadID == GetCurrentThreadId()", kFile, 0, function, "We're not in the right thread");
        return false;
    }
    return true;
}

// 0x82221fb0
const CSoundBank::SCue* CSoundBank::Find(int id) const {
    for (const SCue& c : mCues)
        if (c.id == id) return &c;
    return nullptr;
}

// 0x82222b30 XBJam::CSoundBank::PlaySound
int CSoundBank::PlaySound(std::string_view name) {
    if (!mpBank) return -1;
    CheckThread("XBJam::CSoundBank::PlaySound");
    const std::string cueName(name);
    Debug_SetChannel("Audio");
    Debug_Printf("Play Sound %s", cueName.c_str());
    const uint16_t index = mpBank->GetCueIndex(cueName);
    if (index == audio::xact::kInvalidCue) {
        Debug_SetChannel("Audio");
        Debug_Printf("Couldn't find cue '%s'", cueName.c_str());
        return -1;
    }
    // The original keeps the entry even if IXACT3SoundBank::Play failed (cue
    // null); such an entry reads as playing until StopSound(id) removes it.
    mCues.push_back({mpBank->Play(index), cueName, miNextID});
    return miNextID++;
}

// 0x82222590 XBJam::CSoundBank::StopSound(const char*, bool)
void CSoundBank::StopSound(std::string_view name, bool immediate) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::StopSound");
    // Every cue of that name this bank is tracking is stopped and destroyed.
    for (auto it = mCues.begin(); it != mCues.end();) {
        if (it->name != name) {
            ++it;
            continue;
        }
        if (it->cue) {
            it->cue->Stop(immediate ? audio::xact::kStopImmediate : audio::xact::kStopRelease);
            it->cue->Stop(audio::xact::kStopImmediate); // IXACT3Cue::Destroy
        }
        it = mCues.erase(it);
    }
}

// 0x82222928 XBJam::CSoundBank::StopSound(int, bool)
void CSoundBank::StopSound(int id, bool release) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::StopSound");
    for (auto it = mCues.begin(); it != mCues.end(); ++it) {
        if (it->id != id) continue;
        if (it->cue) {
            it->cue->Stop(release ? audio::xact::kStopRelease : audio::xact::kStopImmediate);
            it->cue->Stop(audio::xact::kStopImmediate); // IXACT3Cue::Destroy
        }
        mCues.erase(it);
        return;
    }
    Debug_SetChannel("Audio");
    Debug_Printf("Cue ID '%d' isn't playing.", id);
}

void CSoundBank::SetVariable(int id, const char* variable, float value) {
    const SCue* c = Find(id);
    if (!c || !c->cue) return;
    const uint16_t index = c->cue->GetVariableIndex(variable);
    if (index != audio::xact::kInvalidVariable) c->cue->SetVariable(index, value);
}

// 0x82222030 XBJam::CSoundBank::SetVolume(int, float)
void CSoundBank::SetVolume(int id, float volume) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::SetVolume");
    SetVariable(id, "Volume", volume);
}

// 0x82222788 XBJam::CSoundBank::SetVolume(const char*, float)
void CSoundBank::SetVolume(std::string_view name, float volume) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::SetVolume");
    for (const SCue& c : mCues)
        if (c.name == name) SetVolume(c.id, volume);
}

// 0x82222270 XBJam::CSoundBank::SetPitch(int, float)
void CSoundBank::SetPitch(int id, float pitch) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::SetPitch");
    SetVariable(id, "Pitch", pitch);
}

// 0x82222858 XBJam::CSoundBank::SetPitch(const char*, float)
void CSoundBank::SetPitch(std::string_view name, float pitch) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::SetPitch");
    for (const SCue& c : mCues)
        if (c.name == name) SetPitch(c.id, pitch);
}

// 0x82222150 XBJam::CSoundBank::RetVolume
float CSoundBank::RetVolume(int id) const {
    if (!mpBank) return 0.0f;
    CheckThread("XBJam::CSoundBank::RetVolume");
    const SCue* c = Find(id);
    if (!c || !c->cue) return 0.0f;
    const uint16_t index = c->cue->GetVariableIndex("Volume");
    return index == audio::xact::kInvalidVariable ? 0.0f : c->cue->GetVariable(index);
}

// 0x82222390 XBJam::CSoundBank::RetIsPlaying(int)
bool CSoundBank::RetIsPlaying(int id) const {
    if (!mpBank) return false;
    CheckThread("XBJam::CSoundBank::RetIsPlaying");
    return Find(id) != nullptr;
}

// 0x82222440 XBJam::CSoundBank::RetIsPlaying(const char*)
bool CSoundBank::RetIsPlaying(std::string_view name) const {
    if (!mpBank) return false;
    CheckThread("XBJam::CSoundBank::RetIsPlaying");
    for (const SCue& c : mCues)
        if (c.name == name) return true;
    return false;
}

// 0x82221f10 XBJam::CSoundBank::PauseAll
void CSoundBank::PauseAll(bool pause) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::PauseAll");
    for (const SCue& c : mCues)
        if (c.cue) c.cue->Pause(pause);
}

// 0x822226a8 XBJam::CSoundBank::StopAll
void CSoundBank::StopAll(bool immediate) {
    if (!mpBank) return;
    CheckThread("XBJam::CSoundBank::StopAll");
    for (const SCue& c : mCues) {
        if (!c.cue) continue;
        c.cue->Stop(immediate ? audio::xact::kStopImmediate : audio::xact::kStopRelease);
        c.cue->Stop(audio::xact::kStopImmediate); // IXACT3Cue::Destroy
    }
    mCues.clear();
}

// 0x82222a28 XBJam::CSoundBank::Update
void CSoundBank::Update() {
    for (auto it = mCues.begin(); it != mCues.end();) {
        if (it->cue && it->cue->GetState() == audio::xact::kCueStopped) {
            Debug_SetChannel("Audio");
            Debug_Printf("Deleting Cue: '%s'", it->name.c_str());
            it = mCues.erase(it);
        } else {
            ++it;
        }
    }
}

} // namespace XBJam
