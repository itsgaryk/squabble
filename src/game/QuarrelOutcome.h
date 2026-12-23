#pragma once
// What follows from the words of a quarrel, for everything that plays one: the screen, the computer
// players' own quarrels (CArtificialController) and online matches (src/online).
#include <string_view>

#include "game/Quarrel.h"

namespace game {

class CMap;
class CWordList;

// The fighters' answers. Each side's iTroops counts a backup troop called in this quarrel; the start
// troops do not.
struct SQuarrelAnswers {
    int iAttacker = -1, iDefender = -1;  // the owners
    SQuarrelSide attacker, defender;
    int iAttackerStartTroops = 0, iDefenderStartTroops = 0;
};

// Decides the quarrel, works out the best scores the rack allowed, and has both sides remember who won.
// The words of the players watching (SQuarrelResult::aOnlookers) are left to the caller. iBonusMultiplier
// is AIData's.
SQuarrelResult DecideQuarrel(CMap& map, const CWordList& wordList, std::string_view sRack,
                             const SQuarrelAnswers& answers, int iBonusMultiplier);

}  // namespace game
