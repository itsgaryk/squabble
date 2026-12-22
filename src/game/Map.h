#pragma once
// CMap / CTerritory: the island, its territories and their troops
// (..\Source\CMap.cpp, ..\Source\CTerritory.cpp), without any of the
// rendering the original classes also do.
//
// Level files (media/Levels/Q*_*Player.txt) are QUARRELLEVELDATA XML. Each
// territory is an <Object> with a <TerritoryInfo Player=".." StartingPeople="..">
// child holding <Join Territory=".." Attackable=".."/> links. A join whose
// Attackable attribute is "false" gets link flags 1, every other join 3
// 0x821f2b18
// (0x821c1d20 -> 0x821f2b18); only links with flag 2 can be used to attack or
// transfer (0x821f1c90 CTerritory::CanAttack).
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/PlayerData.h"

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

    // +0x50: troops * owner's estimated skill (CMap::CalculateSkillStrengths).
    int RetSkillStrength() const { return m_iSkillStrength; }   // 0x821c8df8
    void SetSkillStrength(int i) { m_iSkillStrength = i; }      // 0x821b4cd8
    // +0x54: an artificial player found no attack from here this turn.
    bool RetIsExhausted() const { return m_bExhausted; }
    void SetExhausted(bool b) { m_bExhausted = b; }
    // +0x5c: an artificial player's transfer level: 0 on the front line
    // (next to an enemy), n for n steps behind it, -1 for none
    // 0x821ef680
    // (0x82738c60 / 0x821ef680). CMap::CalculateTroopNeeds and
    // RetTransferSources write it.
    int RetTransferLevel() const { return m_iTransferLevel; }
    void SetTransferLevel(int i) { m_iTransferLevel = i; }
    // +0x60: troops the territory wants moved in (0x824d32a0). The setter
    // (0x821ef688) caps it at the room left below kMaxTroops.
    int RetTroopNeed() const { return m_iTroopNeed; }
    void SetTroopNeed(int i) {
        m_iTroopNeed = m_iTroops + i > kMaxTroops ? kMaxTroops - m_iTroops : i;
    }

    // +0x64: the squad has transferred this turn and cannot be used again
    // 0x821ef6b8
    // (set by CMap::TransferTroop via 0x821ef6b0, read via 0x821ef6b8,
    // cleared at the start of every turn by 0x821baf78).
    bool RetIsUsed() const { return m_bUsed; }
    void SetUsed(bool b) { m_bUsed = b; }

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
    int m_iSkillStrength = 0;
    bool m_bExhausted = false;
    int m_iTransferLevel = -1;  // +0x5c
    int m_iTroopNeed = 0;       // +0x60
    bool m_bUsed = false;       // +0x64
};

// Outcome of CMap::RetThreats (0x821bc028).
struct SThreats {
    int iSourceThreat = -1;  // strongest enemy next to the source (not the target)
    int iTargetThreat = -1;  // strongest enemy next to the target (not the source)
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
    bool RetIsChallengeMode() const { return m_bChallengeMode; }

    // +0x40: match history (squads, rampages, local player shout-outs).
    CPlayerData& RetPlayerData() { return m_playerData; }
    const CPlayerData& RetPlayerData() const { return m_playerData; }
    // Difficulty index of each owner's player (CPlayer vtable +0x48), used
    // for the review points CPlayerData keeps. Defaults to 0.
    int RetOwnerDifficulty(int iOwner) const {
        return iOwner >= 0 && iOwner < kMaxOwners ? m_aiOwnerDifficulty[iOwner] : 0;
    }
    void SetOwnerDifficulty(int iOwner, int iDifficulty) { m_aiOwnerDifficulty[iOwner] = iDifficulty; }

