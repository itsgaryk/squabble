// Sounds of the strategy game (DECOMP-61): what CGame::EnterState
// (0x8218e4a8) and CGame::ExitCurrentState (0x82192160) play when the match
// changes state. game::CGame keeps the rules only and reports each change
// through CGame::SetStateListener; CGameAudio turns those into the original's
// ambience fades and cues through audio::CGameSounds.
//
// Ambience channel 0 is the world loop, channel 1 its natural loop
// (audio::RetLevelAmbience). Fades are (target 0..1, seconds):
//   enter StartGame            both loops start, 0.25 / 0.5
//   enter SuddenDeathCeremony  fade 0 over 1 s
//   enter SuddenDeath, Reinforcements, PlayerWipedOut, GameOver   fade 0.5 over 1 s
//   enter SelectingTerritory   local player with nothing to move (outside
//                              challenge mode): fade 0.5 and End_Turn_Prompt
//   enter Quarrel              fade 0 over 1 s (the quarrel screen has its music)
//   enter GameReview           channel 0 plays Game_Review
//   enter PlayerLeft, Leaving  Player_Quit_04
//   exit StartTurn, PlayerWipedOut   fade 1 over 1 s
//   exit Quarrel               fade 1 over 1 s (0x82192744; a branch at
//                              0x821928a0 fades to 0.5 instead, condition not
//                              yet identified)
//   exit SelectingTerritory    stop End_Turn_Prompt
#pragma once

#include <string_view>

#include "game/Game.h"

namespace app {

class CGameAudio {
public:
    // Listens to `game` (replacing its state listener) for the level named
    // `levelName` ("Q2_Jungle_2Player": its world picks the ambience).
    static void Attach(game::CGame& game, std::string_view levelName);
    // The listener body; public for tests.
    static void OnStateChange(const game::CGame& game, game::EGameState eFrom, game::EGameState eTo, int world);
    // 0x82192b10 (the game ends / is destroyed): both ambience loops and
    // Play_Pause stop.
    static void OnGameEnded();
};

}  // namespace app
