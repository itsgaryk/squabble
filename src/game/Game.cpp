#include "game/Game.h"

#include <algorithm>
#include <utility>

#include "game/Random.h"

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
    // EnterState(StartTurn): one squad per territory (0x821c0d10).
    m_map.InitNewRound(iOwner);
    m_iTerritoriesAtTurnStart = m_map.RetNumTerritories(iOwner);
    // EnterState(Reinforcements).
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

std::vector<SSuddenDeathEntry> IGameController::PlayMultiQuarrel(CGame&,
                                                                 const std::vector<int>& aiOwners,
                                                                 bool) {
    std::vector<SSuddenDeathEntry> entries;
    for (int iOwner : aiOwners) {
        SSuddenDeathEntry e;
        e.iOwner = iOwner;
        e.fTime = 30.0f;
        entries.push_back(e);
    }
    return entries;
}

// ---------------------------------------------------------------------------
// State machine
// ---------------------------------------------------------------------------

void CGame::StartGame() {
    m_eState = EGameState::WaitForGameStart;
    EnterState(EGameState::StartGame);
}

// 0x82192160 CGame::ExitCurrentState: the local player's "down to one
// territory" history is (re)started whenever a state ends with it holding a
// single territory.
void CGame::ExitCurrentState() {
    const int iLocal = m_options.iLocalOwner;
    if (iLocal != kNoOwner && m_map.RetNumTerritories(iLocal) == 1)
        m_map.RetPlayerData().SetDownToOneTerritory(true);
}

// 0x8218e4a8 CGame::EnterState: the rule side effects of each state.
void CGame::EnterState(EGameState e) {
    m_eState = e;
    const int iCurrent = RetCurrentPlayer();
    switch (e) {
    case EGameState::StartGame:
        // Ceremony_StartGame fills the territories with Game.AddLittlePerson.
        m_iRound = 0;
        m_iOrderIndex = 0;
        m_iEliminated = 0;
        m_bDraw = false;
        m_iGameWinner = kNoOwner;
        m_fElapsed = 0.0f;
        m_aiFinalOrder.assign(m_aiOrder.size(), kNoOwner);
        if (m_pRandom) FillStartingTroops(m_options.bStorm, *m_pRandom);
        else m_map.ResetTroopsToStart();
        break;
    case EGameState::StartTurn:
        // CMap 0x821c0d10 -> CPlayerData::InitNewRound; +0x2a4 remembers the
        // territory count for the end-of-turn tally.
        m_map.InitNewRound(iCurrent);
        m_iTerritoriesAtTurnStart = m_map.RetNumTerritories(iCurrent);
        break;
    case EGameState::Reinforcements:
        // 0x821bbd40 then Ceremony_Reinforcements (Game.ReinforceTerritory).
        m_map.ApplyReinforcements(iCurrent);
        m_map.StartReinforcement(iCurrent);
        while (m_map.ReinforceTerritory()) {
        }
        break;
    case EGameState::EndTurn:
        if (iCurrent >= 0 && iCurrent < kMaxOwners) {
            if (m_map.RetNumTerritories(iCurrent) > m_iTerritoriesAtTurnStart)
                m_aTally[iCurrent].iTurnsGained += 1;
            else
                m_aTally[iCurrent].iTurnsNotGained += 1;
        }
        EndTurn();
        break;
    case EGameState::Quarrel:
        m_iDefenderOwner = m_map.RetTerritory(m_iTo).RetOwnership();
        ++m_iQuarrels;
        break;
    case EGameState::RampageEnded:
        // 0x821ba420 -> CPlayerData 0x821cf3c0.
        m_map.RetPlayerData().EndRampage(m_map);
        break;
    case EGameState::PlayerWipedOut:
        RecordElimination(m_iDefenderOwner);
        if (iCurrent >= 0 && iCurrent < kMaxOwners) m_aTally[iCurrent].iPlayersWipedOut += 1;
        break;
    case EGameState::GameOver: {
        int iSurvivors = 0, iSurvivor = kNoOwner;
        for (int iOwner : m_aiOrder)
            if (!RetIsEliminated(iOwner)) {
                ++iSurvivors;
                iSurvivor = iOwner;
            }
        if (m_bDraw) {
            m_iGameWinner = kNoOwner;
            for (int iOwner : m_aiOrder)
                if (!RetIsEliminated(iOwner) && iOwner < kMaxOwners) m_aTally[iOwner].iGamesDrawn += 1;
        } else if (iSurvivors == 1) {
            m_iGameWinner = iSurvivor;
        } else if (m_aiFinalOrder.empty() || m_aiFinalOrder[0] == kNoOwner) {
            // A local player was wiped out in a single-player match: the
            // game ends without a winner.
            m_iGameWinner = kNoOwner;
        } else {
            m_iGameWinner = m_aiFinalOrder[0];  // sudden death leader
        }
        if (m_iGameWinner != kNoOwner) {
            if (!m_aiFinalOrder.empty()) m_aiFinalOrder[0] = m_iGameWinner;
            if (m_iGameWinner < kMaxOwners) m_aTally[m_iGameWinner].iGamesWon += 1;
        }
        break;
    }
    default:
        break;
    }
}

