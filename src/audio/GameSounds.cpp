#include "audio/GameSounds.h"

#include <array>
#include <cmath>

#include "audio/MusicManager.h"
#include "audio/SoundBank.h"

namespace audio {

namespace {

struct SCue {
    const char* name;
    bool missing;  // in no bank: the retail call finds nothing
};

// Indexed by ESound.
constexpr std::array<SCue, static_cast<size_t>(ESound::Count)> kCues = {{
    {"Back", false},
    {"Product_Option_Indicated", false},
    {"Product_Option_Selected", false},
    {"Product_Option_Selected_Unselectable", false},
    {"Product_Option_Changed", false},
    {"Mode_Select", true},
    {"Upsell", true},
    {"Quick_Play_Shuffle", false},
    {"World_Series_Level_Selected", false},
    {"World_Series_Level_Unlocked", false},
    {"World_Series_Mode_Complete", false},
    {"Challenge_Level_Unlocked", false},
    {"Challenge_Challenge_Selected", false},
    {"Challenge_Mode_Complete", false},
    {"Showdown_Opponent_Selected", false},
    {"Showdown_Mode_Complete", false},
    {"Statistics", false},
    {"Error", false},
    {"End_Turn_Prompt", false},
    {"Player_Quit_04", false},
    {"Play_Paused", false},
    {"Play_Pause", false},
    {"Territory_Created", false},
    {"Territory_Claimed", false},
    {"Territory_Indicated_Selectable", false},
    {"Territory_Down", true},
    {"Territory_Selected_Unselectable", true},
    {"Territory_Selected_01", false},
    {"Territory_Selected_02", false},
    {"Territory_Deselected", false},
    {"Transfer_Initiated", false},
    {"Transfer_Complete", false},
    {"Transfer_Abort", false},
    {"Transfer_Out", false},
    {"Player_Order_01", false},
    {"Player_Order_04", false},
    {"Player_Order_Random", false},
    {"Powerup_Earned", false},
    {"Rampage_Reinforcement", true},
    {"Sudden_Death_Warning_01", false},
    {"Sudden_Death_Warning_02", false},
    {"Sudden_Death_Warning_03", false},
    {"Sudden_Death_Warning_04", false},
    {"Level_Complete_Bronze", false},
    {"Level_Complete_Silver", false},
    {"Level_Complete_Gold", false},
    {"Explosion", false},
    {"Fireball_Explosion", false},
    {"Fireball_Launched", false},
    {"Firework", false},
    {"Chest_Shut", false},
    {"Letter_Attack", false},
    {"Letter_Hit", false},
    {"Blink", true},
    {"Unit_Dead", false},
    {"Whisper_Exit", false},
    {"Speech_Exit", false},
    {"Shout_Exit", false},
    {"Roar_Exit", false},
    {"Play_Pal_Enter", false},
    {"Play_Pal_Exit", false},
    {"Word_Submit_Valid", false},
    {"Word_Submit_Invalid_01", false},
    {"Word_Submit_Invalid_02", true},
    {"Word_Clear", false},
    {"Letter_Shuffle", false},
    {"Letter_Appear", false},
    {"Letter_Indicated", false},
    {"Letter_Selected", false},
    {"Letter_Deleted", false},
    {"Anagram_Reveal", false},
    {"Powerup_Played", false},
    {"Spoils_Added", false},
    {"Rampage_01", false},
    {"Results_Drama", false},
    {"Sudden_Death_Results_Drama", false},
    {"Sudden_Death_Total", false},
    {"Denki", false},
    {"Hurry_Up", false},
    {"Quarrel_Ambience", false},
    {"Quarrel_Ambience_01", true},
    {"Timer_Countdown", false},
    {"Timer_Warning", false},
    {"Timer_Panic", false},
    {"Time_Up", false},
    {"Product_Ambience", false},
    {"Product_Ambience_02", false},
    {"Product_Ambience_03", false},
    {"Product_Ambience_04", false},
    {"Play_Ambience_01", false},
    {"Play_Ambience_02", false},
    {"Play_Ambience_03", false},
    {"Play_Ambience_04", false},
    {"Play_Ambience_Natural_01", false},
    {"Play_Ambience_Natural_02", false},
    {"Play_Ambience_Natural_03", false},
    {"Play_Ambience_Natural_04", false},
    {"Game_Review", false},
    {"Quarrel_Ambience_02", false},
    {"Not_Quarrelling", false},
    {"Fight_Ambience", true},
    {"Loading", false},
    {"QUARREL", false},
    {"Counting_In", false},
    {"HUH", false},
}};

constexpr std::array<const char*, 8> kCharacters = {"Alien", "Caveman", "GI",     "Highlander",
                                                    "Ninja", "Pirate",  "Robot",  "Valkyrie"};

// 0x827e5520: 8 rows of 20 cue names (row pointers at 0x827e5830).
constexpr std::array<std::array<const char*, 20>, 8> kVoiceCues = {{
    {"Alien_Affirmative_01", "Alien_Appreciative_01", "Alien_Confused_01", "Alien_Excited_01", "Alien_Happy_01",
     "Alien_Hurt_01", "Alien_Impressed_01", "Alien_Relieved_01", "Alien_Roar_01", "Alien_Sad_01", "Alien_Say_01",
     "Alien_Shout_01", "Alien_Speechless_01", "Alien_Transferring_01", "Alien_Unimpressed_01", "Alien_Waiting_01",
     "Alien_Whisper_01", "Alien_Attack_01", "Alien_Shuffle_01", "Alien_Disappointed_01"},
    {"Caveman_Affirmative", "Caveman_Appreciative", "Caveman_Confused", "Caveman_Excited", "Caveman_Happy",
     "Caveman_Hurt", "Caveman_Impressed", "Caveman_Relieved", "Caveman_Roar", "Caveman_Sad", "Caveman_Say",
     "Caveman_Shout", "Caveman_Speechless", "Caveman_Transferring", "Caveman_Unimpressed", "Caveman_Waiting",
     "Caveman_Whisper", "Caveman_Attack", "Caveman_Shuffle", "Caveman_Disappointed"},
    {"GI_Affirmative_01", "GI_Appreciative_01", "GI_Confused_01", "GI_Excited_01", "GI_Happy_01", "GI_Hurt_01",
     "GI_Impressed_01", "GI_Relieved_01", "GI_Roar_01", "GI_Sad_01", "GI_Say_01", "GI_Shout_01", "GI_Speechless_01",
     "GI_Transferring_01", "GI_Unimpressed_01", "GI_Waiting_01", "GI_Whisper_01", "GI_Attack_01", "GI_Shuffle_01",
     "GI_Disappointed_01"},
    {"Highlander_Affirmative_01", "Highlander_Appreciative_01", "Highlander_Confused_01", "Highlander_Excited_01",
     "Highlander_Happy_01", "Highlander_Hurt_01", "Highlander_Impressed_01", "Highlander_Relieved_01",
     "Highlander_Roar_01", "Highlander_Sad_01", "Highlander_Say_01", "Highlander_Shout_01",
     "Highlander_Speechless_01", "Highlander_Transferring_01", "Highlander_Unimpressed_01",
     "Highlander_Waiting_01", "Highlander_Whisper_01", "Highlander_Attack_01", "Highlander_Shuffle_01",
     "Highlander_Disappointed_01"},
    {"Ninja_Affirmative_01", "Ninja_Appreciative_01", "Ninja_Confused_01", "Ninja_Excited_01", "Ninja_Happy_01",
     "Ninja_Hurt_01", "Ninja_Impressed_01", "Ninja_Relieved_01", "Ninja_Roar_01", "Ninja_Sad_01", "Ninja_Say_01",
     "Ninja_Shout_01", "Ninja_Speechless_01", "Ninja_Transferring_01", "Ninja_Unimpressed_01", "Ninja_Waiting_01",
     "Ninja_Whisper_01", "Ninja_Attack_01", "Ninja_Shuffle_01", "Ninja_Disappointed_01"},
    {"Pirate_Affirmative_01", "Pirate_Appreciative_01", "Pirate_Confused_01", "Pirate_Excited_01",
     "Pirate_Happy_01", "Pirate_Hurt_01", "Pirate_Impressed_01", "Pirate_Relieved_01", "Pirate_Roar_01",
     "Pirate_Sad_01", "Pirate_Say_01", "Pirate_Shout_01", "Pirate_Speechless_01", "Pirate_Transferring_01",
     "Pirate_Unimpressed_01", "Pirate_Waiting_01", "Pirate_Whisper_01", "Pirate_Attack_01", "Pirate_Shuffle_01",
     "Pirate_Disappointed_01"},
    {"Robot_Affirmative_01", "Robot_Appreciative_01", "Robot_Confused_01", "Robot_Excited_01", "Robot_Happy_01",
     "Robot_Hurt_01", "Robot_Impressed_01", "Robot_Relieved_01", "Robot_Roar_01", "Robot_Sad_01", "Robot_Say_01",
     "Robot_Shout_01", "Robot_Speechless_01", "Robot_Transferring_01", "Robot_Unimpressed_01", "Robot_Waiting_01",
     "Robot_Whisper_01", "Robot_Attack_01", "Robot_Shuffle_01", "Robot_Disappointed_01"},
    {"Valkyrie_Affirmative_01", "Valkyrie_Appreciative_01", "Valkyrie_Confused_01", "Valkyrie_Excited_01",
     "Valkyrie_Happy_01", "Valkyrie_Hurt_01", "Valkyrie_Impressed_01", "Valkyrie_Relieved_01", "Valkyrie_Roar_01",
     "Valkyrie_Sad_01", "Valkyrie_Say_01", "Valkyrie_Shout_01", "Valkyrie_Speechless_01",
     "Valkyrie_Transferring_01", "Valkyrie_Unimpressed_01", "Valkyrie_Waiting_01", "Valkyrie_Whisper_01",
     "Valkyrie_Attack_01", "Valkyrie_Shuffle_01", "Valkyrie_Disappointed_01"},
}};

// 0x827e4550
constexpr std::array<const char*, 8> kPlayPalSpeech = {
    "Play_Pal_Speech_Alien", "Play_Pal_Speech_Caveman", "Play_Pal_Speech_GI",    "Play_Pal_Speech_Highlander",
    "Play_Pal_Speech_Ninja", "Play_Pal_Speech_Pirate",  "Play_Pal_Speech_Robot", "Play_Pal_Speech_Valkyrie"};

// Voice column (+0xc) of the two 32-byte little-guy state tables (0x827e5860 and
// 0x827e6300); 20 = none.
constexpr std::array<uint8_t, kNumLittleGuyStates> kLittleGuyVoiceA = {  // 0x827e586c step 32 int
    3,  20, 20, 20, 20, 1,  20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 15, 20, 20, 0,  20,
    20, 19, 13, 3,  3,  1,  19, 18, 20, 20, 20, 20, 20, 20, 6,  20, 20, 20, 20, 12, 20, 20,
    20, 20, 20, 20, 20, 20, 5,  5,  5,  5,  9,  9,  14, 9,  4,  7,  6,  3,  4,  3,  3,  3,
    3,  7,  7,  20, 20, 20, 20, 20, 20, 3,  3,  20, 20, 20, 20, 20, 0,  0,  0};
constexpr std::array<uint8_t, kNumLittleGuyStates> kLittleGuyVoiceB = {  // 0x827e630c step 32 int
    3,  20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 20, 15, 20, 20, 1,  20,
    20, 19, 13, 20, 3,  1,  19, 18, 2,  14, 0,  4,  6,  6,  6,  20, 20, 20, 20, 12, 16, 10,
    11, 8,  17, 17, 17, 20, 20, 20, 20, 5,  9,  9,  14, 9,  4,  7,  6,  20, 4,  20, 20, 20,
    20, 7,  7,  20, 20, 20, 20, 20, 20, 3,  3,  20, 20, 20, 20, 20, 0,  0,  0};

// Timer_Panic "Pitch" by whole seconds left (stack table built by 0x821c4e0c).
// 0x8200eda4, 0x8200eda8, 0x8200edac, 0x82008d14, 0x82007bdc, 0x820010bc
constexpr std::array<float, 6> kPanicPitch = {3448.0f, 2906.0f, 2364.0f, 1428.0f, 600.0f, 0.0f};
constexpr float kQuarrelAmbiencePitch = 700.0f;  // 0x82006fa0
constexpr float kWarningSeconds = 5.0f;          // 0x82008a48

struct SBinding {
    CGameSounds::BankGetter uiBank;
    CGameSounds::MusicGetter music;
    CGameSounds::BankGetter loadingBank;
};

SBinding& Binding() {
    static SBinding binding;
    return binding;
}

XBJam::CSoundBank* BankFor(ESound sound) {
    SBinding& b = Binding();
    if (RetIsLoadingBankSound(sound)) return b.loadingBank ? b.loadingBank() : nullptr;
    return b.uiBank ? b.uiBank() : nullptr;
}

}  // namespace

const char* RetCueName(ESound sound) {
    const size_t i = static_cast<size_t>(sound);
    return i < kCues.size() ? kCues[i].name : "";
}

bool RetIsMissingFromBanks(ESound sound) {
    const size_t i = static_cast<size_t>(sound);
    return i < kCues.size() && kCues[i].missing;
}

bool RetIsLoadingBankSound(ESound sound) {
    return sound >= ESound::LoadingLoop && sound <= ESound::LoadingHuh;
}

const char* RetCharacterName(ECharacter character) {
    const size_t i = static_cast<size_t>(character);
    return i < kCharacters.size() ? kCharacters[i] : "";
}

const char* RetVoiceCue(ECharacter character, EVoice voice) {
    const size_t c = static_cast<size_t>(character), v = static_cast<size_t>(voice);
    if (c >= kVoiceCues.size() || v >= kVoiceCues[0].size()) return nullptr;
    return kVoiceCues[c][v];
}

const char* RetPlayPalSpeechCue(ECharacter character) {
    const size_t c = static_cast<size_t>(character);
    return c < kPlayPalSpeech.size() ? kPlayPalSpeech[c] : nullptr;
}

// 0x821b1ac0: states 41..45 and 46..48 never voice from the table.
EVoice RetLittleGuyStateVoice(bool alternateTable, int state) {
    if (state < 0 || state >= kNumLittleGuyStates) return EVoice::None;
    if (state >= 41 && state <= 48) return EVoice::None;
    const uint8_t v = alternateTable ? kLittleGuyVoiceB[size_t(state)] : kLittleGuyVoiceA[size_t(state)];
    return v < static_cast<uint8_t>(EVoice::Count) ? static_cast<EVoice>(v) : EVoice::None;
}

// 0x821c2f9c: compares the 8 characters after "Levels/Qn_" with "Paradise",
// then 6 with "Forest", "Jungle", 4 with "Lava".
int RetLevelWorld(std::string_view levelName) {
    const size_t slash = levelName.find_last_of("/\\");
    std::string_view name = slash == std::string_view::npos ? levelName : levelName.substr(slash + 1);
    if (name.size() < 3) return -1;
    name.remove_prefix(3);  // "Qn_"
    constexpr std::array<std::string_view, 4> kWorlds = {"Paradise", "Forest", "Jungle", "Lava"};
    for (size_t i = 0; i < kWorlds.size(); ++i)
        if (name.substr(0, kWorlds[i].size()) == kWorlds[i]) return static_cast<int>(i);
    return -1;
}

// 0x8218e5f8: a counted switch on the world (0 -> _01, 1 -> _03, 2 -> _02,
// 3 -> _04); any other value plays nothing.
SLevelAmbience RetLevelAmbience(int world) {
    switch (world) {
    case 0: return {ESound::PlayAmbience01, ESound::PlayAmbienceNatural01};
    case 1: return {ESound::PlayAmbience03, ESound::PlayAmbienceNatural03};
    case 2: return {ESound::PlayAmbience02, ESound::PlayAmbienceNatural02};
    case 3: return {ESound::PlayAmbience04, ESound::PlayAmbienceNatural04};
    default: return {ESound::Count, ESound::Count};
    }
}

ESound RetQuarrelMusic(bool quarrelling, bool localMultiplayer, bool alternate) {
    if (!quarrelling) return ESound::NotQuarrelling;
    if (localMultiplayer || alternate) return ESound::QuarrelAmbience02;
    // KEEP(quarrel-music): retail asks for Quarrel_Ambience_01, which is in no bank, so
    // single-player quarrels are silent. Squabble plays Quarrel_Ambience (the
    // same Game wave 34) instead, as the owner chose.
    return ESound::QuarrelAmbience;
}

ESound RetSuddenDeathWarning(int index) {
    if (index < 0) index = 0;
    if (index > 3) index = 3;
    return static_cast<ESound>(static_cast<int>(ESound::SuddenDeathWarning01) + index);
}

// ---------------------------------------------------------------- CTimerSounds

CTimerSounds::CTimerSounds(SOptions options) : mOptions(options) {
    mSink = [](ESound sound, int action, float value) {
        switch (action) {
        case kPlay: CGameSounds::Play(sound); break;
        case kStop: CGameSounds::Stop(sound, true); break;
        case kSetPitch: CGameSounds::SetPitch(sound, value); break;
        default: break;
        }
    };
}

void CTimerSounds::Emit(ESound sound, int action, float value) {
    if (mSink) mSink(sound, action, value);
}

void CTimerSounds::StopAll() {
    Emit(ESound::TimerCountdown, kStop);
    Emit(ESound::TimerWarning, kStop);
    Emit(ESound::TimerPanic, kStop);
}

void CTimerSounds::Reset(float timeLeft, float total) {
    meState = EState::Idle;
    mbFast = false;
    mfTime = timeLeft;
    mfTotal = total > 0.0f ? total : timeLeft;
    StopAll();
}

void CTimerSounds::Start(bool fast) {
    if (meState != EState::Idle && (mOptions.quarrelTimer || meState != EState::Stopped)) return;
    if (fast) mbFast = true;
    meState = mbFast ? EState::Fast : EState::Running;
    if (mOptions.localPlayer) Emit(ESound::TimerCountdown, kPlay);
}

// 0x821c4248
void CTimerSounds::SpeedUp() {
    if (meState != EState::Running) return;
    meState = EState::Fast;
    mbFast = true;
}

// 0x821e90e0
void CTimerSounds::AddTime(float seconds) {
    mfTime += seconds;
    meState = EState::Fast;
    mbFast = true;
}

void CTimerSounds::Stop() {
    // 0x821e9058: a quarrel's time that is up stays up.
    if (mOptions.quarrelTimer && meState != EState::Running && meState != EState::Fast) return;
    meState = EState::Stopped;
    StopAll();
}

void CTimerSounds::TimeIsUp() {
    meState = EState::TimeUp;
    StopAll();
    if (mOptions.localPlayer) Emit(ESound::TimeUp, kPlay);
}

void CTimerSounds::Update(float dt) {
    const bool fast = meState == EState::Fast;
    if (!fast && meState != EState::Running) return;

    const int before = static_cast<int>(mfTime);
    mfTime -= fast ? dt * mOptions.fastRate : dt;
    if (fast && !mOptions.quarrelTimer) {
        if (mfTime <= 0.0f) TimeIsUp();
        return;
    }
    const auto ticks = [&] {
        const int now = static_cast<int>(mfTime);
        if (now == before) return;
        if (now == 5) {
            Emit(ESound::TimerCountdown, kStop);
            Emit(ESound::TimerWarning, kPlay);
        }
        if (static_cast<float>(now) <= kWarningSeconds && now >= 0) {
            Emit(ESound::TimerPanic, kPlay);
            Emit(ESound::TimerPanic, kSetPitch, kPanicPitch[size_t(now)]);
        }
    };
    if (mOptions.quarrelTimer) {
        // 0x821e9a84: time up first, then the ambience pitch, then the ticks.
        if (mfTime <= 0.0f) {
            mfTime = 0.0f;
            TimeIsUp();
        }
        if (!fast && mfTotal > 0.0f)
            Emit(ESound::QuarrelAmbience, kSetPitch, (1.0f - mfTime / mfTotal) * kQuarrelAmbiencePitch);
        if (mOptions.localPlayer) ticks();
        return;
    }
    // 0x821c4d64: the ticks, then time up.
    ticks();
    if (mfTime <= 0.0f) TimeIsUp();
}

// ----------------------------------------------------------------- CGameSounds

void CGameSounds::Bind(BankGetter uiBank, MusicGetter music, BankGetter loadingBank) {
    Binding() = {std::move(uiBank), std::move(music), std::move(loadingBank)};
}

void CGameSounds::Unbind() { Binding() = {}; }

XBJam::CSoundBank* CGameSounds::RetBank() { return BankFor(ESound::Back); }

CMusicManager* CGameSounds::RetMusic() {
    SBinding& b = Binding();
    return b.music ? b.music() : nullptr;
}

int CGameSounds::Play(ESound sound) {
    XBJam::CSoundBank* bank = BankFor(sound);
    return bank ? bank->PlaySound(RetCueName(sound)) : -1;
}

int CGameSounds::Play(std::string_view cue) {
    XBJam::CSoundBank* bank = RetBank();
    return bank && !cue.empty() ? bank->PlaySound(cue) : -1;
}

void CGameSounds::Stop(ESound sound, bool immediate) {
    if (XBJam::CSoundBank* bank = BankFor(sound)) bank->StopSound(RetCueName(sound), immediate);
}

bool CGameSounds::IsPlaying(ESound sound) {
    XBJam::CSoundBank* bank = BankFor(sound);
    return bank && bank->RetIsPlaying(RetCueName(sound));
}

void CGameSounds::SetVolume(ESound sound, float volume) {
    if (XBJam::CSoundBank* bank = BankFor(sound)) bank->SetVolume(RetCueName(sound), volume);
}

void CGameSounds::SetPitch(ESound sound, float pitch) {
    if (XBJam::CSoundBank* bank = BankFor(sound)) bank->SetPitch(RetCueName(sound), pitch);
}

int CGameSounds::PlayVoice(ECharacter character, EVoice voice) {
    const char* cue = RetVoiceCue(character, voice);
    return cue ? Play(std::string_view(cue)) : -1;
}

int CGameSounds::PlayPlayPalSpeech(ECharacter character) {
    const char* cue = RetPlayPalSpeechCue(character);
    return cue ? Play(std::string_view(cue)) : -1;
}

void CGameSounds::StopPlayPalSpeech(ECharacter character) {
    const char* cue = RetPlayPalSpeechCue(character);
    XBJam::CSoundBank* bank = RetBank();
    if (cue && bank && bank->RetIsPlaying(cue)) bank->StopSound(cue, true);  // 0x821d1c34 / 0x821d1c60
}

void CGameSounds::CrossfadeMusic(float fadeTime, ESound music) { CrossfadeMusic(fadeTime, RetCueName(music)); }

void CGameSounds::CrossfadeMusic(float fadeTime, std::string_view cue) {
    if (CMusicManager* m = RetMusic()) m->CrossfadeMusic(fadeTime, cue);
}

void CGameSounds::PlayMusicNow(ESound music) {
    if (CMusicManager* m = RetMusic()) m->PlayMusicNow(RetCueName(music));
}

void CGameSounds::StopMusic() {
    if (CMusicManager* m = RetMusic()) m->StopMusic();
}

void CGameSounds::StartLevelAmbience(int world) {
    CMusicManager* m = RetMusic();
    if (!m) return;
    const SLevelAmbience a = RetLevelAmbience(world);
    if (a.ambience != ESound::Count) {
        m->PlayAmbience(0, RetCueName(a.ambience));
        m->PlayAmbience(1, RetCueName(a.natural));
    }
    m->SetAmbienceVolume(kLevelAmbienceVolume, 0);
    m->SetAmbienceVolume(kNaturalAmbienceVolume, 1);
}

void CGameSounds::FadeAmbience(float target, float duration, int channel) {
    if (CMusicManager* m = RetMusic()) m->FadeAmbience(target, duration, channel);
}

void CGameSounds::SetAmbienceVolume(float volume, int channel) {
    if (CMusicManager* m = RetMusic()) m->SetAmbienceVolume(volume, channel);
}

void CGameSounds::PlayAmbience(int channel, ESound cue) {
    if (CMusicManager* m = RetMusic()) m->PlayAmbience(channel, RetCueName(cue));
}

void CGameSounds::StopAmbience() {
    if (CMusicManager* m = RetMusic()) {
        m->StopAmbience(0);
        m->StopAmbience(1);
    }
}

void CGameSounds::ReturnAmbience() { FadeAmbience(1.0f, 1.0f, 0); }

void CGameSounds::OnGamePaused(bool paused) {
    if (paused) {
        Play(ESound::PlayPaused);
        Play(ESound::PlayPause);
    } else {
        Stop(ESound::PlayPause, true);
    }
}

}  // namespace audio
