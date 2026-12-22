#pragma once
// The spoils that change hands in a match: the chests beside a defending squad and the coins that
// fly to the winner's badge (effects::CSpoilsChests, CMap +0x54).
#include <string>

#include "game/Game.h"

namespace app::match {

// Part of 0x821db008, the start of a quarrel: a chest for each quarrel in a row that the attacking
// squad will have won, five at most.
void StartQuarrelChests();
// 0x821d6c00: the attacker won. The coins leave when the celebration starts.
void AwardQuarrelChests();
// The map has changed hands. Without a celebration the chests just go.
void EndQuarrelChests(bool celebrates);
void OnChestCeremony(const std::string& name);
// The match enters PlayerWipedOut: the beaten player's spoils go to the winner.
void StartWipedOutChest();
// Game.StartYouWipedOutTransfer, 0x82189928: a script lets them go.
void SendWipedOutSpoils();

void UpdateChests(float dt);
bool RetChestsBusy();  // the match waits
// The quarrel's ceremonies are not over: its two territories stay up, with the chests on them.
bool RetChestsStanding();
void ForgetChests();   // before the effects are gone

}  // namespace app::match
