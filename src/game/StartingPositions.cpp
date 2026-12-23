#include "game/StartingPositions.h"

#include <algorithm>
#include <array>

#include "game/Random.h"

namespace game {

std::vector<int> DrawStartingPositions(CRandom& rng, int iNumPlayers) {
    std::vector<int> aiPositions;
    while (static_cast<int>(aiPositions.size()) < iNumPlayers) {
        const int iPosition = rng.RetRandInt(iNumPlayers - 1);
        if (std::find(aiPositions.begin(), aiPositions.end(), iPosition) == aiPositions.end())
            aiPositions.push_back(iPosition);
    }
    return aiPositions;
}

void SetStartingPositions(SLevelData& level, const std::vector<int>& aiPositions, int iMorePeople) {
    std::array<bool, kMaxOwners> abUsed{};
    const auto valid = [](int iOwner) { return iOwner >= 0 && iOwner < kMaxOwners; };
    for (const STerritoryInfo& t : level.aTerritories)
        if (valid(t.iPlayer)) abUsed[t.iPlayer] = true;
    std::array<int, kMaxOwners> aiPlayer{};
    int k = 0;
    for (int iOwner = 0; iOwner < kMaxOwners; ++iOwner) {
        if (!abUsed[iOwner]) continue;
        aiPlayer[iOwner] = k < static_cast<int>(aiPositions.size()) ? aiPositions[k] : k;
        ++k;
    }
    for (STerritoryInfo& t : level.aTerritories) {
        if (valid(t.iPlayer)) t.iPlayer = aiPlayer[t.iPlayer];
        t.iStartingPeople = std::clamp(t.iStartingPeople + iMorePeople, 2, kMaxTroops);
    }
}

}  // namespace game