// EnterState(PlayerWipedOut): meFinalOrder[players - ++eliminated] = owner.
void CGame::RecordElimination(int iOwner) {
    ++m_iEliminated;
    int i = RetNumPlayers() - m_iEliminated;
    if (i >= 0 && i < static_cast<int>(m_aiFinalOrder.size())) m_aiFinalOrder[i] = iOwner;
}

EGameState CGame::SelectingTerritory(IGameController& controller) {
    const int iCurrent = RetCurrentPlayer();
    // Update 0x82193e70: when the match timer runs out during selection the
    // game goes to sudden death.
    if (m_options.fTimeLimit > 0.0f && m_fElapsed >= m_options.fTimeLimit)
        return EGameState::SuddenDeathCeremony;
    // EnterState(SelectingTerritory) 0x821bbf78: nothing left to move.
    if (m_map.IsTurnOver(iCurrent)) return EGameState::EndTurn;
    SPlayerMove move = controller.ChooseMove(*this, iCurrent);
    const int n = m_map.RetNumTerritories();
    const bool bValid = move.iFrom >= 0 && move.iFrom < n && move.iTo >= 0 && move.iTo < n &&
                        m_map.IsSelectable(move.iFrom, iCurrent);
    if (move.eType == EPlayerMove::Attack && bValid && CanAttack(move.iFrom, move.iTo)) {
        m_iFrom = move.iFrom;
        m_iTo = move.iTo;
        return EGameState::TerritorySelected;
    }
    if (move.eType == EPlayerMove::Transfer && bValid &&
        m_map.RetSelectionType(move.iFrom, move.iTo) == ESelectionType::Transfer) {
        m_iFrom = move.iFrom;
        m_iTo = move.iTo;
        m_pendingTransfer = move;
        return EGameState::TerritorySelected;
    }
    return EGameState::EndTurn;
}

EGameState CGame::ResolveMultiQuarrel(IGameController& controller, bool bSuddenDeath) {
    std::vector<int> aiOwners;
    for (int iOwner : m_aiOrder)
        if (!RetIsEliminated(iOwner)) aiOwners.push_back(iOwner);
    std::vector<SSuddenDeathEntry> entries = controller.PlayMultiQuarrel(*this, aiOwners, bSuddenDeath);
    for (SSuddenDeathEntry& e : entries) {
        e.bHasTerritories = m_map.HasTerritories(e.iOwner);
        // 0x821d6a70 (sudden death only; who-goes-first words score plainly).
        e.iMultiplier = bSuddenDeath ? CQuarrel::RetSuddenDeathMultiplier(
                                           m_map.RetPlayerData().RetPowerups(e.iOwner),
                                           m_map.RetNumTroops(e.iOwner),
                                           m_map.RetNumReinforcements(e.iOwner))
                                     : 1;
    }
    CQuarrel::RankSuddenDeath(entries);
    if (!bSuddenDeath) {
        // EnterState(WhoGoesFirst): the ranking becomes the turn order.
        std::vector<int> aiOrder;
        for (const SSuddenDeathEntry& e : entries) aiOrder.push_back(e.iOwner);
        if (aiOrder.size() == m_aiOrder.size()) SetPlayerOrder(aiOrder);
        return EGameState::LevelAssemble;
    }
    // EnterState(SuddenDeathResults): a draw when nobody scored; otherwise
    // the leader becomes the current player and wins the GameOver state.
    bool bAllFailed = true;
    for (const SSuddenDeathEntry& e : entries)
        if (e.fRank >= 1.0f) bAllFailed = false;
    m_bDraw = bAllFailed;
    for (size_t i = 0; i < entries.size() && i < m_aiFinalOrder.size(); ++i)
        m_aiFinalOrder[i] = entries[i].iOwner;
    if (!entries.empty()) {
        auto it = std::find(m_aiOrder.begin(), m_aiOrder.end(), entries[0].iOwner);
        if (it != m_aiOrder.end()) m_iOrderIndex = static_cast<int>(it - m_aiOrder.begin());
    }
    return EGameState::SuddenDeathResults;
}

