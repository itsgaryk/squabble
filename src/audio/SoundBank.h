#pragma once
// XBJam::CSoundBank (..\Source\Audio\CSoundBank.cpp, 0x14 bytes).
//
// Wraps one XACT sound bank and the cues the game started from it. Every
// PlaySound returns an id (counting up from 0, +0x10) that the game keeps to
// change or stop that one instance; the name-based overloads act on every live
// instance of a cue. All methods assert they run on the thread that created the
// bank ("We're not in the right thread").
//
// Original layout:
//   +0x0  IXACT3SoundBank*      (null for a "blank" bank: every call is a no-op)
//   +0x4  std::list<SCue>       node: next, prev, IXACT3Cue* +0x8,
//                               char* name +0xc (heap copy), int id +0x10
//   +0x10 int miNextID
//
// Volume and pitch are not set on the cue directly: they write the cue
// instance variables "Volume" (0..100) and "Pitch" (-10000..10000), which the
// RPCs in quarrel.xgs map to attenuation and pitch.
#include "audio/XactEngine.h"

#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

namespace XBJam {

class CSoundBank {
public:
    // 0x82222ae8. `bank` may be null for a blank bank.
    explicit CSoundBank(std::shared_ptr<audio::xact::SoundBank> bank);
    ~CSoundBank();

    // 0x82222b30. Returns the instance id, or -1 ("Couldn't find cue '%s'").
    int PlaySound(std::string_view name);
    // 0x82222590. Stops every instance: immediate ? XACT_FLAG_STOP_IMMEDIATE : RELEASE.
    void StopSound(std::string_view name, bool immediate);
    // 0x82222928. Note the flag is the other way round from the name overload
    // (release ? RELEASE : IMMEDIATE). The cue is then destroyed and dropped
    // from the list at once, which in XACT cuts any release short.
    void StopSound(int id, bool release);
    // 0x82222030 / 0x82222788: cue variable "Volume" (0..100).
    void SetVolume(int id, float volume);
    void SetVolume(std::string_view name, float volume);
    // 0x82222270 / 0x82222858: cue variable "Pitch".
    void SetPitch(int id, float pitch);
    void SetPitch(std::string_view name, float pitch);
    // 0x82222150. "Volume" of an instance (0 if it is gone).
    float RetVolume(int id) const;
    // 0x82222390: the id is still in the list (it is removed by Update once
    // the cue reaches XACT_CUESTATE_STOPPED, or by StopSound(id)).
    bool RetIsPlaying(int id) const;
    // 0x82222440: any instance of the named cue is in the list.
    bool RetIsPlaying(std::string_view name) const;
    // 0x82221f10. Pauses or resumes every live cue.
    void PauseAll(bool pause);
    // 0x822226a8. Stops every live cue.
    void StopAll(bool immediate);
    // 0x82222a28. Deletes cues that reached XACT_CUESTATE_STOPPED ("Deleting Cue: '%s'").
    void Update();

    audio::xact::SoundBank* RetBank() const { return mpBank.get(); }
    size_t RetNumCues() const { return mCues.size(); }

private:
    struct SCue {
        std::shared_ptr<audio::xact::Cue> cue; // +0x8
        std::string name;                      // +0xc
        int id;                                // +0x10
    };
    // 0x82221fb0
    const SCue* Find(int id) const;
    void SetVariable(int id, const char* variable, float value);
    bool CheckThread(const char* function) const;

    std::shared_ptr<audio::xact::SoundBank> mpBank; // +0x0
    std::list<SCue> mCues;                          // +0x4
    int miNextID = 0;                               // +0x10
    std::thread::id miThreadID = std::this_thread::get_id();
};

} // namespace XBJam
