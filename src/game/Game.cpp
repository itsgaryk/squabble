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
    if (m_pChallengeData) {
        // 0x821c1d20: challenge and showdown levels set the starting owners
        // and troops; CanAttack (0x821f1c90) reads the challenge flag.
        SLevelData challengeLevel = level;
        ApplyChallengeTerritories(challengeLevel, *m_pChallengeData, m_eChallengeType,
                                  m_iChallengeLevelId,
                                  m_pChallengeData->RetLevelName(m_eChallengeType, m_iChallengeLevelId));
        m_map.Create(challengeLevel);
    } else {
        m_map.Create(level);
    }
    m_map.SetChallengeMode(RetIsChallengeMode());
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
    const EGameState eFrom = m_eState;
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
        // 0x8218bd0c
        m_iChallengeCount = 0;
        m_bUnbeaten = true;
        m_bChallengeOver = false;
        m_challengeResult = SChallengeResult{};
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
        // 0x821903dc: outside challenge mode the local player's attacks are
        // counted (the showdown score, 0x8284b6fc).
        if (!RetIsChallengeMode() && m_options.iLocalOwner != kNoOwner &&
            m_map.RetTerritory(m_iFrom).RetOwnership() == m_options.iLocalOwner)
            ++m_iChallengeCount;
        break;
    case EGameState::RampageEnded:
        // 0x821ba420 -> CPlayerData 0x821cf3c0.
        m_map.RetPlayerData().EndRampage(m_map);
        break;
    case EGameState::PlayerWipedOut:
        RecordElimination(m_iDefenderOwner);
        m_map.RetPlayerData().AwardWipedOutSpoils(iCurrent, m_iDefenderOwner);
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
        // 0x82190ffc -> 0x8218d400 / 0x8218d160
        if (m_pChallengeData) EvaluateChallenge();
        break;
    }
    default:
        break;
    }
    if (m_stateListener) m_stateListener(*this, eFrom, e);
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
    // EnterState(SelectingTerritory) 0x821bbf78: nothing left to move. In
    // challenge mode the local player gets no end-of-turn prompt (0x8218fba0)
    // and is still asked.
    if (m_map.IsTurnOver(iCurrent) &&
        !(RetIsChallengeMode() && iCurrent == m_options.iLocalOwner))
        return EGameState::EndTurn;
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
    // Tutorial suspension (0x82195bdc and the per-state checks).
    if (m_eState == EGameState::TutorialSuspend) {
        if (m_bSuspendProceed) {
            m_bSuspendProceed = false;
            ChangeState(controller, m_eResumeState);
        }
        return m_eState;
    }
    if (m_bSuspendRequested && !m_bSuspendBeforeChange && m_eState == m_eSuspendState)
        return m_eState;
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
        if (m_lastQuarrel.bHasBestScores) {
            // CQuarrel 0x821dc8d8 / 0x821dc904 -> CPlayerData 0x821ce6a0.
            CPlayerData& data = m_map.RetPlayerData();
            data.AddWordIQSample(iAttacker, m_lastQuarrel.iAttackerBestScore, m_lastQuarrel.iAttackerScore);
            data.AddWordIQSample(m_iDefenderOwner, m_lastQuarrel.iDefenderBestScore,
                                 m_lastQuarrel.iDefenderScore);
        }
        {
            // Spoils of war (DECOMP-142, DECOMP-209). 50 of them make a powerup, a backup troop.
            CPlayerData& data = m_map.RetPlayerData();
            const SQuarrelResult& r = m_lastQuarrel;
            data.AwardWordSpoils(iAttacker, r.iAttackerScore, false);
            data.AwardWordSpoils(m_iDefenderOwner, r.iDefenderScore, false);
            for (const SOnlookerWord& w : r.aOnlookers) {
                if (!m_map.HasTerritories(w.iOwner)) continue;  // 0x821bb758
                data.AwardWordSpoils(w.iOwner, w.iScore, true);
                if (r.iRackLength > 0 && static_cast<int>(w.sWord.size()) == r.iRackLength)
                    data.AddSpoilsOfWar(w.iOwner, CPlayerData::kAnagramSpoils);
            }
            if (r.bAttackerSolvedAnagram) data.AddSpoilsOfWar(iAttacker, CPlayerData::kAnagramSpoils);
            if (r.bDefenderSolvedAnagram) data.AddSpoilsOfWar(m_iDefenderOwner, CPlayerData::kAnagramSpoils);
            // The squad's wins are read before AttackerWins counts this one.
            if (r.eWinner == EQuarrelWinner::Attacker)
                data.AddSpoilsOfWar(iAttacker, CPlayerData::RetChestSpoils(r.iAttackerScore,
                                                                           m_map.RetSquadWins(m_iFrom)));
        }
        m_historyFlags = SQuarrelHistoryFlags{};
        if (m_lastQuarrel.eWinner == EQuarrelWinner::Attacker && iAttacker == m_options.iLocalOwner)
            m_historyFlags = m_map.RetPlayerData().UpdateQuarrelHistory(
                m_iDefenderOwner, m_map.RetNumTerritories(iAttacker), m_map.RetNumTerritories());
        ApplyQuarrelResult(m_iFrom, m_iTo, m_lastQuarrel);
        const int iCurrent = RetCurrentPlayer();
        if (iCurrent == m_options.iLocalOwner && iCurrent != kNoOwner) {
            // 0x821927a0: the local player's attack was won when both
            // territories now share an owner.
            if (m_map.RetTerritory(m_iTo).RetOwnership() == m_map.RetTerritory(m_iFrom).RetOwnership()) {
                if (RetIsChallengeMode()) ++m_iChallengeCount;
            } else {
                m_bUnbeaten = false;
            }
        }
        if (RetIsChallengeMode() && !m_bChallengeOver) {
            // 0x821927e0: with two or more owners left, challenge mode ends
            // (Ceremony_ChallengeOver) once the current player has no
            // enemy territory joined to its own (0x821bfd08).
            int iOwnersLeft = 0;
            for (int i = 0; i < RetNumPlayers(); ++i)
                if (m_map.HasTerritories(i)) ++iOwnersLeft;
            if (iOwnersLeft > 1 && m_map.RetAttackLinks(iCurrent).empty()) m_bChallengeOver = true;
        }
        // Update 0x821953cc.
        if (m_bChallengeOver)
            eNext = EGameState::GameOver;
        else if (m_iDefenderOwner != kNoOwner && !m_map.HasTerritories(m_iDefenderOwner))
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
    ChangeState(controller, eNext);
    return m_eState;
}

