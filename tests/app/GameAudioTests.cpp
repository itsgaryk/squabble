// CGameAudio (DECOMP-61): the ambience and cues of CGame state changes, on a
// synthetic sound bank. No game data.
#include "support/Check.h"

#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "app/GameAudio.h"
#include "audio/GameSounds.h"
#include "audio/Mixer.h"
#include "audio/MusicManager.h"
#include "audio/SoundBank.h"
#include "audio/WaveData.h"
#include "audio/XactData.h"
#include "audio/XactEngine.h"

namespace {

using audio::CGameSounds;
using game::EGameState;

struct SBankFixture {
    audio::Mixer mixer{48000};
    std::unique_ptr<audio::xact::Engine> engine;
    std::unique_ptr<XBJam::CSoundBank> bank;
    std::unique_ptr<CMusicManager> music;

    SBankFixture() {
        std::string error;
        auto gs = audio::xact::ParseGlobalSettings(R"({"format":"squabble-xact-globals","version":1,
 "categories":[{"name":"Global","parent":-1,"volume_db":0,"instance_limit":255}],
 "variables":[{"name":"Volume","cue_instance":true,"initial":100,"min":0,"max":100}],"rpcs":[]})",
                                                   &error);
        CHECK(gs.has_value());
        engine = std::make_unique<audio::xact::Engine>(mixer, *gs);
        auto waves = std::make_shared<audio::xact::WaveBankData>();
        waves->name = "W";
        waves->waves = {audio::WaveData::FromPcm(std::vector<int16_t>(4800, 1000), 1, 48000, "dc")};
        engine->AddWaveBank(waves);
        std::string json = R"({"format":"squabble-xact-soundbank","version":1,"name":"UI","wave_banks":["W"],"cues":[)";
        for (int i = 0; i < int(audio::ESound::Count); ++i)
            json += (i ? "," : "") + std::string(R"({"name":")") + audio::RetCueName(audio::ESound(i)) + R"(","sound":0})";
        json += R"(],"sounds":[{"category":0,"volume_db":0,"pitch_cents":0,"priority":0,"tracks":[{"volume_db":0,
          "events":[{"type":"play_wave","timestamp_ms":0,"loop_count":255,"waves":[{"bank":0,"index":0}]}]}]}]})";
        auto data = audio::xact::ParseSoundBank(json, &error);
        CHECK(data != nullptr);
        bank = std::make_unique<XBJam::CSoundBank>(engine->CreateSoundBank(data));
        music = std::make_unique<CMusicManager>([this] { return bank.get(); });
        CGameSounds::Bind([this] { return bank.get(); }, [this] { return music.get(); });
    }
    ~SBankFixture() { CGameSounds::Unbind(); }

    float AmbienceVolume(int channel) const { return bank->RetVolume(music->RetAmbienceID(channel)); }
    void Run(float seconds) {
        for (int i = 0; i < int(seconds * 60 + 0.5f); ++i) {
            music->Update(1.0f / 60);
            engine->DoWork(1.0 / 60);
            bank->Update();
        }
    }
};

bool Near(float a, float b) { return std::fabs(a - b) < 0.5f; }

}  // namespace

TEST(GameAudioFollowsStateChanges) {
    SBankFixture f;
    game::CGame game;
    const int world = audio::RetLevelWorld("Q3_Lava_2Player");
    auto change = [&](EGameState from, EGameState to) { app::CGameAudio::OnStateChange(game, from, to, world); };

    change(EGameState::WaitForGameStart, EGameState::StartGame);
    CHECK(f.bank->RetIsPlaying("Play_Ambience_04"));
    CHECK(f.bank->RetIsPlaying("Play_Ambience_Natural_04"));
    CHECK(Near(f.AmbienceVolume(0), 25));
    CHECK(Near(f.AmbienceVolume(1), 50));

    change(EGameState::StartTurn, EGameState::Reinforcements);  // exit StartTurn: up to 1, then enter: 0.5
    f.Run(1.1f);
    CHECK(Near(f.AmbienceVolume(0), 50));

    change(EGameState::PrepareForQuarrel, EGameState::Quarrel);
    f.Run(1.1f);
    CHECK(Near(f.AmbienceVolume(0), 0));
    change(EGameState::Quarrel, EGameState::RampageEnded);
    f.Run(1.1f);
    CHECK(Near(f.AmbienceVolume(0), 0));  // until the ceremony returns it
    CGameSounds::ReturnAmbience();
    f.Run(1.1f);
    CHECK(Near(f.AmbienceVolume(0), 100));

    // No local player stuck: no end-of-turn prompt.
    change(EGameState::EndTurn, EGameState::SelectingTerritory);
    CHECK(!f.bank->RetIsPlaying("End_Turn_Prompt"));

    change(EGameState::GameReviewSync, EGameState::GameReview);
    CHECK(f.bank->RetIsPlaying("Game_Review"));
    CHECK(!f.bank->RetIsPlaying("Play_Ambience_04"));  // channel 0 replaced
    change(EGameState::Finished, EGameState::PlayerLeft);
    CHECK(f.bank->RetIsPlaying("Player_Quit_04"));

    app::CGameAudio::OnGameEnded();
    f.Run(0.1f);
    CHECK(!f.bank->RetIsPlaying("Game_Review"));
    CHECK(!f.bank->RetIsPlaying("Play_Ambience_Natural_04"));
}

TEST(GameAudioAttachesToTheGame) {
    SBankFixture f;
    game::CGame game;
    app::CGameAudio::Attach(game, "Q0_Paradise_4Player");
    game.StartGame();  // the listener sees WaitForGameStart -> StartGame
    CHECK(game.RetState() == EGameState::StartGame);
    CHECK(f.bank->RetIsPlaying("Play_Ambience_01"));
    CHECK(f.bank->RetIsPlaying("Play_Ambience_Natural_01"));
}

TEST(GameAudioStopsFrontEndMusicWhenAMatchLoads) {
    SBankFixture f;
    CGameSounds::CrossfadeMusic(0.5f, "Product_Ambience");
    f.Run(1.0f);
    CHECK(f.bank->RetIsPlaying("Product_Ambience"));
    game::CGame game;
    app::CGameAudio::Attach(game, "Q0_Paradise_4Player");
    f.Run(1.2f);
    CHECK(!f.bank->RetIsPlaying("Product_Ambience"));
    // Returning to a menu scene starts it again.
    CGameSounds::CrossfadeMusic(1.0f, "Product_Ambience");
    f.Run(0.1f);
    CHECK(f.bank->RetIsPlaying("Product_Ambience"));
}
