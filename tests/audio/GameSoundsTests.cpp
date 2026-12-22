// Game sound events (DECOMP-61): the cue tables, CTimerSounds and the
// CGameSounds facade on a synthetic bank. RealCueNames checks every name
// against the imported banks when SQUABBLE_ASSETS is set.
#include "support/Check.h"

#include "audio/AudioManager.h"
#include "audio/GameSounds.h"
#include "audio/Mixer.h"
#include "audio/MusicManager.h"
#include "audio/SoundBank.h"
#include "audio/WaveData.h"
#include "audio/XactData.h"
#include "audio/XactEngine.h"
#include "engine/File.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace {

using audio::CGameSounds;
using audio::CTimerSounds;
using audio::ECharacter;
using audio::ESound;
using audio::EVoice;

const char* kSettings = R"({"format":"squabble-xact-globals","version":1,
 "categories":[{"name":"Global","parent":-1,"volume_db":0,"instance_limit":255},
               {"name":"Default","parent":0,"volume_db":0,"instance_limit":255},
               {"name":"Music","parent":0,"volume_db":0,"instance_limit":255}],
 "variables":[{"name":"Volume","cue_instance":true,"initial":100,"min":0,"max":100},
              {"name":"Pitch","cue_instance":true,"initial":0,"min":-10000,"max":10000}],
 "rpcs":[{"code":224,"variable":0,"parameter":"volume","points":[{"x":0,"y":-4000,"curve":"linear"},{"x":100,"y":0,"curve":"linear"}]},
         {"code":247,"variable":1,"parameter":"pitch","points":[{"x":-10000,"y":-1200,"curve":"linear"},{"x":10000,"y":1200,"curve":"linear"}]}]})";

// A bank whose cues carry the given names; every cue loops a 1 kHz tone.
std::string BankWith(const std::vector<std::string>& names) {
    std::string s = R"({"format":"squabble-xact-soundbank","version":1,"name":"UI","wave_banks":["W"],"cues":[)";
    for (size_t i = 0; i < names.size(); ++i)
        s += (i ? "," : "") + std::string(R"({"name":")") + names[i] + R"(","sound":0})";
    s += R"(],"sounds":[{"category":1,"volume_db":0,"pitch_cents":0,"priority":0,"rpcs":[224,247],
      "tracks":[{"volume_db":0,"events":[{"type":"play_wave","timestamp_ms":0,"loop_count":255,"waves":[{"bank":0,"index":0}]}]}]}]})";
    return s;
}

struct Fixture {
    audio::Mixer mixer{48000};
    std::unique_ptr<audio::xact::Engine> engine;
    std::unique_ptr<XBJam::CSoundBank> bank;
    std::unique_ptr<CMusicManager> music;

    explicit Fixture(const std::vector<std::string>& names) {
        std::string error;
        auto gs = audio::xact::ParseGlobalSettings(kSettings, &error);
        CHECK(gs.has_value());
        engine = std::make_unique<audio::xact::Engine>(mixer, *gs);
        auto waves = std::make_shared<audio::xact::WaveBankData>();
        waves->name = "W";
        std::vector<int16_t> pcm(4800);
        for (size_t i = 0; i < pcm.size(); ++i) pcm[i] = int16_t(std::lround(std::sin(i * 2 * 3.14159265 / 48) * 8000));
        waves->waves = {audio::WaveData::FromPcm(pcm, 1, 48000, "tone")};
        engine->AddWaveBank(waves);
        auto data = audio::xact::ParseSoundBank(BankWith(names), &error);
        CHECK(data != nullptr);
        bank = std::make_unique<XBJam::CSoundBank>(engine->CreateSoundBank(data));
        music = std::make_unique<CMusicManager>([this] { return bank.get(); });
        CGameSounds::Bind([this] { return bank.get(); }, [this] { return music.get(); });
    }
    ~Fixture() { CGameSounds::Unbind(); }
    // Stopped cues leave the bank's list on its next Update.
    void Settle() {
        engine->DoWork(1.0 / 60);
        bank->Update();
    }
};

std::vector<std::string> AllFixedNames() {
    std::vector<std::string> names;
    for (int i = 0; i < int(ESound::Count); ++i) names.push_back(audio::RetCueName(ESound(i)));
    return names;
}