    // Territory indices held by iOwner, in map order.
    std::vector<int> RetOwnedTerritories(int iOwner) const;
    // 0x821c0d10: start of a turn; CPlayerData::InitNewRound with the
    // owner's territories (one squad each).
    void InitNewRound(int iOwner);
    // 0x821bbf78: true when none of iOwner's territories has the 2 troops a
    // move needs (CGame then ends an AI turn, or prompts End_Turn).
    bool IsTurnOver(int iOwner) const;
    // 0x821bb068: a territory can be selected as the source of an attack or
    // transfer when its owner is iOwner and it has at least 2 troops.
    bool IsSelectable(int iTerritory, int iOwner) const;
    // ---- artificial player analysis ----
    // 0x821be848: every territory's skill strength = troops * the owner's
    // CPlayerData::RetSkill(owner, iMemory).
    void CalculateSkillStrengths(int iMemory);
    // 0x821bc1d0: clears every territory's exhausted flag (AI turn start and
    // after every conquest).
    void ClearExhausted();
    // 0x821bfe28: enemy territories iSource can attack whose strength is at
    // most the source's strength + iRiskValue, weakest first (exchange sort).
    std::vector<int> RetAttackOptions(int iRiskValue, int iSource) const;
    // 0x821c0048: iOwner's territories that can start an attack (2+ troops,
    // not exhausted, RetAttackOptions not empty), strongest first.
    std::vector<int> RetAttackSources(int iOwner, int iRiskValue) const;
    // 0x821bc028: strongest enemies around a planned attack.
    SThreats RetThreats(int iOwner, int iSource, int iTarget) const;
    // 0x821c0de0: number of connected groups of iOwner's territories.
    int RetNumGroups(int iOwner) const;
    // 0x821c0de0 also numbers the groups: the group id (CTerritory +0x58)
    // of each territory, -1 for territories iOwner does not hold. Groups are
    // numbered in map order of their first territory.
    std::vector<int> RetGroupIds(int iOwner) const;
    // 0x821c3600: the attack option that best joins the source's group to
    // another group of iOwner. From each option a breadth-first search over
    // enemy territories records every path; paths that reach another of
    // iOwner's groups (and not the source's own group, iSourceGroup) are
    // kept and weighed by the sum of troops * the owner's skill along the
    // path. Each option's lightest path is a candidate and the lightest
    // candidate wins. Options without a complete path add no candidate,
    // which shifts the later candidates' indices against aiOptions (as in
    // the original). No candidate at all returns aiOptions[0].
    int RetOptimalPathTarget(int iOwner, const std::vector<int>& aiOptions, int iSourceGroup,
                             int iMemory) const;

    // ---- artificial player troop transfers ----
    // 0x821bc228: troop levels and needs of iOwner's territories. Every
    // territory gets level -1 and need 0; iOwner's front-line territories
    // get level 0 and need (strongest enemy neighbour - own strength) /
    // own skill + 0.5 when outnumbered (8 when bConcentrate), capped so
    // troops + banked + need stay below 8. The others ("support") need
    // average troops (8 when bConcentrate) - troops - banked + 1 when
    // below it. bConcentrate is transfer type 2 (Impulsive).
    void CalculateTroopNeeds(int iOwner, int iMemory, bool bConcentrate);
    // 0x821c02c0: iOwner's territories that can give troops (2+), front
    // line first: level 0 by troops descending, then a breadth-first walk
    // inwards labels each next level (level + 1) and lists it the same way.
    std::vector<int> RetTransferSources(int iOwner);
    // 0x821c07d0: own territories joined to iTerritory that may receive
    // troops from it: closer to the front with a need, or on the same level
    // (bConcentrate: only with at least iTerritory's need). Sorted by need,
    // largest first. Returns false when there is none.
    bool RetTransferNeighbours(int iTerritory, bool bConcentrate, std::vector<int>& aiOut) const;
    // 0x821bbe68: a backup troop (powerup) joins the territory (below 8).
    bool AddBackupTroop(int iTerritory);

    // 0x821bf770: iOwner's territories down to 1 troop with nothing banked.
    int RetNumBrokenTerritories(int iOwner) const;
    // 0x821be6d0: wins of the squad holding iTerritory.
    int RetSquadWins(int iTerritory) const;

    // +0x48: territory taken by the last attack, -1 after a lost attack.
    int RetLastConquered() const { return m_iLastConquered; }

    // The last quarrel fought out, as the squads stood before it: the people on the map act on it.
    struct SBattle {
        int iNumber = 0;  // quarrels so far in this match
        int iFrom = -1, iTo = -1;
        int iAttackers = 0, iDefenders = 0;
        int iDamage = 0;  // the winner's
        bool bAttackerWon = false;
    };
    const SBattle& RetLastBattle() const { return m_lastBattle; }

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

    // 0x821bfd08: every (own territory, joined enemy territory) pair the
    // owner could attack along, whatever the troop counts. Challenge mode
    // ends when this is empty for the current player.
    std::vector<std::pair<int, int>> RetAttackLinks(int iOwner) const;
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
    // count is used. CPlayerData::AttackerWon then banks the squad's
    // streak reinforcements and the target joins the squad.
    void AttackerWins(int iFrom, int iTo);
    // 0x821be3d0: the defender won. The defender ends with
    // max(attackers, defenders) (capped) minus its pending damage; the
    // attacking territory keeps 1. CPlayerData::SetRampage marks the end of
    // the attacking squad's streak if it had won before.
    void DefenderWins(int iFrom, int iTo);

private:
    std::vector<CTerritory> m_aTerritories;
    CPlayerData m_playerData;
    int m_aiOwnerDifficulty[kMaxOwners] = {};
    int m_iLastConquered = -1;
    SBattle m_lastBattle;
    bool m_bChallengeMode = false;
    int m_iReinforceOwner = kNoOwner;  // +0x7c
    int m_iReinforceCursor = 0;        // +0x80
};

}  // namespace game
