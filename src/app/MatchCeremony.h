#pragma once
// The Ceremony_* scripts a match runs between its states.
#include "game/Game.h"

namespace app::match {

void RunCeremony(const char* name);
// Starts `name` once the running ceremony is over.
void QueueCeremony(const char* name);
bool CeremonyRunning(float dt);
// CGame::EnterState 0x8218e4a8: the ceremonies of the state just entered.
void StartStateCeremony(game::EGameState prev, game::EGameState next);
// After the battle for the order of play the badges go to their corners one by one.
void UpdateLanding(float dt);

}  // namespace app::match