TEST(GameSoundNamesAreUniqueAndFilled) {
    std::set<std::string> seen;
    for (int i = 0; i < int(ESound::Count); ++i) {
        const std::string name = audio::RetCueName(ESound(i));
        CHECK(!name.empty());
        CHECK(seen.insert(name).second);
    }
    CHECK_EQ(std::string(audio::RetCueName(ESound::TimerPanic)), std::string("Timer_Panic"));
    CHECK(audio::RetIsMissingFromBanks(ESound::ModeSelect));
    CHECK(!audio::RetIsMissingFromBanks(ESound::ProductAmbience));
    CHECK(audio::RetIsLoadingBankSound(ESound::LoadingCountingIn));
    CHECK(!audio::RetIsLoadingBankSound(ESound::TimeUp));
}

TEST(CharacterCueTables) {
    CHECK_EQ(std::string(audio::RetVoiceCue(ECharacter::Alien, EVoice::Affirmative)), std::string("Alien_Affirmative_01"));
    CHECK_EQ(std::string(audio::RetVoiceCue(ECharacter::Caveman, EVoice::Roar)), std::string("Caveman_Roar"));
    CHECK_EQ(std::string(audio::RetVoiceCue(ECharacter::Valkyrie, EVoice::Disappointed)),
             std::string("Valkyrie_Disappointed_01"));
    CHECK(audio::RetVoiceCue(ECharacter::Alien, EVoice::None) == nullptr);
    CHECK_EQ(std::string(audio::RetPlayPalSpeechCue(ECharacter::GI)), std::string("Play_Pal_Speech_GI"));
    // State 0 says "Excited" in both tables; 17 "Waiting"; 41..48 never voice here.
    CHECK(audio::RetLittleGuyStateVoice(false, 0) == EVoice::Excited);
    CHECK(audio::RetLittleGuyStateVoice(true, 17) == EVoice::Waiting);
    CHECK(audio::RetLittleGuyStateVoice(true, 43) == EVoice::None);
    CHECK(audio::RetLittleGuyStateVoice(true, 32) == EVoice::Affirmative);
    CHECK(audio::RetLittleGuyStateVoice(false, 32) == EVoice::None);
    CHECK(audio::RetLittleGuyStateVoice(false, 200) == EVoice::None);
}

TEST(LevelWorldAndAmbience) {
    CHECK_EQ(audio::RetLevelWorld("Q0_Paradise_2Player"), 0);
    CHECK_EQ(audio::RetLevelWorld("Levels/Q1_Forest_4Player.txt"), 1);
    CHECK_EQ(audio::RetLevelWorld("Q2_Jungle_3Player"), 2);
    CHECK_EQ(audio::RetLevelWorld("Q3_Lava_2Player"), 3);
    CHECK_EQ(audio::RetLevelWorld("Tutorial"), -1);
    // The switch order of 0x8218e5f8: Forest plays _03, Jungle _02.
    CHECK(audio::RetLevelAmbience(1).ambience == ESound::PlayAmbience03);
    CHECK(audio::RetLevelAmbience(2).natural == ESound::PlayAmbienceNatural02);
    CHECK(audio::RetLevelAmbience(7).ambience == ESound::Count);
    CHECK(audio::RetQuarrelMusic(false, false, false) == ESound::NotQuarrelling);
    CHECK(audio::RetQuarrelMusic(true, true, false) == ESound::QuarrelAmbience02);
    CHECK(audio::RetQuarrelMusic(true, false, false) == ESound::QuarrelAmbience);
    CHECK(audio::RetSuddenDeathWarning(2) == ESound::SuddenDeathWarning03);
}

struct SRecorded {
    ESound sound;
    int action;
    float value;
};

