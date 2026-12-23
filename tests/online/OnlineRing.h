#pragma once
// Made-up game data for the tests of online matches.
#include <string>

#include "game/ArtificialController.h"
#include "game/GameTestHelpers.h"
#include "online/MatchCore.h"

namespace onlinetest {

using namespace gametest;
using namespace online;

// "Ring3" is a ring for three players.
inline bool LoadRing(const std::string& name, SLevelData& level) {
    if (name.size() != 5 || name.substr(0, 4) != "Ring" || name[4] < '2' || name[4] > '4') return false;
    const int players = name[4] - '0';
    level = MakeRing(players * 4, players, 3);
    return true;
}

inline SMatchData MakeData(const CWordList& words) { return {&words, 10, LoadRing}; }

inline CPlayerArtificial MakePlayer(int owner, int persona) {
    return CPlayerArtificial(owner, MakePersona(1 + owner % 2, 0, 60 + 30 * owner), persona, 3);
}

}  // namespace onlinetest
