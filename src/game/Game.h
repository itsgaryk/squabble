#pragma once
// CGame: turn flow of a Quarrel match (..\Source\CGame.cpp), rules only.
//
// The original is a state machine (CGame::EnterState 0x8218e4a8) whose
// states are listed in EGameState. This class keeps the parts that decide
// the game: the turn order, reinforcements, applying a quarrel's outcome to
// the map and the end of the game. Ceremonies, cameras and input belong to
// the UI/scripting layers, which call these methods as the states advance.
#include <string>
#include <vector>

#include "game/Map.h"
#include "game/Quarrel.h"

namespace game {

// CGame::EState names (0x827e3fa0).
enum class EGameState {
    NoState, WaitForGameStart, StartGame, WhoGoesFirstCeremony, WhoGoesFirst, LevelAssemble,
    SuddenDeathCeremony, SuddenDeath, SuddenDeathResults, StartTurn, Reinforcements, EndTurn,
    SelectingTerritory, TerritorySelected, SelectingTargetTerritory, Transfer, ZoomToFormation,
    PrepareForQuarrel, Quarrel, RampageEnded, PlayerWipedOut, GameOver, GameReviewSync,
    GameReview, Finished, PlayerLeft, PlayAgain, Leaving, Left, TutorialSuspend, Total
};
const char* RetGameStateName(EGameState e);

class CGame {
public:
    CMap& RetMap() { return m_map; }
    const CMap& RetMap() const { return m_map; }

    // Builds the map. Troops start at 0; call FillStartingTroops (or the
    // opening ceremony's Game.AddLittlePerson calls) next.
    void Create(const SLevelData& level);
    // Game.AddLittlePerson until every territory has its starting troops
    // (bStorm: until every territory has kMaxTroops).
    void FillStartingTroops(bool bStorm, CRandom& rng);

    // Player order: owners in the order they take turns (fastest-finger-first
    // result, or AIData.SetPlayerOrder). Stored at +0x1dc.
    void SetPlayerOrder(std::vector<int> aiOrder);
    const std::vector<int>& RetPlayerOrder() const { return m_aiOrder; }
    int RetCurrentPlayer() const;
    int RetRound() const { return m_iRound; }  // +0x290

    // EnterState(StartTurn / Reinforcements): banked reinforcements are
    // applied, then the ceremony calls ReinforceTerritory until it returns
    // false. Returns the number of troops added by the ceremony when
    // bRunCeremony is set.
    int StartTurn(bool bRunCeremony = true);

    // Whether the current player may attack iTo from iFrom
    // (CMap::RetSelectionType == Attack, own source territory).
    bool CanAttack(int iFrom, int iTo) const;
    // Applies a resolved quarrel to the map. Returns false if the quarrel had
    // no winner (Ceremony_NoWords: nothing changes).
    bool ApplyQuarrelResult(int iFrom, int iTo, const SQuarrelResult& result);

    // EnterState(EndTurn): pending damage is removed and play passes to the
    // next player in the order that still holds territory; the round counter
    // increases when the order wraps.
    void EndTurn();

    // The game is over when at most one owner holds territory.
    bool IsGameOver() const;
    // The last owner standing, or kNoOwner.
    int RetWinner() const;

private:
    CMap m_map;
    std::vector<int> m_aiOrder;
    int m_iOrderIndex = 0;  // +0x1f0
    int m_iRound = 0;
};

}  // namespace game
