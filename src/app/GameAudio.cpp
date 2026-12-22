#include "app/GameAudio.h"

#include <string>

#include "app/MatchState.h"
#include "audio/GameSounds.h"

namespace app {

using audio::CGameSounds;
using audio::ESound;
using game::EGameState;

namespace {
constexpr float kFadeTime = 1.0f;  // 0x82001584

// EnterState(SelectingTerritory) 0x8218fb5c: the current player is the local
// human (CPlayer vtable +0x10), CMap reports nothing left to move, and the
// match is not in challenge mode (0x8284b6d8).
bool EndTurnPromptDue(const game::CGame& game) {
    const int current = game.RetCurrentPlayer();
    return current != game::kNoOwner && current == game.RetOptions().iLocalOwner &&
           game.RetMap().IsTurnOver(current) && !game.RetIsChallengeMode();
}

bool LocalFights(const game::CGame& game) {
    const int local = game.RetOptions().iLocalOwner;
    return local != game::kNoOwner && (game.RetCurrentPlayer() == local || game.RetDefender() == local);
}
}  // namespace

void CGameAudio::Attach(game::CGame& game, std::string_view levelName) {
    const int world = audio::RetLevelWorld(levelName);
    // The front-end music (Product_Ambience) must not play under the level
    // ambience: fade it out as the match loads. The menu scenes restart it
    // on TRANSITION_TO/BACKTO when the player returns.
    CGameSounds::CrossfadeMusic(1.0f, std::string_view{});
    game.SetStateListener([world](const game::CGame& g, EGameState eFrom, EGameState eTo) {
        OnStateChange(g, eFrom, eTo, world);
    });
}

void CGameAudio::OnStateChange(const game::CGame& game, EGameState eFrom, EGameState eTo, int world) {
    // ExitCurrentState (0x82192160) of the state being left.
    switch (eFrom) {
    case EGameState::Quarrel:  // 0x821928a0; otherwise the ceremony brings it back (Quarrel.ReturnAmbience)
        if (game.RetIsChallengeOver()) CGameSounds::FadeAmbience(0.5f, kFadeTime, 0);
        break;
    case EGameState::StartTurn:       // 0x82192404
    case EGameState::PlayerWipedOut:  // 0x82192a04
        CGameSounds::FadeAmbience(1.0f, kFadeTime, 0);
        break;
    case EGameState::SelectingTerritory:  // 0x821924a0
        CGameSounds::Stop(ESound::EndTurnPrompt, true);
        break;
    default:
        break;
    }

    // EnterState (0x8218e4a8) of the new one.
    switch (eTo) {
    case EGameState::StartGame:  // 0x8218e5cc
        CGameSounds::StartLevelAmbience(world);
        break;
    case EGameState::SuddenDeathCeremony:  // 0x8218ebf0
        CGameSounds::FadeAmbience(0.0f, kFadeTime, 0);
        break;
    case EGameState::SuddenDeath:     // 0x8218ecfc
    case EGameState::Reinforcements:  // 0x8218f7f4
    case EGameState::PlayerWipedOut:  // 0x821905f0
    case EGameState::GameOver:        // 0x82190e58
        CGameSounds::FadeAmbience(0.5f, kFadeTime, 0);
        break;
    case EGameState::SelectingTerritory:  // 0x8218fbc8 / 0x8218fbd8
        if (EndTurnPromptDue(game)) {
            CGameSounds::FadeAmbience(0.5f, kFadeTime, 0);
            CGameSounds::Play(ESound::EndTurnPrompt);
        }
        break;
    case EGameState::Quarrel:  // 0x82190398
        // Half as loud under the local player's own quarrel when it is not timed.
        CGameSounds::FadeAmbience(LocalFights(game) && !match::H().setup.timer ? 0.5f : 0.0f, kFadeTime, 0);
        break;
    case EGameState::GameReview:  // 0x821911c4
        CGameSounds::PlayAmbience(0, ESound::GameReview);
        break;
    case EGameState::PlayerLeft:  // 0x82191c84
    case EGameState::Leaving:     // 0x821920a0
        CGameSounds::Play(ESound::PlayerQuit04);
        break;
    default:
        break;
    }
}

void CGameAudio::OnGameEnded() {
    CGameSounds::StopAmbience();
    CGameSounds::Stop(ESound::PlayPause, true);  // 0x82192f08
}

}  // namespace app
