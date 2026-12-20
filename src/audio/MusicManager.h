#pragma once
// Game-side music and ambience controller: a 0x38-byte object with vtable
// 0x8200edb8 that CGlobals::Init creates (ctor 0x821c4f58) into global
// 0x8284b5f8 and CGlobals::Update ticks every frame. The class name did not
// survive in the binary (no RTTI, no assert strings); CMusicManager is ours.
//
// It drives cues on the UI sound bank (the getter at 0x821a21c8) purely
// through CSoundBank ids and the "Volume" cue variable (0..100):
//   * two ambience channels, each with a linear volume fade
//   * one music slot with a crossfade: the new cue starts at volume 0 and
//     the old one fades out over the same time, then is stopped.
//
// Layout:
//   +0x0 vtable           +0x4/+0x8  ambience ids (-1 = none)
//   +0xc/+0x10 fade time left       +0x14/+0x18 fade target (0..1)
//   +0x1c/+0x20 fade rate (per s)   +0x24 music id        +0x28 incoming id
//   +0x2c crossfade time left       +0x30 crossfade time  +0x34 char* music name
#include <functional>
#include <string>
#include <string_view>

namespace XBJam {
class CSoundBank;
}

class CMusicManager {
public:
    static constexpr int kNumAmbience = 2;
    using BankGetter = std::function<XBJam::CSoundBank*()>;

    // 0x821c4f58. `bank` returns the UI sound bank (0x821a21c8); it may
    // return null until the bank is loaded, and every call is then a no-op.
    explicit CMusicManager(BankGetter bank);
    // 0x821c5560 (stops the ambience and the music).
    virtual ~CMusicManager();

    // 0x821c5600
    void PlayAmbience(int channel, std::string_view cue);
    // 0x821c4fb0. volume is 0..1.
    void SetAmbienceVolume(float volume, int channel);
    // 0x821c5010. Fades linearly from the current volume to `target` (0..1).
    void FadeAmbience(float target, float duration, int channel);
    // 0x821c5088
    void StopAmbience(int channel);
    // 0x821c5640. Stops the music and plays `cue` at once (at its own volume).
    void PlayMusicNow(std::string_view cue);
    // 0x821c51c0. Does nothing if `cue` is already the music. An empty cue
    // fades the music out to silence.
    void CrossfadeMusic(float fadeTime, std::string_view cue);
    // 0x821c5100
    void StopMusic();
    // 0x821c5370. dt in seconds.
    virtual void Update(float dt);

    // Squabble additions for tests and debugging.
    int RetAmbienceID(int channel) const { return miAmbience[channel]; }
    int RetMusicID() const { return miMusic; }
    int RetIncomingMusicID() const { return miIncoming; }
    const std::string& RetMusicName() const { return mMusicName; }

private:
    XBJam::CSoundBank* Bank() const { return mBank ? mBank() : nullptr; }
    bool Playing(int id) const;
    void Stop(int id) const;
    void SetVolume(int id, float volume) const;

    BankGetter mBank;
    int miAmbience[kNumAmbience] = {-1, -1};         // +0x4
    float mfFadeTime[kNumAmbience] = {0, 0};         // +0xc
    float mfFadeTarget[kNumAmbience] = {0, 0};       // +0x14
    float mfFadeRate[kNumAmbience] = {0, 0};         // +0x1c
    int miMusic = -1;                                // +0x24
    int miIncoming = -1;                             // +0x28
    float mfCrossfadeTime = 0;                       // +0x2c
    float mfCrossfadeDuration = 0;                   // +0x30
    std::string mMusicName;                          // +0x34 (null = empty)
};
