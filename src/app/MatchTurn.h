#pragma once
// The local player's turn on the map (CPlayerHuman): the selector, choosing a squad
// and a target, transfers, ending the turn, and autoplay through the same input.
#include <vector>

#include "app/MatchInput.h"
#include "ui/HudModel.h"

namespace app::match {

// What the current selecting state asks for: SelectingTerritory a squad, SelectingTargetTerritory
// its target, Transfer how many troops cross.
enum class ESelect { Source, Target, Transfer };
ESelect RetSelect();
void ResetSelection();
// Moves one troop to the target, or back, with its sound.
bool MoveTroop(bool bOut);
// Up on the pad sends a troop to the squad further from the camera, whichever of the two was chosen first.
bool TransferUpIsOut();
// Y ends the turn, except in challenge mode and while the tutorial forbids it (0x821d0620).
bool RetMayEndTurn();
bool TutorialAllows(int territory);
// The level camera goes to the selected squad (CGameCamera 6), then between the squads of a
// transfer (8). Back in SelectingTerritory the game state sets it (GameGlobals).
void FollowSelection();
// The clock for the next move (CTimer +0x2b0): 30.99 s from the start of the turn, a quarrel or a
// transfer, running in the selecting states when the match is timed (0x8218fc80..0x8218fcd8).
void ResetTurnTimer();
void StartTurnTimer();
// True once the time is up: the turn ends, and a transfer in progress stays as it is.
bool UpdateTurnTimer(float dt);
// The local player's input in one of the selecting states; the decision goes to SHost::pendingMove.
void HandleSelect(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt);

// A computer player's turn on the map (CArtificialTurn): true once its next decision is in
// SHost::pendingMove.
bool UpdateArtificialTurn(float dt);

}  // namespace app::match
