#include "audio/AudioManager.h"

#include "engine/Debug.h"
#include "engine/File.h"
#include "engine/System.h"

#include <algorithm>
#include <cctype>

namespace XBJam {

namespace {

std::string_view AsText(const std::vector<uint8_t>& bytes) {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

bool SameName(std::string_view a, std::string_view b) {
    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) { return std::tolower((unsigned char)x) == std::tolower((unsigned char)y); });
}

std::string Folder(std::string_view path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string_view::npos ? std::string() : std::string(path.substr(0, slash + 1));
}

void Log(const char* format, const char* arg) {
    Debug_SetChannel("Audio");
    Debug_Printf(format, arg);
}

} // namespace

// 0x82217e48 XBJam::CAudioManager::CAudioManager
CAudioManager::CAudioManager(std::string_view settingsFile, SOptions options)
    : mOptions(options), mMixer(options.outputRate), mDevice(mMixer) {
    const std::string name = CFile::NormaliseName(settingsFile) + ".json";
    bool ok = false;
    const std::vector<uint8_t> bytes = CFile::ReadAll(name, &ok);
    audio::xact::GlobalSettings settings;
    if (ok) {
        std::string error;
        if (auto parsed = audio::xact::ParseGlobalSettings(AsText(bytes), &error)) {
            settings = std::move(*parsed);
            mSettingsLoaded = true;
        } else {
            Log("Bad global settings file: %s", error.c_str());
        }
    } else {
        Log("Couldn't load global settings '%s' (run squabble-import); audio is silent", name.c_str());
    }
    mpEngine = std::make_unique<audio::xact::Engine>(mMixer, std::move(settings), options.randomSeed);
    if (options.openDevice) mDevice.Open();
}

CAudioManager::~CAudioManager() {
    mDevice.Close(); // stop the audio thread before the voices go away
    mSoundBanks.clear();
    mpEngine.reset();
}

CAudioManager* CAudioManager::Get() {
    ISystem* system = ISystem::Get();
    return system ? dynamic_cast<CAudioManager*>(&system->RetAudioManager()) : nullptr;
}

// 0x822181f0 XBJam::CAudioManager::LoadWaveBank
bool CAudioManager::LoadWaveBank(std::string_view path, bool /*streaming*/) {
    for (const SWaveBank& w : mWaveBanks)
        if (SameName(w.name, path)) return true;
    const std::string name = CFile::NormaliseName(path);
    bool ok = false;
    const std::vector<uint8_t> bytes = CFile::ReadAll(name + ".json", &ok);
    if (!ok) {
        Log("Couldn't find wave bank file '%s'", name.c_str());
        return false;
    }
    std::string error;
    auto file = audio::xact::ParseWaveBank(AsText(bytes), &error);
    if (!file) {
        Log("[INTERNAL] Failed to create wave bank: %s", error.c_str());
        return false;
    }
    auto bank = std::make_shared<audio::xact::WaveBankData>();
    bank->name = file->name;
    bank->waves.resize(file->files.size());
    // The original reads the whole bank here. Its waves are separate files in
    // ours, over 2,400 in all, so each is read when it is first played.
    bank->load = [folder = Folder(name), files = std::move(file->files), names = std::move(file->names)](size_t i) {
        bool found = false;
        std::string error = "missing";
        std::vector<uint8_t> data = CFile::ReadAll(folder + files[i], &found);
        std::shared_ptr<audio::WaveData> wave;
        if (found) wave = audio::WaveData::FromFile(std::move(data), names[i], &error);
        if (!wave) {
            Debug_SetChannel("Audio");
            Debug_Printf("Couldn't load wave '%s': %s", files[i].c_str(), error.c_str());
        }
        return wave;
    };
    Log("Wave Bank data loaded: %s", name.c_str());
    mpEngine->AddWaveBank(bank);
    mWaveBanks.push_back({std::string(path), std::move(bank)});
    return true;
}

// 0x82218408 XBJam::CAudioManager::RetSoundBank
CSoundBank* CAudioManager::RetSoundBank(std::string_view path) {
    if (!path.empty()) {
        for (const SSoundBank& s : mSoundBanks)
            if (SameName(s.name, path)) return s.soundBank.get();
    }
    std::shared_ptr<audio::xact::SoundBank> bank;
    if (!path.empty()) {
        const std::string name = CFile::NormaliseName(path);
        bool ok = false;
        const std::vector<uint8_t> bytes = CFile::ReadAll(name + ".json", &ok);
        std::string error;
        if (!ok) {
            Log("Couldn't find sound bank file '%s'", name.c_str());
        } else if (auto data = audio::xact::ParseSoundBank(AsText(bytes), &error)) {
            bank = mpEngine->CreateSoundBank(std::move(data));
        } else {
            Log("Failed to create sound bank: %s", error.c_str());
        }
    }
    mSoundBanks.push_back({std::string(path), std::make_unique<CSoundBank>(std::move(bank))});
    return mSoundBanks.back().soundBank.get();
}

// 0x82217820 XBJam::CAudioManager::Update
void CAudioManager::Update() {
    const auto now = std::chrono::steady_clock::now();
    double dt = 0.0;
    if (mLastUpdate) dt = std::chrono::duration<double>(now - *mLastUpdate).count();
    mLastUpdate = now;
    Update(std::min(dt, 0.25));
}

void CAudioManager::Update(double dt) {
    for (SSoundBank& s : mSoundBanks) s.soundBank->Update();
    mpEngine->DoWork(dt);
    if (!mDevice.IsOpen() && dt > 0) {
        // No device: consume the mixer at real rate so cues still end on time.
        const int frames = int(dt * mMixer.OutputRate());
        mScratch.resize(size_t(std::max(frames, 1)) * 2);
        if (frames > 0) mMixer.Mix(mScratch.data(), frames);
    }
}

// 0x82217728 XBJam::CAudioManager::PauseAll
void CAudioManager::PauseAll(bool pause) {
    for (SSoundBank& s : mSoundBanks) s.soundBank->PauseAll(pause);
}

// 0x822177a8 XBJam::CAudioManager::StopAll
void CAudioManager::StopAll() {
    for (SSoundBank& s : mSoundBanks) s.soundBank->StopAll(true);
}

void InstallAudioManager(CAudioManager::SOptions options) {
    ISystem::Factories().audio = [options](const SSystemDesc& desc) -> std::unique_ptr<IAudioManager> {
        return std::make_unique<CAudioManager>(desc.audioSettingsFile, options);
    };
}

} // namespace XBJam