TEST(TurnTimerTicks) {
    std::vector<SRecorded> log;
    CTimerSounds timer;
    timer.SetSink([&](ESound s, int a, float v) { log.push_back({s, a, v}); });
    timer.Reset(30.99f);
    CHECK_EQ(log.size(), size_t(3));  // the three loops are stopped
    log.clear();
    timer.Start();
    CHECK(timer.RetState() == CTimerSounds::EState::Running);
    CHECK(log.size() == 1 && log[0].sound == ESound::TimerCountdown && log[0].action == CTimerSounds::kPlay);
    timer.Start();  // already running: nothing
    CHECK_EQ(log.size(), size_t(1));
    log.clear();
    // Run down to 6.x s: no ticks yet.
    while (timer.RetTimeLeft() > 6.5f) timer.Update(0.1f);
    CHECK(log.empty());
    // Crossing into 5 s: countdown stops, warning plays, first panic tick at pitch 0.
    while (timer.RetTimeLeft() >= 6.0f) timer.Update(0.1f);
    CHECK_EQ(log.size(), size_t(4));
    CHECK(log[0].sound == ESound::TimerCountdown && log[0].action == CTimerSounds::kStop);
    CHECK(log[1].sound == ESound::TimerWarning && log[1].action == CTimerSounds::kPlay);
    CHECK(log[2].sound == ESound::TimerPanic && log[2].action == CTimerSounds::kPlay);
    CHECK(log[3].action == CTimerSounds::kSetPitch && log[3].value == 0.0f);
    log.clear();
    while (timer.RetState() == CTimerSounds::EState::Running) timer.Update(0.1f);
    CHECK(timer.RetState() == CTimerSounds::EState::TimeUp);
    // Four more ticks (4..1 s, pitches rising), the tick at 0, then time up.
    std::vector<float> pitches;
    for (const auto& r : log)
        if (r.action == CTimerSounds::kSetPitch) pitches.push_back(r.value);
    CHECK_EQ(pitches.size(), size_t(5));
    if (pitches.size() == 5) {
        CHECK(pitches[0] == 600.0f && pitches[3] == 2906.0f && pitches[4] == 3448.0f);
    }
    CHECK(log.back().sound == ESound::TimeUp && log.back().action == CTimerSounds::kPlay);
}

TEST(TimerFastAndStop) {
    std::vector<SRecorded> log;
    CTimerSounds timer;
    timer.SetSink([&](ESound s, int a, float v) { log.push_back({s, a, v}); });
    timer.Reset(30.99f);
    timer.Start();
    timer.Update(1.0f);
    timer.SpeedUp();
    CHECK(timer.RetState() == CTimerSounds::EState::Fast);
    log.clear();
    timer.Update(5.0f);  // 30 s of timer at 6x: time is up, no ticks on the way
    CHECK(timer.RetState() == CTimerSounds::EState::TimeUp);
    CHECK_EQ(log.size(), size_t(4));
    CHECK(log.back().sound == ESound::TimeUp);

    timer.Reset(10.0f);
    timer.Start();
    timer.Stop();
    CHECK(timer.RetState() == CTimerSounds::EState::Stopped);
    timer.Start();  // a stopped timer can restart
    CHECK(timer.RetState() == CTimerSounds::EState::Running);
}

TEST(QuarrelTimerRaisesAmbiencePitch) {
    std::vector<SRecorded> log;
    CTimerSounds::SOptions o;
    o.quarrelTimer = true;
    o.localPlayer = false;  // an onlooker: no ticks, no Time_Up
    CTimerSounds timer(o);
    timer.SetSink([&](ESound s, int a, float v) { log.push_back({s, a, v}); });
    timer.Reset(20.0f);
    timer.Start();
    log.clear();
    timer.Update(10.0f);
    CHECK(log.size() == 1 && log[0].sound == ESound::QuarrelAmbience && std::fabs(log[0].value - 350.0f) < 1e-3f);
    log.clear();
    timer.Update(15.0f);
    CHECK(timer.RetState() == CTimerSounds::EState::TimeUp);
    for (const auto& r : log) CHECK(r.action != CTimerSounds::kPlay);  // the loops are only stopped
    // Told that time is up, an onlooker gets a moment more.
    timer.AddTime(1.5f);
    CHECK(timer.RetState() == CTimerSounds::EState::Fast && timer.RetTimeLeft() == 1.5f);
}

// The local player hears the last seconds of a quarrel also when the timer runs fast.
TEST(QuarrelTimerTicksWhenFast) {
    std::vector<SRecorded> log;
    CTimerSounds::SOptions o;
    o.quarrelTimer = true;
    o.fastRate = 1.5f;
    CTimerSounds timer(o);
    timer.SetSink([&](ESound s, int a, float v) { log.push_back({s, a, v}); });
    timer.Reset(6.5f);
    timer.Start();
    timer.SpeedUp();
    log.clear();
    timer.Update(0.5f);  // 5.75
    CHECK_EQ(log.size(), size_t(4));
    CHECK(log[1].sound == ESound::TimerWarning && log[1].action == CTimerSounds::kPlay);
}

