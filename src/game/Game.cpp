#include "game/Game.h"

#include <algorithm>
#include <utility>

#include "game/Random.h"
#include "game/WordList.h"

namespace game {

namespace {
constexpr const char* kStateNames[] = {
    "NoState", "WaitForGameStart", "StartGame", "WhoGoesFirstCeremony", "WhoGoesFirst",
    "LevelAssemble", "SuddenDeathCeremony", "SuddenDeath", "SuddenDeathResults", "StartTurn",
    "Reinforcements", "EndTurn", "SelectingTerritory", "TerritorySelected",
    "SelectingTargetTerritory", "Transfer", "ZoomToFormation", "PrepareForQuarrel", "Quarrel",
    "RampageEnded", "PlayerWipedOut", "GameOver", "GameReviewSync", "GameReview", "Finished",
    "PlayerLeft", "PlayAgain", "Leaving", "Left", "TutorialSuspend", "Total"};

constexpr float kVoteDelay = 2.0f;       // 0x82001868: a computer votes within this long
constexpr float kSuddenDeathWait = 1.0f;  // 0x82001584: after the last vote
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

bool CGame::CanAttack(int iFrom, int iTo) const {
    if (iFrom < 0 || iFrom >= m_map.RetNumTerritories()) return false;
    if (m_map.RetTerritory(iFrom).RetOwnership() != RetCurrentPlayer()) return false;
    return m_map.RetSelectionType(iFrom, iTo) == ESelectionType::Attack;
}

bool CGame::IsGameOver() const { return m_map.RetActiveOwners().size() <= 1; }

EPlayerMove IGameController::PlayTransfer(CGame& game, const SPlayerMove& move) {
    for (int i = 0; i < move.iTroops; ++i)
        if (!game.TransferTroop(true)) break;
    return EPlayerMove::Transfer;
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

void CGame::SetReviewStat(EReviewStat eStat, int iOwner, int iValue) {
    if (iOwner >= 0 && iOwner < kMaxOwners) m_map.RetPlayerData().SetGameReviewStat(eStat, iOwner, iValue);
}

// 0x82189590: who plays first is not played for here (PlayForOrder). A normal match draws a
// random order, different from the last match's unless only two play. A
// domination level starts with the first opponent and ends with seat 0. The
// others go round in seat order.
void CGame::DetermineOrder() {
    const int n = RetNumPlayers();
    if (m_options.bKeepOrder || n == 0) return;
    std::sort(m_aiOrder.begin(), m_aiOrder.end());
    if (m_options.bTrial || m_options.bTutorial ||
        (m_pChallengeData && m_eChallengeType != EChallengeType::Domination))
        return;
    if (m_pChallengeData) {
        std::rotate(m_aiOrder.begin(), m_aiOrder.begin() + 1, m_aiOrder.end());
        return;
    }
    if (!m_pRandom) return;
    const std::vector<int> aiSeats = m_aiOrder;
    bool bRepeat;
    do {
        std::vector<bool> abTaken(n, false);
        for (int i = 0; i < n; ++i) {
            int iSeat;
            do {
                iSeat = m_pRandom->RetRandInt(n - 1);
            } while (abTaken[iSeat]);
            abTaken[iSeat] = true;
            m_aiOrder[i] = aiSeats[iSeat];
        }
        bRepeat = n != 2 && n <= kMaxOwners &&
                  std::equal(m_aiOrder.begin(), m_aiOrder.end(), m_options.aiLastOrder.begin());
    } while (bRepeat);
}

// 0x82192160 CGame::ExitCurrentState
void CGame::ExitCurrentState() {
    if (m_eState == EGameState::LevelAssemble) {
        // Ceremony_LevelAssemble dropped the troops in with
        // Game.AddLittlePerson; without it they are all placed here.
        if (m_pRandom) FillStartingTroops(m_options.bStorm, *m_pRandom);
        else m_map.ResetTroopsToStart();
    } else if (m_eState == EGameState::Quarrel) {
        ExitQuarrel();
    }
}

// ExitCurrentState(Quarrel), 0x82192744
void CGame::ExitQuarrel() {
    const int iLocal = m_options.iLocalOwner;
    if (iLocal != kNoOwner && m_iAttackerOwner == iLocal) {
        // 0x821927a0: the attack was won when both territories now share an owner.
        if (m_map.RetTerritory(m_iTo).RetOwnership() == m_map.RetTerritory(m_iFrom).RetOwnership()) {
            if (RetIsChallengeMode()) ++m_iChallengeCount;
        } else {
            m_bUnbeaten = false;
        }
    }
    if (RetIsChallengeMode() && !m_bChallengeOver) {
        // 0x821927e0: with two or more owners left, challenge mode ends
        // (Ceremony_ChallengeOver) once the current player has no enemy
        // territory joined to its own (0x821bfd08).
        if (m_map.RetActiveOwners().size() > 1 && m_map.RetAttackLinks(RetCurrentPlayer()).empty()) {
            m_bChallengeOver = true;
            EvaluateChallenge();
            ScoreMatch();
        }
    }
    if (iLocal != kNoOwner && m_map.RetNumTerritories(iLocal) == 1)
        m_map.RetPlayerData().SetDownToOneTerritory(true);
}

void CGame::ClearVotes() {
    m_abVoted.fill(false);
    m_abVotePending.fill(false);
    m_fVotedTime = 0.0f;
}

void CGame::GoOnFrom(const CGame& other) {
    StateListener stateListener = std::move(m_stateListener);
    PeopleListener peopleListener = std::move(m_peopleListener);
    CRandom* pRandom = m_pRandom;
    *this = other;
    m_stateListener = std::move(stateListener);
    m_peopleListener = std::move(peopleListener);
    m_pRandom = pRandom;
}

bool CGame::RetIsPerson(int iOwner) const {
    if (iOwner < 0 || iOwner >= kMaxOwners) return false;
    if (m_options.bOnline) return m_options.abPeople[iOwner];
    return iOwner == m_options.iLocalOwner || m_options.bLocalMultiplayer;
}

bool CGame::RetEveryoneVoted() const {
    return std::all_of(m_aiOrder.begin(), m_aiOrder.end(),
                       [this](int i) { return m_abVoted[i] || !m_map.HasTerritories(i); });
}

void CGame::BeginSuddenDeath() { m_fVotedTime = 2.0f * kSuddenDeathWait; }

// 0x82188b90
void CGame::VoteSuddenDeath(int iOwner) {
    if (iOwner < 0 || iOwner >= kMaxOwners) return;
    m_abVoted[iOwner] = true;
    if (m_options.bOnline || !RetIsPerson(iOwner)) return;  // online the referee votes for the computers
    for (int i : m_aiOrder)
        if (RetIsPerson(i) && m_map.HasTerritories(i) && !m_abVoted[i]) return;
    for (int i : m_aiOrder) {
        if (m_abVoted[i] || (RetIsPerson(i) && m_map.HasTerritories(i))) continue;
        const bool bWait = m_map.HasTerritories(m_options.iLocalOwner) || m_options.bLocalMultiplayer;
        m_afVoteDelay[i] = bWait && m_pRandom ? m_pRandom->RetRandFloat(kVoteDelay) : 0.0f;
        m_abVotePending[i] = true;
    }
}

// CGame::Update 0x82193888..0x82193934 (the computers' votes) and
// 0x82193e70..0x82193f44 (the count)
bool CGame::UpdateVotes(float fDeltaTime) {
    if (m_eState != EGameState::SelectingTerritory && m_eState != EGameState::TerritorySelected &&
        m_eState != EGameState::SelectingTargetTerritory && m_eState != EGameState::Transfer)
        return false;
    for (int i : m_aiOrder) {
        if (!m_abVotePending[i]) continue;
        if (m_afVoteDelay[i] > 0.0f) {
            m_afVoteDelay[i] -= fDeltaTime;
            continue;
        }
        m_abVotePending[i] = false;
        VoteSuddenDeath(i);
    }
    if (m_eState == EGameState::TerritorySelected) return false;
    if (!RetEveryoneVoted()) return false;
    m_fVotedTime += fDeltaTime;
    return m_fVotedTime > kSuddenDeathWait;
}

// 0x8218e4a8 CGame::EnterState: the rule side effects of each state.
void CGame::EnterState(EGameState e) {
    const EGameState eFrom = m_eState;
    m_eState = e;
    const int iCurrent = RetCurrentPlayer();
    CPlayerData& data = m_map.RetPlayerData();
    switch (e) {
    case EGameState::StartGame:
        m_iRound = 0;
        m_iOrderIndex = 0;
        m_iEliminated = 0;
        m_bDraw = false;
        m_iGameWinner = kNoOwner;
        m_fElapsed = 0.0f;
        m_bSuddenDeathPlayed = false;
        // 0x8218bd0c
        m_iChallengeCount = 0;
        m_bUnbeaten = true;
        m_bChallengeOver = false;
        m_challengeResult = SChallengeResult{};
        ClearVotes();
        DetermineOrder();
        m_aiFinalOrder.assign(m_aiOrder.size(), kNoOwner);
        break;
    case EGameState::StartTurn:
        // CMap 0x821c0d10 -> CPlayerData::InitNewRound; +0x2a4 remembers the
        // territory count for the end-of-turn tally.
        m_map.InitNewRound(iCurrent);
        ClearVotes();
        m_bNoQuarrelThisTurn = true;
        m_bChallengeOver = false;
        m_iTerritoriesAtTurnStart = m_map.RetNumTerritories(iCurrent);
        break;
    case EGameState::Reinforcements:
        // 0x821bbd40 and 0x821ba428: Ceremony_Reinforcements adds the turn's
        // new troops with Game.ReinforceTerritory.
        m_map.ApplyReinforcements(iCurrent);
        m_map.StartReinforcement(iCurrent);
        ClearVotes();
        break;
    case EGameState::EndTurn:
        while (m_map.ReinforceTerritory()) {  // any the ceremony left
        }
        if (m_bNoQuarrelThisTurn) SetReviewStat(EReviewStat::TurnsEnded, iCurrent, 0);
        TellPeople(iCurrent, m_map.RetNumTerritories(iCurrent) > m_iTerritoriesAtTurnStart
                                 ? people_action::kTurnGained
                                 : people_action::kTurnNotGained);
        NextPlayer();
        SetReviewStat(EReviewStat::LastRound, RetCurrentPlayer(), m_iRound);
        break;
    case EGameState::SelectingTerritory:
        m_move = SPlayerMove{};
        break;
    case EGameState::Transfer:
        // +0x25c..+0x265: what a cancelled transfer goes back to.
        m_iFromTroops = m_map.RetTerritory(m_iFrom).RetNumTroops();
        m_iToTroops = m_map.RetTerritory(m_iTo).RetNumTroops();
        m_bFromUsed = m_map.RetTerritory(m_iFrom).RetIsUsed();
        m_bToUsed = m_map.RetTerritory(m_iTo).RetIsUsed();
        break;
    case EGameState::Quarrel:
        m_iDefenderOwner = m_map.RetTerritory(m_iTo).RetOwnership();
        m_iAttackerOwner = m_map.RetTerritory(m_iFrom).RetOwnership();
        ++m_iQuarrels;
        ClearVotes();
        m_bNoQuarrelThisTurn = false;
        // 0x821903dc: outside challenge mode the local player's attacks are
        // counted (the showdown score, 0x8284b6fc).
        if (!RetIsChallengeMode() && m_options.iLocalOwner != kNoOwner &&
            m_iAttackerOwner == m_options.iLocalOwner)
            ++m_iChallengeCount;
        break;
    case EGameState::RampageEnded:
        // 0x821ba420 -> CPlayerData 0x821cf3c0.
        data.EndRampage(m_map);
        break;
    case EGameState::PlayerWipedOut: {
        const int n = RetNumPlayers();
        SetReviewStat(EReviewStat::PlayersBeaten, m_iDefenderOwner, m_iEliminated);
        SetReviewStat(EReviewStat::Place, m_iDefenderOwner, n - m_iEliminated - 1);
        SetReviewStat(EReviewStat::MatchTime, m_iDefenderOwner, static_cast<int>(m_fElapsed));
        ++m_iEliminated;
        // meFinalOrder[players - eliminated] = the defender
        if (m_iEliminated <= n) m_aiFinalOrder[n - m_iEliminated] = m_iDefenderOwner;
        data.AwardWipedOutSpoils(iCurrent, m_iDefenderOwner);
        TellPeople(iCurrent, people_action::kWipedOut);
        break;
    }
    case EGameState::SuddenDeath:
        m_bSuddenDeathPlayed = true;
        break;
    case EGameState::SuddenDeathResults:
        SuddenDeathResults();
        break;
    case EGameState::GameOver: {
        const int n = RetNumPlayers();
        int iSurvivors = 0, iSurvivor = 0;
        for (int i = 0; i < n; ++i)
            if (!RetIsEliminated(i)) {
                ++iSurvivors;
                iSurvivor = i;
            }
        if (m_bDraw) {
            m_iGameWinner = kNoOwner;
            for (int i = 0; i < n; ++i)
                if (!RetIsEliminated(i)) TellPeople(i, people_action::kDraw);
        } else {
            m_iGameWinner = iCurrent;
            if (!m_bSuddenDeathPlayed) {
                SetReviewStat(EReviewStat::PlayersBeaten, iSurvivor, m_iEliminated);
                SetReviewStat(EReviewStat::Place, iSurvivor, n - m_iEliminated - 1);
                SetReviewStat(EReviewStat::MatchTime, iSurvivor, static_cast<int>(m_fElapsed));
                if (m_iQuarrels > 0)
                    SetReviewStat(EReviewStat::MatchTime, m_iDefenderOwner, static_cast<int>(m_fElapsed));
            }
            if (!m_aiFinalOrder.empty()) m_aiFinalOrder[0] = m_iGameWinner;
            TellPeople(iCurrent, people_action::kGameWon);
            // 0x82190ffc
            if (m_pChallengeData && iSurvivors == 1 && iSurvivor == m_options.iLocalOwner) EvaluateChallenge();
            if (iSurvivors == 1) ScoreMatch();
        }
        break;
    }
    default:
        break;
    }
    if (m_stateListener) m_stateListener(*this, eFrom, e);
}

void CGame::TellPeople(int iOwner, int iAction) const {
    if (m_peopleListener && iOwner != kNoOwner) m_peopleListener(iOwner, iAction);
}

// EnterState(EndTurn): play passes to the next player in the order that
// still holds territory; the round counter increases when the order wraps.
void CGame::NextPlayer() {
    m_map.ApplyDamage();
    const int iCount = RetNumPlayers();
    for (int i = 0; i < iCount; ++i) {
        if (++m_iOrderIndex >= iCount) {
            m_iOrderIndex = 0;
            ++m_iRound;
        }
        if (m_map.HasTerritories(m_aiOrder[m_iOrderIndex])) return;
    }
}

// 0x82186ff8: the final score is what a player ends with, a troop counting
// 50 spoils, spread over the rounds it took part in.
void CGame::ScoreMatch() {
    const CPlayerData& data = m_map.RetPlayerData();
    for (int i = 0; i < RetNumPlayers() && i < kMaxOwners; ++i) {
        int iScore = data.RetGameReviewStat(EReviewStat::QuarrelScore, i);
        if (!RetIsEliminated(i))
            iScore += (m_map.RetNumReinforcements(i) + m_map.RetNumTroops(i) + data.RetPowerups(i)) *
                          CPlayerData::kSpoilsPerPowerup +
                      data.RetOwnerData(i).iSpoilsOfWar;
        SetReviewStat(EReviewStat::FinalScore, i,
                      iScore / (data.RetGameReviewStat(EReviewStat::LastRound, i) + 1));
    }
}

// CGame::Update 0x82194a5c..0x82194de0
EGameState CGame::SelectingTerritory(IGameController& controller) {
    const int iCurrent = RetCurrentPlayer();
    // 0x82194b28: a challenge that ran out of targets goes straight to the review.
    if (m_bChallengeOver && RetIsChallengeMode() && iCurrent == m_options.iLocalOwner)
        return EGameState::GameReviewSync;
    if (m_fVotedTime > kSuddenDeathWait) return EGameState::SuddenDeathCeremony;
    // EnterState(SelectingTerritory) 0x821bbf78: nothing left to move ends a
    // computer's turn. The local player only gets the end-of-turn prompt for
    // it (0x8218fba0), in challenge mode not even that.
    const bool bPrompted = m_options.bOnline ? RetIsPerson(iCurrent) : iCurrent == m_options.iLocalOwner;
    if (m_map.IsTurnOver(iCurrent) && !bPrompted)
        return EGameState::Reinforcements;
    m_move = controller.ChooseMove(*this, iCurrent);
    const int n = m_map.RetNumTerritories();
    if (m_move.eType == EPlayerMove::EndTurn || m_move.eType == EPlayerMove::Cancel ||
        m_move.iFrom < 0 || m_move.iFrom >= n || !m_map.IsSelectable(m_move.iFrom, iCurrent))
        return EGameState::Reinforcements;
    if (m_move.eType != EPlayerMove::Select) {
        const ESelectionType eWant =
            m_move.eType == EPlayerMove::Attack ? ESelectionType::Attack : ESelectionType::Transfer;
        if (m_move.iTo < 0 || m_move.iTo >= n || m_map.RetSelectionType(m_move.iFrom, m_move.iTo) != eWant)
            return EGameState::Reinforcements;
    }
    m_iFrom = m_move.iFrom;
    m_iTo = -1;
    return EGameState::TerritorySelected;
}

// CGame::Update 0x82194e4c..0x821952cc
EGameState CGame::SelectingTarget(IGameController& controller) {
    if (m_fVotedTime > kSuddenDeathWait) return EGameState::SuddenDeathCeremony;
    if (m_move.eType == EPlayerMove::Select) {
        m_move = controller.ChooseTarget(*this, RetCurrentPlayer(), m_iFrom);
        if (m_move.eType == EPlayerMove::EndTurn) return EGameState::Reinforcements;
        if (m_move.eType != EPlayerMove::Attack && m_move.eType != EPlayerMove::Transfer)
            return EGameState::SelectingTerritory;
        if (m_move.iTo < 0 || m_move.iTo >= m_map.RetNumTerritories()) return EGameState::SelectingTerritory;
    }
    switch (m_map.RetSelectionType(m_iFrom, m_move.iTo)) {
    case ESelectionType::Attack:
        m_iTo = m_move.iTo;
        return EGameState::ZoomToFormation;
    case ESelectionType::Transfer:
        m_iTo = m_move.iTo;
        return EGameState::Transfer;
    default:
        return EGameState::SelectingTerritory;
    }
}

// 0x821889f0
bool CGame::TransferTroop(bool bOut) {
    if (m_eState != EGameState::Transfer) return false;
    return bOut ? m_map.TransferTroop(m_iFrom, m_iTo) : m_map.TransferTroop(m_iTo, m_iFrom);
}

// CGame::Update 0x821952d0, 0x82188850 (confirm) and 0x821887c0 (cancel)
EGameState CGame::Transfer(IGameController& controller) {
    if (m_fVotedTime > kSuddenDeathWait) return EGameState::SuddenDeathCeremony;
    const EPlayerMove eDone = controller.PlayTransfer(*this, m_move);
    CTerritory& from = m_map.RetTerritory(m_iFrom);
    CTerritory& to = m_map.RetTerritory(m_iTo);
    const bool bUnchanged = from.RetNumTroops() == m_iFromTroops && to.RetNumTroops() == m_iToTroops;
    if (eDone == EPlayerMove::Cancel || (eDone == EPlayerMove::Transfer && bUnchanged)) {
        // 0x821bb900
        from.SetNumTroops(m_iFromTroops);
        to.SetNumTroops(m_iToTroops);
        from.SetUsed(m_bFromUsed);
        to.SetUsed(m_bToUsed);
    } else if (eDone == EPlayerMove::Transfer) {
        SetReviewStat(EReviewStat::TroopsTransferred, RetCurrentPlayer(), m_iFromTroops - from.RetNumTroops());
    }
    return eDone == EPlayerMove::EndTurn ? EGameState::Reinforcements : EGameState::SelectingTerritory;
}

// KEEP(order-battle): the best score plays first, and of two that are equal the faster. Troops don't count. Players
// who are still equal, such as those without a word, keep the order that was drawn.
void CGame::PlayForOrder(IGameController& controller) {
    std::vector<int> aiOwners = m_aiOrder;
    std::sort(aiOwners.begin(), aiOwners.end());
    std::vector<SSuddenDeathEntry> aEntries = controller.PlayMultiQuarrel(*this, aiOwners, false);
    CQuarrel::RankSuddenDeath(aEntries);
    const auto rank = [&aEntries](int iOwner) {
        const auto it = std::find_if(aEntries.begin(), aEntries.end(),
                                     [iOwner](const SSuddenDeathEntry& e) { return e.iOwner == iOwner; });
        return it == aEntries.end() ? 0.0f : it->fRank;
    };
    std::vector<int> aiOrder = m_aiOrder;
    std::stable_sort(aiOrder.begin(), aiOrder.end(), [&rank](int a, int b) { return rank(a) > rank(b); });
    SetPlayerOrder(std::move(aiOrder));
}

void CGame::PlaySuddenDeath(IGameController& controller) {
    std::vector<int> aiOwners;
    for (int iOwner : m_aiOrder)
        if (!RetIsEliminated(iOwner)) aiOwners.push_back(iOwner);
    m_aSuddenDeath = controller.PlayMultiQuarrel(*this, aiOwners, true);
    for (SSuddenDeathEntry& e : m_aSuddenDeath) {
        e.bHasTerritories = m_map.HasTerritories(e.iOwner);
        e.iMultiplier = CQuarrel::RetSuddenDeathMultiplier(  // 0x821d6a70
            m_map.RetPlayerData().RetPowerups(e.iOwner), m_map.RetNumTroops(e.iOwner),
            m_map.RetNumReinforcements(e.iOwner));
    }
    CQuarrel::RankSuddenDeath(m_aSuddenDeath);
}

// EnterState(SuddenDeathResults), 0x8218ed50: the places, best score first,
// then the players who were already out. Nobody scoring is a draw, and so is
// a tie for first.
void CGame::SuddenDeathResults() {
    const int n = std::min(RetNumPlayers(), kMaxOwners);
    if (n == 0) return;
    std::vector<int> aiOrder;
    std::vector<float> afRank;
    for (const SSuddenDeathEntry& e : m_aSuddenDeath) {
        aiOrder.push_back(e.iOwner);
        afRank.push_back(e.fRank);
    }
    for (int i = static_cast<int>(aiOrder.size()); i < n; ++i) {
        aiOrder.push_back(m_aiFinalOrder[i]);
        afRank.push_back(0.0f);
    }
    const bool bNobodyScored = std::none_of(afRank.begin(), afRank.end(), [](float f) { return f >= 1.0f; });
    m_bDraw = bNobodyScored;
    int iPlace = bNobodyScored ? n - 1 : n;
    bool bBelowFailed = false;  // the player below did not score either
    for (int i = n - 1; i >= 0; --i) {
        const int iOwner = aiOrder[i];
        if (RetIsEliminated(iOwner)) {
            --iPlace;
            m_aiPlaces[i] = i;
        } else {
            const bool bTied = bNobodyScored || (bBelowFailed && afRank[i] < 1.0f) ||
                               (i < n - 1 && afRank[i + 1] == afRank[i]);
            if (bTied) {
                m_aiPlaces[i] = iPlace;
            } else {
                --iPlace;
                m_aiPlaces[i] = n == 4 && i == 1 && iPlace == 2 && afRank[1] == afRank[0] ? 2 : i;
            }
            SetReviewStat(EReviewStat::PlayersBeaten, iOwner, n - i - 1);
            if (m_iEliminated + 1 < n) ++m_iEliminated;
            SetReviewStat(EReviewStat::MatchTime, iOwner, static_cast<int>(m_fElapsed));
            bBelowFailed = afRank[i] < 1.0f;
        }
        SetReviewStat(EReviewStat::Place, iOwner, m_aiPlaces[i]);
        m_aiFinalOrder[i] = iOwner;
    }
    if (!m_bDraw) m_bDraw = std::find(m_aiPlaces.begin(), m_aiPlaces.begin() + n, 0) == m_aiPlaces.begin() + n;
    const auto it = std::find(m_aiOrder.begin(), m_aiOrder.end(), aiOrder[0]);
    if (it != m_aiOrder.end()) m_iOrderIndex = static_cast<int>(it - m_aiOrder.begin());
}

// Update 0x82195540: the match goes on while two or more owners survive, unless a local player was wiped
// out in a single-screen match. Online it goes on until the last person is out.
bool CGame::RetWinnerIsForced() const {
    if (m_map.RetActiveOwners().size() <= 1 || m_options.bLocalMultiplayer) return false;
    if (m_options.bOnline)
        return std::none_of(m_aiOrder.begin(), m_aiOrder.end(),
                            [this](int i) { return RetIsPerson(i) && !RetIsEliminated(i); });
    return std::any_of(m_aiOrder.begin(), m_aiOrder.end(),
                       [this](int i) { return i == m_options.iLocalOwner && RetIsEliminated(i); });
}

// 0x8218ad50: the local player is out, so the rest is not played. Each
// computer player's word score is multiplied by its troops and powerups; the
// lowest drop out until one is left, who becomes the current player.
void CGame::ForceWinner(IGameController& controller) {
    const int n = std::min(RetNumPlayers(), kMaxOwners);
    std::vector<int> aiOwners;
    for (int i = 0; i < n; ++i)
        if (i != m_options.iLocalOwner && !RetIsEliminated(i)) aiOwners.push_back(i);
    std::array<int, kMaxOwners> aiScores{};
    for (const SSuddenDeathEntry& e : controller.PlayMultiQuarrel(*this, aiOwners, false))
        aiScores[e.iOwner] = (m_map.RetPlayerData().RetPowerups(e.iOwner) + m_map.RetNumTroops(e.iOwner)) *
                             CWordList::RetScoreForWord(e.sWord);
    while (m_iEliminated < n - 1 && aiOwners.size() > 1) {
        const auto lowest = std::min_element(aiOwners.begin(), aiOwners.end(),
                                             [&](int a, int b) { return aiScores[a] < aiScores[b]; });
        const int iOut = *lowest;
        aiOwners.erase(lowest);
        SetReviewStat(EReviewStat::PlayersBeaten, iOut, m_iEliminated);
        SetReviewStat(EReviewStat::Place, iOut, n - m_iEliminated - 1);
        SetReviewStat(EReviewStat::MatchTime, iOut, static_cast<int>(m_fElapsed));
        ++m_iEliminated;
        m_aiFinalOrder[n - m_iEliminated] = iOut;
    }
    if (aiOwners.empty()) return;
    const auto it = std::find(m_aiOrder.begin(), m_aiOrder.end(), aiOwners[0]);
    if (it != m_aiOrder.end()) m_iOrderIndex = static_cast<int>(it - m_aiOrder.begin());
}

// The quarrel's outcome: the words' statistics and spoils, then the map.
void CGame::ApplyQuarrel(IGameController& controller) {
    m_lastQuarrel = controller.PlayQuarrel(*this, m_iFrom, m_iTo);
    const int iAttacker = m_iAttackerOwner;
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
    // No winner (Ceremony_NoWords): nothing changes.
    if (m_lastQuarrel.eWinner == EQuarrelWinner::Attacker) m_map.AttackerWins(m_iFrom, m_iTo);
    else if (m_lastQuarrel.eWinner == EQuarrelWinner::Defender) m_map.DefenderWins(m_iFrom, m_iTo);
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
        eNext = m_options.bBattleForOrder ? EGameState::WhoGoesFirstCeremony : EGameState::WhoGoesFirst;
        break;
    case EGameState::WhoGoesFirstCeremony:
        PlayForOrder(controller);
        eNext = EGameState::WhoGoesFirst;
        break;
    case EGameState::WhoGoesFirst: eNext = EGameState::LevelAssemble; break;
    case EGameState::LevelAssemble: eNext = EGameState::StartTurn; break;
    case EGameState::StartTurn: eNext = EGameState::SelectingTerritory; break;
    case EGameState::Reinforcements: eNext = EGameState::EndTurn; break;
    case EGameState::SelectingTerritory: eNext = SelectingTerritory(controller); break;
    case EGameState::TerritorySelected: eNext = EGameState::SelectingTargetTerritory; break;
    case EGameState::SelectingTargetTerritory: eNext = SelectingTarget(controller); break;
    case EGameState::Transfer: eNext = Transfer(controller); break;
    case EGameState::ZoomToFormation: eNext = EGameState::PrepareForQuarrel; break;
    case EGameState::PrepareForQuarrel: eNext = EGameState::Quarrel; break;
    case EGameState::Quarrel:
        ApplyQuarrel(controller);
        // Update 0x821953cc.
        if (!m_map.HasTerritories(m_iDefenderOwner)) eNext = EGameState::PlayerWipedOut;
        else if (m_map.RetPlayerData().RetIsRampage()) eNext = EGameState::RampageEnded;
        else eNext = EGameState::SelectingTerritory;
        break;
    case EGameState::RampageEnded: eNext = EGameState::SelectingTerritory; break;
    case EGameState::PlayerWipedOut: {
        const bool bForced = RetWinnerIsForced();
        if (!bForced && !IsGameOver()) {
            eNext = EGameState::SelectingTerritory;
            break;
        }
        // With the local player out and one computer left, ForceWinner only makes that one the current player.
        const bool bLocalOut = !m_options.bOnline && !m_options.bLocalMultiplayer &&
                               std::any_of(m_aiOrder.begin(), m_aiOrder.end(), [this](int i) {
                                   return i == m_options.iLocalOwner && RetIsEliminated(i);
                               });
        if (bForced || bLocalOut) ForceWinner(controller);
        eNext = EGameState::GameOver;
        break;
    }
    case EGameState::EndTurn: eNext = EGameState::StartTurn; break;
    case EGameState::SuddenDeathCeremony: eNext = EGameState::SuddenDeath; break;
    case EGameState::SuddenDeath:
        PlaySuddenDeath(controller);
        eNext = EGameState::SuddenDeathResults;
        break;
    case EGameState::SuddenDeathResults: eNext = EGameState::GameOver; break;
    case EGameState::GameOver: eNext = EGameState::GameReviewSync; break;
    case EGameState::GameReviewSync: eNext = EGameState::GameReview; break;
    case EGameState::GameReview: eNext = EGameState::Finished; break;
    default:
        return m_eState;
    }
    // +0x2d0 match clock
    if (m_eState != EGameState::GameOver && m_eState != EGameState::GameReview &&
        m_eState != EGameState::SuddenDeathResults)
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