// 0x82193608 CGame::Update: the transition out of the current state.
EGameState CGame::Update(IGameController& controller, float fDeltaTime) {
    EGameState eNext = m_eState;
    switch (m_eState) {
    case EGameState::NoState:
    case EGameState::WaitForGameStart:
        StartGame();
        return m_eState;
    case EGameState::StartGame:
        eNext = m_options.bSkipWhoGoesFirst ? EGameState::LevelAssemble
                                            : EGameState::WhoGoesFirstCeremony;
        break;
    case EGameState::WhoGoesFirstCeremony: eNext = EGameState::WhoGoesFirst; break;
    case EGameState::WhoGoesFirst: eNext = ResolveMultiQuarrel(controller, false); break;
    case EGameState::LevelAssemble: eNext = EGameState::StartTurn; break;
    case EGameState::StartTurn: eNext = EGameState::Reinforcements; break;
    case EGameState::Reinforcements: eNext = EGameState::SelectingTerritory; break;
    case EGameState::SelectingTerritory: eNext = SelectingTerritory(controller); break;
    case EGameState::TerritorySelected: eNext = EGameState::SelectingTargetTerritory; break;
    case EGameState::SelectingTargetTerritory:
        eNext = m_map.RetSelectionType(m_iFrom, m_iTo) == ESelectionType::Transfer
                    ? EGameState::Transfer
                    : EGameState::ZoomToFormation;
        break;
    case EGameState::Transfer:
        for (int i = 0; i < m_pendingTransfer.iTroops; ++i)
            if (!m_map.TransferTroop(m_iFrom, m_iTo)) break;
        eNext = EGameState::SelectingTerritory;
        break;
    case EGameState::ZoomToFormation: eNext = EGameState::PrepareForQuarrel; break;
    case EGameState::PrepareForQuarrel: eNext = EGameState::Quarrel; break;
    case EGameState::Quarrel: {
        m_lastQuarrel = controller.PlayQuarrel(*this, m_iFrom, m_iTo);
        const int iAttacker = m_map.RetTerritory(m_iFrom).RetOwnership();
        m_historyFlags = SQuarrelHistoryFlags{};
        if (m_lastQuarrel.eWinner == EQuarrelWinner::Attacker && iAttacker == m_options.iLocalOwner)
            m_historyFlags = m_map.RetPlayerData().UpdateQuarrelHistory(
                m_iDefenderOwner, m_map.RetNumTerritories(iAttacker), m_map.RetNumTerritories());
        ApplyQuarrelResult(m_iFrom, m_iTo, m_lastQuarrel);
        // Update 0x821953cc.
        if (m_iDefenderOwner != kNoOwner && !m_map.HasTerritories(m_iDefenderOwner))
            eNext = EGameState::PlayerWipedOut;
        else if (m_map.RetPlayerData().RetIsRampage())
            eNext = EGameState::RampageEnded;
        else
            eNext = EGameState::SelectingTerritory;
        break;
    }
    case EGameState::RampageEnded: eNext = EGameState::SelectingTerritory; break;
    case EGameState::PlayerWipedOut: {
        // Update 0x82195540: play on while two or more owners survive, unless
        // a local player was wiped out in a single-screen match.
        int iSurvivors = 0;
        bool bLocalOut = false;
        for (int iOwner : m_aiOrder) {
            if (!RetIsEliminated(iOwner)) ++iSurvivors;
            else if (iOwner == m_options.iLocalOwner) bLocalOut = true;
        }
        eNext = iSurvivors > 1 && (!bLocalOut || m_options.bLocalMultiplayer)
                    ? EGameState::SelectingTerritory
                    : EGameState::GameOver;
        break;
    }
    case EGameState::EndTurn: eNext = EGameState::StartTurn; break;
    case EGameState::SuddenDeathCeremony: eNext = EGameState::SuddenDeath; break;
    case EGameState::SuddenDeath: eNext = ResolveMultiQuarrel(controller, true); break;
    case EGameState::SuddenDeathResults: eNext = EGameState::GameOver; break;
    case EGameState::GameOver: eNext = EGameState::Finished; break;
    default:
        return m_eState;
    }
    // +0x2d0 match clock (not advanced in the review/leaving states).
    m_fElapsed += fDeltaTime;
    ExitCurrentState();
    EnterState(eNext);
    if (eNext == EGameState::StartTurn) controller.StartTurn(*this, RetCurrentPlayer());
    return m_eState;
}

int CGame::RunToCompletion(IGameController& controller, int iMaxSteps) {
    int i = 0;
    if (m_eState == EGameState::NoState) StartGame();
    while (m_eState != EGameState::Finished && i < iMaxSteps) {
        Update(controller);
        ++i;
    }
    return i;
}

}  // namespace game
