#pragma once
// XBJam::CAudioManager (..\Source\Audio\CAudioManager.cpp, 0x30 bytes).
//
// The original creates the XACT 3 engine (XACT3CreateEngine, 250 ms
// lookahead) on top of XAudio2 and a mastering voice, loads the global
// settings file it is given ("Audio/quarrel.xgs"), then loads wave banks and
// sound banks on request. Update runs every frame from ISystem::Update: it
// finishes asynchronous wave bank loads, calls IXACT3Engine::DoWork and
// updates every sound bank.
//
// Original layout:
//   +0x0  std::vector<SWaveBank>  (0x24 each: name, CFile*, IXACT3WaveBank*)
//   +0x10 std::vector<SSoundBank> (0x2c each: name, CFile*, CSoundBank* +0x24,
//                                  interface handle +0x28)
//   +0x20 IXACT3Engine*   +0x24 IXAudio2*   +0x28 IXAudio2MasteringVoice*
//   +0x2c CFile* (global settings)
//
// Squabble reads the importer's JSON (path + ".json", e.g.
// "Audio/quarrel.xgs.json") through CFile, interprets it with
// audio::xact::Engine and plays through audio::Mixer and an SDL3 device.
// Wave banks load synchronously; "streaming" banks are treated like in-memory
// ones (Quarrel streams none).
#include "audio/AudioDevice.h"
#include "audio/Mixer.h"
#include "audio/SoundBank.h"
#include "audio/XactEngine.h"
#include "engine/Managers.h"

#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace XBJam {

class CAudioManager : public IAudioManager {
public:
    struct SOptions {
        bool openDevice = true;  // false: mix nothing to hardware (tests); Update still advances time
        int outputRate = 48000;
        uint32_t randomSeed = 0x5eed;
    };

    // 0x82217e48
    explicit CAudioManager(std::string_view settingsFile, SOptions options);
    explicit CAudioManager(std::string_view settingsFile) : CAudioManager(settingsFile, SOptions{}) {}
    ~CAudioManager() override;

    // 0x822181f0. Loads "Audio/<Name>.xwb" unless it is already loaded.
    bool LoadWaveBank(std::string_view path, bool streaming);
    // 0x82218408. Loads "Audio/<Name>.xsb" (or returns the loaded one). An
    // empty name returns a blank bank whose methods do nothing.
    CSoundBank* RetSoundBank(std::string_view path);
    // 0x82217820. Measures the frame time itself (IAudioManager::Update takes none).
    void Update() override;
    // Same as Update with an explicit time step (tests, fixed-step tools).
    void Update(double dtSeconds);
    // 0x82217728. Pauses or resumes every sound bank's cues.
    void PauseAll(bool pause);
    // 0x822177a8. CSoundBank::StopAll(true) on every sound bank.
    void StopAll();

    // Squabble additions.
    audio::Mixer& RetMixer() { return mMixer; }
    audio::xact::Engine& RetEngine() { return *mpEngine; }
    bool RetDeviceOpen() const { return mDevice.IsOpen(); }
    bool RetSettingsLoaded() const { return mSettingsLoaded; }
    // The audio manager of the running system, or null if it is not a CAudioManager.
    static CAudioManager* Get();

private:
    struct SWaveBank {
        std::string name; // path as the game passed it
        std::shared_ptr<const audio::xact::WaveBankData> bank;
    };
    struct SSoundBank {
        std::string name;
        std::unique_ptr<CSoundBank> soundBank;
    };

    SOptions mOptions;
    audio::Mixer mMixer;
    audio::AudioDevice mDevice;
    std::unique_ptr<audio::xact::Engine> mpEngine;
    std::vector<SWaveBank> mWaveBanks;   // +0x0
    std::vector<SSoundBank> mSoundBanks; // +0x10
    bool mSettingsLoaded = false;
    std::optional<std::chrono::steady_clock::time_point> mLastUpdate;
    std::vector<float> mScratch;
};

// Installs CAudioManager as ISystem's audio manager factory.
void InstallAudioManager(CAudioManager::SOptions options = {});

} // namespace XBJam
