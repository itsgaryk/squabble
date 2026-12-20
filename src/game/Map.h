#pragma once
// CMap / CTerritory: the island, its territories and their troops
// (..\Source\CMap.cpp, ..\Source\CTerritory.cpp), without any of the
// rendering the original classes also do.
//
// Level files (media/Levels/Q*_*Player.txt) are QUARRELLEVELDATA XML. Each
// territory is an <Object> with a <TerritoryInfo Player=".." StartingPeople="..">
// child holding <Join Territory=".." Attackable=".."/> links. A join whose
// Attackable attribute is "false" gets link flags 1, every other join 3
// (0x821c1d20 -> 0x821f2b18); only links with flag 2 can be used to attack or
// transfer (0x821f1c90 CTerritory::CanAttack).
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace game {

class CRandom;

// Most troops a territory can hold, and so the longest word in a quarrel.
inline constexpr int kMaxTroops = 8;
inline constexpr int kNoOwner = -1;

struct SJoin {
    std::string sTerritory;
    uint32_t uFlags = 3;  // 1 = joined, 2 = attack/transfer allowed
};

struct STerritoryInfo {
    std::string sName;
    int iPlayer = 0;          // starting owner (0 red, 1 blue, 2 yellow, 3 green)
    int iStartingPeople = 0;  // troops dropped in at the start (+0x44)
    std::vector<SJoin> aJoins;
};

struct SLevelData {
    int iNumPlayers = 0;  // number of distinct starting owners (0x821bf168)
    std::vector<STerritoryInfo> aTerritories;
};

// Parses the original level text. Returns false (with *pError) on malformed
// input. Only the game-logic parts are read: territory names, owners,
// starting troops and joins; models, positions and cameras are ignored.
bool ParseLevelData(std::string_view text, SLevelData& out, std::string* pError = nullptr);

class CTerritory {
public:
    const std::string& RetName() const { return m_sName; }
    int RetOwnership() const { return m_iOwner; }           // +0x34 (0x821ef630)
    int RetNumTroops() const { return m_iTroops; }          // +0x40
    int RetStartingTroops() const { return m_iStartingTroops; }  // +0x44
    int RetReinforcements() const { return m_iReinforcements; }  // +0x4c (0x821ef638)
    int RetDamage() const { return m_iDamage; }             // +0x3c (0x827385b8)
    const std::vector<SJoin>& RetJoins() const { return m_aJoins; }

    void SetOwnership(int iOwner) { m_iOwner = iOwner; }
    void SetNumTroops(int i) { m_iTroops = i; }             // 0x821effd0
    void SetReinforcements(int i) { m_iReinforcements = i; }  // 0x82592718
    void SetDamage(int i) { m_iDamage = i; }

    // 0x821f1c90: joined to sName by an attackable link. In challenge mode a
    // territory can never target one of its owner's own territories.
    bool CanAttack(std::string_view sName, bool bChallengeMode, int iTargetOwner) const;

private:
    friend class CMap;
    std::string m_sName;
    std::vector<SJoin> m_aJoins;
    int m_iOwner = kNoOwner;
    int m_iTroops = 0;
    int m_iStartingTroops = 0;
    int m_iReinforcements = 0;
    int m_iDamage = 0;
};

enum class ESelectionType { None = 0, Attack = 1, Transfer = 2 };

class CMap {
public:
    // Builds the territories from level data. Owners are assigned and troop
    // counts start at 0 (the opening ceremony fills them with AddLittlePerson
    // or ResetTroopsToStart).
    void Create(const SLevelData& level);

    int RetNumTerritories() const { return static_cast<int>(m_aTerritories.size()); }
    CTerritory& RetTerritory(int i) { return m_aTerritories[i]; }
    const CTerritory& RetTerritory(int i) const { return m_aTerritories[i]; }
    // 0x821bc698: index by name, -1 if unknown.
    int RetTerritoryIndex(std::string_view sName) const;

    void SetChallengeMode(bool b) { m_bChallengeMode = b; }

    // 0x821bbef8
    int RetNumTerritories(int iOwner) const;
    // 0x821bb758
    bool HasTerritories(int iOwner) const;
    // 0x821bcd20
    int RetNumTroops(int iOwner) const;
    // 0x821bcda8
    int RetNumReinforcements(int iOwner) const;
    // Owners that still hold at least one territory.
    std::vector<int> RetActiveOwners() const;

    // 0x821bba60: what selecting iTo after iFrom would do.
    ESelectionType RetSelectionType(int iFrom, int iTo) const;

    // 0x821bab48: every territory back to its starting troops.
    void ResetTroopsToStart();
    // 0x821ba948 (Game.AddLittlePerson): adds one troop to a random territory
    // still below its starting troops (bStorm: below kMaxTroops). Returns
    // false when none is left to fill.
    bool AddLittlePerson(bool bStorm, CRandom& rng);

    // 0x821ba428 + 0x821bbc50 (Game.ReinforceTerritory): the reinforcement
    // ceremony adds one troop to each of the owner's territories below
    // kMaxTroops, one call per troop. Returns false when done.
    void StartReinforcement(int iOwner) { m_iReinforceOwner = iOwner; m_iReinforceCursor = 0; }
    bool ReinforceTerritory();
    // 0x821bbd40: banked reinforcements (from winning streaks) are added to
    // each of the owner's territories, capped at kMaxTroops, then cleared.
    void ApplyReinforcements(int iOwner);
    // 0x821be758: pending damage is removed from every territory.
    void ApplyDamage();

    // 0x821bb7d8: moves one troop between two territories. Needs at least 2
    // troops in the source and room in the destination.
    bool TransferTroop(int iFrom, int iTo);

    // 0x821bec60: the attacker won. The target changes hands and ends with
    // max(attackers, defenders) - 1 troops (capped at kMaxTroops) minus the
    // source's pending damage; the source keeps 1. Defenders beyond the
    // attackers' count are taken prisoner, which is why the larger side's
    // count is used.
    void AttackerWins(int iFrom, int iTo);
    // 0x821be3d0: the defender won. The defender ends with
    // max(attackers, defenders) (capped) minus its pending damage; the
    // attacking territory keeps 1.
    void DefenderWins(int iFrom, int iTo);

private:
    std::vector<CTerritory> m_aTerritories;
    bool m_bChallengeMode = false;
    int m_iReinforceOwner = kNoOwner;  // +0x7c
    int m_iReinforceCursor = 0;        // +0x80
};

}  // namespace game
