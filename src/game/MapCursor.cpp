#include "game/MapCursor.h"

#include <cmath>

#include "game/Map.h"
#include "game/Random.h"

namespace game {

// 0x821bb068
std::vector<bool> RetOpenSources(const CMap& map, int iOwner) {
    std::vector<bool> abOpen(map.RetNumTerritories());
    for (int i = 0; i < map.RetNumTerritories(); ++i) abOpen[i] = map.IsSelectable(i, iOwner);
    return abOpen;
}

// 0x821bb1b0
std::vector<bool> RetOpenTargets(const CMap& map, int iSource) {
    std::vector<bool> abOpen(map.RetNumTerritories());
    for (int i = 0; i < map.RetNumTerritories(); ++i)
        abOpen[i] = i == iSource || map.RetSelectionType(iSource, i) != ESelectionType::None;
    return abOpen;
}

// 0x821bb3d8
int NextTerritory(const std::vector<STerritorySpot>& aSpots, int iFrom, float fDirX, float fDirZ) {
    if (iFrom < 0 || iFrom >= static_cast<int>(aSpots.size())) return iFrom;
    int iBest = -1;
    float fBestCosine = 0.0f;
    float fBestDistance = 10000000.0f;
    for (int i = 0; i < static_cast<int>(aSpots.size()); ++i) {
        if (!aSpots[i].bOpen) continue;
        const float fX = aSpots[i].fX - aSpots[iFrom].fX;
        const float fZ = aSpots[i].fZ - aSpots[iFrom].fZ;
        const float fDistance = std::sqrt(fX * fX + fZ * fZ);
        if (fDistance == 0.0f) continue;
        const float fCosine = (fX * fDirX + fZ * fDirZ) / fDistance;
        if (fCosine <= 0.5f) continue;
        if (iBest != -1) {
            const float fGain = fCosine - fBestCosine;
            const bool bAlike = std::fabs(fGain) < 0.1f;
            if (bAlike ? fDistance >= fBestDistance : fGain < 0.0f) continue;
        }
        iBest = i;
        fBestCosine = fCosine;
        fBestDistance = fDistance;
    }
    return iBest == -1 ? iFrom : iBest;
}

// 0x821bb560
int NearestOpenTerritory(const std::vector<STerritorySpot>& aSpots, int iFrom) {
    if (iFrom < 0 || iFrom >= static_cast<int>(aSpots.size())) iFrom = 0;
    int iBest = -1;
    float fBest = 0.0f;
    for (int i = 0; i < static_cast<int>(aSpots.size()); ++i) {
        if (!aSpots[i].bOpen) continue;
        const float fDistance = std::sqrt(std::fabs(aSpots[i].fZ - aSpots[iFrom].fZ) +
                                          std::fabs(aSpots[i].fX - aSpots[iFrom].fX));
        if (iBest == -1 || fDistance < fBest) {
            iBest = i;
            fBest = fDistance;
        }
    }
    return iBest;
}

// 0x821c11f0
std::vector<int> TerritoryPath(const std::vector<STerritorySpot>& aSpots, int iFrom, int iTo) {
    std::vector<int> aiPath;
    const int iCount = static_cast<int>(aSpots.size());
    if (iFrom == iTo || iTo < 0 || iTo >= iCount) return aiPath;
    int iAt = iFrom;
    while (iAt >= 0 && iAt < iCount && iAt != iTo) {
        const float fX = aSpots[iTo].fX - aSpots[iAt].fX;
        const float fZ = aSpots[iTo].fZ - aSpots[iAt].fZ;
        const float fDistance = std::sqrt(fX * fX + fZ * fZ);
        const int iNext =
            fDistance > 0.0f ? NextTerritory(aSpots, iAt, fX / fDistance, fZ / fDistance) : iAt;
        // The original would never leave this loop if it could not reach iTo.
        if (iNext == iAt || static_cast<int>(aiPath.size()) >= iCount) break;
        aiPath.push_back(iNext);
        iAt = iNext;
    }
    if (iAt != iTo) aiPath.push_back(iTo);
    return aiPath;
}

// 0x821c0a18
int RandomNeighbour(const CMap& map, CRandom& rng, int iSource, int iTarget, bool bNotOwn,
                    bool bNotTarget) {
    std::vector<int> ai;
    for (int i = 0; i < map.RetNumTerritories(); ++i) {
        const ESelectionType eType = map.RetSelectionType(iSource, i);
        if (eType == ESelectionType::None) continue;
        if (bNotTarget && i == iTarget) continue;
        if (bNotOwn && eType == ESelectionType::Transfer) continue;
        ai.push_back(i);
    }
    if (ai.empty()) return -1;
    return ai[rng.RetRandInt(static_cast<int>(ai.size()) - 1)];
}

}  // namespace game