TEST(GameSoundsFacadePlaysOnBoundBank) {
    // Unbound: everything is a no-op.
    CHECK_EQ(CGameSounds::Play(ESound::Back), -1);
    CGameSounds::FadeAmbience(1.0f, 1.0f, 0);
    {
        Fixture f(AllFixedNames());
        const int id = CGameSounds::Play(ESound::Back);
        CHECK(id >= 0);
        CHECK(CGameSounds::IsPlaying(ESound::Back));
        CGameSounds::SetVolume(ESound::Back, 40.0f);
        CHECK(std::fabs(f.bank->RetVolume(id) - 40.0f) < 1e-4f);
        CGameSounds::Stop(ESound::Back);
        f.Settle();
        CHECK(!CGameSounds::IsPlaying(ESound::Back));
        // Loading-bank cues need the loading bank, which this binding lacks.
        CHECK_EQ(CGameSounds::Play(ESound::LoadingHuh), -1);

        CGameSounds::StartLevelAmbience(2);  // Jungle
        CHECK(f.bank->RetIsPlaying("Play_Ambience_02"));
        CHECK(f.bank->RetIsPlaying("Play_Ambience_Natural_02"));
        CHECK(std::fabs(f.bank->RetVolume(f.music->RetAmbienceID(0)) - 25.0f) < 1e-3f);
        CHECK(std::fabs(f.bank->RetVolume(f.music->RetAmbienceID(1)) - 50.0f) < 1e-3f);
        CGameSounds::ReturnAmbience();
        for (int i = 0; i < 61; ++i) f.music->Update(1.0f / 60);
        CHECK(std::fabs(f.bank->RetVolume(f.music->RetAmbienceID(0)) - 100.0f) < 1e-3f);
        CGameSounds::StopAmbience();
        CHECK(!f.bank->RetIsPlaying("Play_Ambience_02"));

        CGameSounds::CrossfadeMusic(1.0f, ESound::ProductAmbience);
        CHECK_EQ(f.music->RetMusicName(), std::string("Product_Ambience"));
        CGameSounds::OnGamePaused(true);
        CHECK(f.bank->RetIsPlaying("Play_Pause") && f.bank->RetIsPlaying("Play_Paused"));
        CGameSounds::OnGamePaused(false);
        f.Settle();
        CHECK(!f.bank->RetIsPlaying("Play_Pause"));
        CHECK(CGameSounds::PlayVoice(ECharacter::Ninja, EVoice::Happy) == -1);  // not in this bank
    }
    CHECK(CGameSounds::RetBank() == nullptr);
}

// Real imported banks (skipped unless SQUABBLE_ASSETS is set): every cue name
// the game code uses resolves, except the ones the retail code asks for in
// vain (RetIsMissingFromBanks), the *_Shuffle voices and GI_Disappointed_01.
TEST(RealCueNames) {
    const char* assets = std::getenv("SQUABBLE_ASSETS");
    if (!assets || !std::filesystem::exists(std::filesystem::path(assets) / "Audio/UI.xsb.json")) {
        std::puts("skip RealCueNames: SQUABBLE_ASSETS not set or not imported");
        return;
    }
    XBJam::CFile::SetAssetRoot(assets);
    {
        XBJam::CAudioManager::SOptions options;
        options.openDevice = false;
        XBJam::CAudioManager am("Audio/quarrel.xgs", options);
        std::set<std::string> ui, loading;
        for (const auto& c : am.RetSoundBank("Audio/UI.xsb")->RetBank()->Data().cues) ui.insert(c.name);
        for (const auto& c : am.RetSoundBank("Audio/Loading.xsb")->RetBank()->Data().cues) loading.insert(c.name);
        int missing = 0;
        for (int i = 0; i < int(ESound::Count); ++i) {
            const ESound s = ESound(i);
            const bool found = (audio::RetIsLoadingBankSound(s) ? loading : ui).count(audio::RetCueName(s)) != 0;
            if (!found) {
                std::printf("  not in any bank: %s\n", audio::RetCueName(s));
                ++missing;
            }
            CHECK_EQ(found, !audio::RetIsMissingFromBanks(s));
        }
        for (int c = 0; c < int(ECharacter::Count); ++c) {
            CHECK(ui.count(audio::RetPlayPalSpeechCue(ECharacter(c))) == 1);
            for (int v = 0; v < int(EVoice::Count); ++v) {
                const bool found = ui.count(audio::RetVoiceCue(ECharacter(c), EVoice(v))) != 0;
                // The table asks for GI_Disappointed_01; the bank has GI_Disappointed.
                const bool retailMiss = EVoice(v) == EVoice::Shuffle ||
                                        (ECharacter(c) == ECharacter::GI && EVoice(v) == EVoice::Disappointed);
                CHECK_EQ(found, !retailMiss);
            }
        }
        std::printf("RealCueNames: %d fixed cues, %d missing as in retail\n", int(ESound::Count), missing);
    }
    XBJam::CFile::SetAssetRoot({});
}

}  // namespace
