#include "audio/MusicManager.h"

#include "audio/SoundBank.h"

using XBJam::CSoundBank;

// 0x821c4f58
CMusicManager::CMusicManager(BankGetter bank) : mBank(std::move(bank)) {}

// 0x821c5560
CMusicManager::~CMusicManager() {
    for (int ch = 0; ch < kNumAmbience; ++ch) {
        if (miAmbience[ch] != -1) {
            if (Playing(miAmbience[ch])) Stop(miAmbience[ch]);
            miAmbience[ch] = -1;
        }
        mfFadeTime[ch] = 0;
    }
    StopMusic();
}

bool CMusicManager::Playing(int id) const {
    CSoundBank* bank = Bank();
    return bank && bank->RetIsPlaying(id);
}

void CMusicManager::Stop(int id) const {
    if (CSoundBank* bank = Bank()) bank->StopSound(id, true);
}

void CMusicManager::SetVolume(int id, float volume) const {
    if (CSoundBank* bank = Bank()) bank->SetVolume(id, volume);
}

// 0x821c5600
void CMusicManager::PlayAmbience(int channel, std::string_view cue) {
    StopAmbience(channel);
    CSoundBank* bank = Bank();
    miAmbience[channel] = bank ? bank->PlaySound(cue) : -1;
}

// 0x821c4fb0
void CMusicManager::SetAmbienceVolume(float volume, int channel) {
    if (miAmbience[channel] != -1) SetVolume(miAmbience[channel], volume * 100.0f);
}

// 0x821c5010
void CMusicManager::FadeAmbience(float target, float duration, int channel) {
    mfFadeTime[channel] = duration;
    mfFadeTarget[channel] = target;
    if (miAmbience[channel] != -1) {
        CSoundBank* bank = Bank();
        const float current = bank ? bank->RetVolume(miAmbience[channel]) * 0.01f : 0.0f;
        mfFadeRate[channel] = (target - current) / duration;
    }
}

// 0x821c5088
void CMusicManager::StopAmbience(int channel) {
    if (miAmbience[channel] != -1) {
        if (Playing(miAmbience[channel])) Stop(miAmbience[channel]);
        miAmbience[channel] = -1;
    }
    mfFadeTime[channel] = 0;
}

// 0x821c5100
void CMusicManager::StopMusic() {
    if (miMusic != -1) {
        if (Playing(miMusic)) Stop(miMusic);
        miMusic = -1;
    }
    if (miIncoming != -1) {
        if (Playing(miIncoming)) Stop(miIncoming);
        miIncoming = -1;
    }
    mfCrossfadeDuration = 0;
    mfCrossfadeTime = 0;
    mMusicName.clear();
}

// 0x821c5640
void CMusicManager::PlayMusicNow(std::string_view cue) {
    StopMusic();
    CSoundBank* bank = Bank();
    miMusic = bank ? bank->PlaySound(cue) : -1;
    mMusicName = std::string(cue);
}

// 0x821c51c0
void CMusicManager::CrossfadeMusic(float fadeTime, std::string_view cue) {
    if (!mMusicName.empty() && !cue.empty() && mMusicName == cue) return;
    if (mfCrossfadeTime != 0.0f) {
        // A crossfade is still running: finish it at once.
        if (miIncoming != -1 && Playing(miIncoming)) SetVolume(miIncoming, 100.0f);
        if (miMusic != -1 && Playing(miMusic)) Stop(miMusic);
        miMusic = miIncoming;
        miIncoming = -1;
    }
    mfCrossfadeDuration = fadeTime;
    mfCrossfadeTime = fadeTime;
    if (cue.empty()) {
        miIncoming = -1;
    } else {
        CSoundBank* bank = Bank();
        miIncoming = bank ? bank->PlaySound(cue) : -1;
        SetVolume(miIncoming, 0.0f);
    }
    mMusicName = std::string(cue);
}

// 0x821c5370
void CMusicManager::Update(float dt) {
    for (int ch = 0; ch < kNumAmbience; ++ch) {
        if (mfFadeTime[ch] == 0.0f) continue;
        mfFadeTime[ch] -= dt;
        const int id = miAmbience[ch];
        if (mfFadeTime[ch] > 0.0f) {
            if (id != -1) {
                CSoundBank* bank = Bank();
                const float current = bank ? bank->RetVolume(id) * 0.01f : 0.0f;
                SetVolume(id, (current + mfFadeRate[ch] * dt) * 100.0f);
            }
        } else {
            mfFadeTime[ch] = 0.0f;
            if (id != -1) SetVolume(id, mfFadeTarget[ch] * 100.0f);
        }
    }

    if (mfCrossfadeTime == 0.0f) return;
    mfCrossfadeTime -= dt;
    if (mfCrossfadeTime <= 0.0f) {
        mfCrossfadeTime = 0.0f;
        if (miIncoming != -1 && Playing(miIncoming)) SetVolume(miIncoming, 100.0f);
        if (miMusic != -1 && Playing(miMusic)) Stop(miMusic);
        miMusic = miIncoming;
        miIncoming = -1;
        return;
    }
    const float t = mfCrossfadeTime / mfCrossfadeDuration; // 1 -> 0
    if (miIncoming != -1 && Playing(miIncoming)) SetVolume(miIncoming, (1.0f - t) * 100.0f);
    if (miMusic != -1 && Playing(miMusic)) SetVolume(miMusic, t * 100.0f);
}
