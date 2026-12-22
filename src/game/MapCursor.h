#pragma once
// Moving the selector between territories (..\Source\CMap.cpp). The human player steers it
// (CPlayerHuman) and the computer players walk it to their choice (CArtificialTurn).
#include <vector>

namespace game {

class CMap;
class CRandom;

// A territory as the selector sees it: where it stands on the ground, and whether the
// selector may stop there (highlight state 2 or 4, CTerritory +0x6c).
struct STerritorySpot {
    float fX = 0.0f;
    float fZ = 0.0f;
    bool bOpen = false;
};

// 0x821bb068: while a squad is chosen, the selector stops at the player's usable squads.
std::vector<bool> RetOpenSources(const CMap& map, int iOwner);
// 0x821bb1b0: once a squad is chosen, it stops at that squad and at everything next to it.
std::vector<bool> RetOpenTargets(const CMap& map, int iSource);

// 0x821bb3d8: the open territory that lies best in direction (fDirX, fDirZ): the cosine of
// the angle must be over 0.5, the straightest wins, and of two within 0.1 the nearer wins.
// Returns iFrom when there is none.
int NextTerritory(const std::vector<STerritorySpot>& aSpots, int iFrom, float fDirX, float fDirZ);

// 0x821bb560: the nearest open territory, by |dx| + |dz|; -1 when there is none.
int NearestOpenTerritory(const std::vector<STerritorySpot>& aSpots, int iFrom);

// 0x821c11f0: the stops on the way from iFrom to iTo, iTo last. Each step heads straight for
// iTo. Empty when the two are the same.
std::vector<int> TerritoryPath(const std::vector<STerritorySpot>& aSpots, int iFrom, int iTo);

// 0x821c0a18: a random territory next to iSource, for a player who hesitates; -1 when there
// is none. bNotOwn leaves out territories with iSource's owner, bNotTarget leaves out iTarget.
int RandomNeighbour(const CMap& map, CRandom& rng, int iSource, int iTarget, bool bNotOwn,
                    bool bNotTarget);

}  // namespace game
