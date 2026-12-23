#pragma once
// Which player starts where on a level.
#include <vector>

#include "game/Map.h"

namespace game {

class CRandom;

// 0x82131c98: which player starts from each of the level's positions, at random.
std::vector<int> DrawStartingPositions(CRandom& rng, int iNumPlayers);

// 0x821c1d20: the k-th of the owner numbers the level uses (some levels count from 1) is the player
// aiPositions[k], or player k. Every territory starts with iMorePeople more than the level says, from two
// to a full squad.
void SetStartingPositions(SLevelData& level, const std::vector<int>& aiPositions, int iMorePeople = 0);

}  // namespace game