// 0x82193130
void CGame::ChangeState(IGameController& controller, EGameState eNext) {
    ExitCurrentState();
    if (m_bSuspendRequested && m_bSuspendBeforeChange && eNext == m_eSuspendState) {
        m_bSuspendRequested = false;
        m_bSuspendProceed = false;
        m_eResumeState = eNext;
        const EGameState eFrom = m_eState;
        m_eState = EGameState::TutorialSuspend;  // EnterState(0x1d)
        if (m_stateListener) m_stateListener(*this, eFrom, m_eState);
        return;
    }
    EnterState(eNext);
    if (eNext == EGameState::StartTurn) controller.StartTurn(*this, RetCurrentPlayer());
}

// ---------------------------------------------------------------------------
// Challenge levels
// ---------------------------------------------------------------------------

void CGame::SetChallenge(EChallengeType eType, int iLevelId, const CChallengeData* pData) {
    m_eChallengeType = eType;
    m_iChallengeLevelId = iLevelId;
    m_pChallengeData = pData;
}

SAnagramOptions CGame::RetAnagramOptions() const {
    SAnagramOptions options;
    if (RetIsChallengeMode()) {
        options.iMinWordScore = m_pChallengeData->RetChallengeMinWordScore();
        options.bRestrictToCommon = m_iChallengeLevelId >= 6 && m_iChallengeLevelId <= 8;
    }
    if (m_options.bTutorial) options.sTutorialRack = m_sTutorialRack;
    return options;
}

