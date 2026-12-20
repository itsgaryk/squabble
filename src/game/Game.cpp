#include "game/Game.h"

#include <utility>

namespace game {

namespace {
constexpr const char* kStateNames[] = {
    "NoState", "WaitForGameStart", "StartGame", "WhoGoesFirstCeremony", "WhoGoesFirst",
    "LevelAssemble", "SuddenDeathCeremony", "SuddenDeath", "SuddenDeathResults", "StartTurn",
    "Reinforcements", "EndTurn", "SelectingTerritory", "TerritorySelected",
    "SelectingTargetTerritory", "Transfer", "ZoomToFormation", "PrepareForQuarrel", "Quarrel",
    "RampageEnded", "PlayerWipedOut", "GameOver", "GameReviewSync", "GameReview", "Finished",
    "PlayerLeft", "PlayAgain", "Leaving", "Left", "TutorialSuspend", "Total"};
}  // namespace

const char* RetGameStateName(EGameState e) {
    int i = static_cast<int>(e);
    if (i < 0 || i > static_cast<int>(EGameState::Total)) return "";
    return kStateNames[i];
}

void CGame::Create(const SLevelData& level) {
    m_map.Create(level);
    m_aiOrder.clear();
    m_iOrderIndex = 0;
    m_iRound = 0;
}

void CGame::FillStartingTroops(bool bStorm, CRandom& rng) {
    while (m_map.AddLittlePerson(bStorm, rng)) {
    }
}

void CGame::SetPlayerOrder(std::vector<int> aiOrder) {
    m_aiOrder = std::move(aiOrder);
    m_iOrderIndex = 0;
}

int CGame::RetCurrentPlayer() const {
    if (m_aiOrder.empty()) return kNoOwner;
    return m_aiOrder[m_iOrderIndex];
}

int CGame::StartTurn(bool bRunCeremony) {
    int iOwner = RetCurrentPlayer();
    if (iOwner == kNoOwner) return 0;
    m_map.ApplyReinforcements(iOwner);
    if (!bRunCeremony) return 0;
    int iBefore = m_map.RetNumTroops(iOwner);
    m_map.StartReinforcement(iOwner);
    while (m_map.ReinforceTerritory()) {
    }
    return m_map.RetNumTroops(iOwner) - iBefore;
}

bool CGame::CanAttack(int iFrom, int iTo) const {
    if (iFrom < 0 || iFrom >= m_map.RetNumTerritories()) return false;
    if (m_map.RetTerritory(iFrom).RetOwnership() != RetCurrentPlayer()) return false;
    return m_map.RetSelectionType(iFrom, iTo) == ESelectionType::Attack;
}

bool CGame::ApplyQuarrelResult(int iFrom, int iTo, const SQuarrelResult& result) {
    if (result.eWinner == EQuarrelWinner::Attacker) m_map.AttackerWins(iFrom, iTo);
    else if (result.eWinner == EQuarrelWinner::Defender) m_map.DefenderWins(iFrom, iTo);
    else return false;
    return true;
}

void CGame::EndTurn() {
    m_map.ApplyDamage();
    int iCount = static_cast<int>(m_aiOrder.size());
    if (iCount == 0) return;
    for (int i = 0; i < iCount; ++i) {
        if (++m_iOrderIndex >= iCount) {
            m_iOrderIndex = 0;
            ++m_iRound;
        }
        if (m_map.HasTerritories(m_aiOrder[m_iOrderIndex])) return;
    }
}

bool CGame::IsGameOver() const { return m_map.RetActiveOwners().size() <= 1; }

int CGame::RetWinner() const {
    std::vector<int> aiOwners = m_map.RetActiveOwners();
    return aiOwners.size() == 1 ? aiOwners[0] : kNoOwner;
}

}  // namespace game