// 0x8218d400 (showdown, domination) and 0x8218d160 (challenge). The level
// is complete when the game ends on the local player's turn without a draw
// (CGame +0x1ec is the current player, 0x821a2348 the local one).
void CGame::EvaluateChallenge() {
    const CChallengeData& data = *m_pChallengeData;
    const int iLocal = m_options.iLocalOwner;
    const int iCurrent = RetCurrentPlayer();
    const bool bLocalFinished = iLocal != kNoOwner && iCurrent == iLocal && !m_bDraw;
    SChallengeResult r;
    r.bValid = true;
    switch (m_eChallengeType) {
    case EChallengeType::Domination:
        r.iScore = m_map.RetPlayerData().RetWordIQ(iLocal);  // 0x821ba390
        r.bCompleted = bLocalFinished;
        break;
    case EChallengeType::Showdown:
        r.iScore = m_iChallengeCount;
        r.bCompleted = bLocalFinished;
        // 0x8218d660: a win in fewer attacks than the gold mark (possible
        // only when an opponent leaves) is scored as silver + 1.
        if (r.bCompleted && r.iScore < data.RetTreshhold(EChallengeType::Showdown, m_iChallengeLevelId, 2))
            r.iScore = data.RetTreshhold(EChallengeType::Showdown, m_iChallengeLevelId, 1) + 1;
        break;
    case EChallengeType::Challenge: {
        // Ids 0..8 count won attacks; the Prisoners levels (9..11) count
        // prisoners taken (review stat 9 of the current player).
        r.iScore = m_iChallengeLevelId >= 0 && m_iChallengeLevelId <= 8
                       ? m_iChallengeCount
                       : m_map.RetPlayerData().RetPrisoners(iCurrent);
        const bool bPassed =
            r.iScore >= data.RetTreshhold(EChallengeType::Challenge, m_iChallengeLevelId, 0);
        r.bCompleted = bLocalFinished && bPassed;
        break;
    }
    }
    r.eMedal = r.bCompleted ? data.RetMedalType(m_eChallengeType, m_iChallengeLevelId, r.iScore)
                            : EMedal::None;
    m_challengeResult = r;
}

// ---------------------------------------------------------------------------
// Tutorial
// ---------------------------------------------------------------------------

void CGame::SuspendAt(EGameState eState, bool bBeforeChange) {
    m_bSuspendBeforeChange = bBeforeChange;
    m_eSuspendState = eState;
    m_bSuspendRequested = true;
    m_bSuspendReleased = false;
}

// 0x82187cb0: the name is looked up in the state name table (0x827e3fa0).
bool CGame::SuspendAt(std::string_view sState, bool bBeforeChange) {
    for (int i = 0; i < static_cast<int>(EGameState::Total); ++i) {
        if (sState == kStateNames[i]) {
            SuspendAt(static_cast<EGameState>(i), bBeforeChange);
            return true;
        }
    }
    return false;  // "Couldn't find suspend state %s"
}

bool CGame::RetTutorialSuspended() const {
    if (m_bSuspendBeforeChange)
        return m_eState == EGameState::TutorialSuspend && !m_bSuspendProceed;
    return m_eState == m_eSuspendState && !m_bSuspendReleased && m_bSuspendRequested;
}

void CGame::TutorialProceed() {
    m_bSuspendProceed = true;
    m_eResumeState = m_eSuspendState;
    if (!m_bSuspendBeforeChange) {
        m_bSuspendReleased = true;
        m_bSuspendRequested = false;
        // 0x82187d80 also stops the territory flashing (UI).
    }
}

void CGame::SetNextAnagram(std::string_view sRack, std::string_view sWord0,
                           std::string_view sWord1, std::string_view sWord2) {
    m_sTutorialRack = std::string(sRack);
    m_asTutorialWords = {std::string(sWord0), std::string(sWord1), std::string(sWord2)};
}

std::string_view CGame::RetTutorialWord(int iSlot) const {
    if (iSlot < 0 || iSlot >= static_cast<int>(m_asTutorialWords.size())) return {};
    return m_asTutorialWords[iSlot];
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
