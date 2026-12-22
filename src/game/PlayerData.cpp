#include "game/PlayerData.h"

#include <algorithm>
#include <cmath>

#include "game/Map.h"

namespace game {

namespace {
// 0x8200fb94
constexpr int kDifficultyMultiplier[10] = {1, 1, 2, 2, 3, 3, 4, 4, 5, 5};

// The running average the review statistics use; iCount includes the new value.
float AddToAverage(float fAverage, float fValue, int iCount) {
    return std::fma(static_cast<float>(iCount - 1), fAverage, fValue) / static_cast<float>(iCount);
}
}  // namespace

int CPlayerData::RetDifficultyMultiplier(int iDifficulty) {
    if (iDifficulty < 0 || iDifficulty >= 10) return 1;
    return kDifficultyMultiplier[iDifficulty];
}

// 0x821d0200 CPlayerData::InitNewRound
void CPlayerData::InitNewRound(int iCurrentOwner, const std::vector<int>& aiOwnedTerritories) {
    m_iCurrentOwner = iCurrentOwner;
    for (SOwnerTurnData& o : m_aOwners) {
        o.iWins = 0;
        o.iStreak = 0;
        o.iUnknown2e4 = 0;
    }
    m_aSquads.clear();
    for (size_t i = 0; i < aiOwnedTerritories.size(); ++i) {
        SSquad squad;
        squad.iId = static_cast<int>(i);
        squad.aiTerritories.push_back(aiOwnedTerritories[i]);
        m_aSquads.push_back(std::move(squad));
    }
}

// 0x821cec00
int CPlayerData::RetSquadForTerritory(int iTerritory) const {
    for (const SSquad& s : m_aSquads)
        for (int t : s.aiTerritories)
            if (t == iTerritory) return s.iId;
    return -1;
}

// 0x821ceba8
int CPlayerData::RetSquadWins(int iSquadId) const {
    for (const SSquad& s : m_aSquads)
        if (s.iId == iSquadId) return s.iWins;
    return -1;
}

// 0x821cf4e8
void CPlayerData::ClearSquadWins() {
    for (SSquad& s : m_aSquads) s.iWins = 0;
}

// 0x821cef50
std::vector<SSquadLink> CPlayerData::RetSquadLinks() const {
    std::vector<SSquadLink> aLinks;
    for (const SSquad& s : m_aSquads) {
        const std::vector<int>& ai = s.aiTerritories;
        for (size_t i = 0; i < ai.size(); ++i)
            aLinks.push_back({ai[i], s.iWins != 0, i + 1 < ai.size() ? ai[i + 1] : -1, i > 0 ? ai[i - 1] : -1});
    }
    return aLinks;
}

// 0x821cf060 CPlayerData::SetGameReviewStat
void CPlayerData::AttackerWon(CMap& map, int iSquadId, int iKilled, int iPrisoners,
                              int iNewTerritory, int iDefenderDifficulty) {
    const int iMultiplier = RetDifficultyMultiplier(iDefenderDifficulty);
    for (SSquad& s : m_aSquads) {
        if (s.iId != iSquadId) continue;
        s.iWins += 1;
        s.iKilled += iKilled + iPrisoners;
        s.iPoints += iMultiplier * iPrisoners * 2 + iMultiplier * iKilled;
        // Every territory already in the squad banks a reinforcement while
        // it has room for it.
        for (int t : s.aiTerritories) {
            CTerritory& territory = map.RetTerritory(t);
            int iBanked = territory.RetReinforcements();
            if (iBanked + territory.RetNumTroops() + 1 < kMaxTroops)
                territory.SetReinforcements(iBanked + 1);
        }
        s.aiTerritories.push_back(iNewTerritory);
        if (RetBestRampage(m_iCurrentOwner) < s.iWins) {
            SetGameReviewStat(EReviewStat::RampageTroops, m_iCurrentOwner, s.iKilled);
            SetGameReviewStat(EReviewStat::RampagePoints, m_iCurrentOwner, s.iPoints);
        }
        SetGameReviewStat(EReviewStat::BestRampage, m_iCurrentOwner, s.iWins);
    }
    m_aOwners[m_iCurrentOwner].iWins += 1;
    m_aOwners[m_iCurrentOwner].iStreak += 1;
}

// 0x821ceb40
void CPlayerData::SetRampage(int iSquadId) {
    m_bRampage = false;
    for (const SSquad& s : m_aSquads) {
        if (s.iId == iSquadId && s.iWins != 0) {
            m_bRampage = true;
            break;
        }
    }
    m_iRampageSquad = iSquadId;
}

// 0x821cf3c0
int CPlayerData::EndRampage(CMap& map) {
    if (!m_bRampage) return 0;
    m_bRampage = false;
    int iCleared = 0;
    for (SSquad& s : m_aSquads) {
        if (s.iId != m_iRampageSquad) continue;
        s.iWins = 0;
        for (int t : s.aiTerritories) {
            iCleared += map.RetTerritory(t).RetReinforcements();
            map.RetTerritory(t).SetReinforcements(0);
        }
    }
    // The original resets the streak of the owner of the first squad's first
    // territory, which is the current player.
    if (!m_aSquads.empty() && !m_aSquads[0].aiTerritories.empty()) {
        int iOwner = map.RetTerritory(m_aSquads[0].aiTerritories[0]).RetOwnership();
        if (iOwner >= 0 && iOwner < kMaxOwners) m_aOwners[iOwner].iStreak = 0;
    }
    return iCleared;
}

// 0x821cf7c8 CPlayerData::SetQuarrelHistory
void CPlayerData::SetQuarrelHistory(int iActive, int iOpponent, bool bWon, bool bDefended,
                                    int iQuarrelPoints, int iBonusMultiplier) {
    int iSkill = bWon ? 90 : 15;
    if (iQuarrelPoints > 0) iSkill += bWon ? -iBonusMultiplier * iQuarrelPoints
                                           : iBonusMultiplier * iQuarrelPoints;
    if (iSkill < 15) iSkill = 15;
    else if (iSkill > 90) iSkill = 90;
    m_aHistory[iActive].push_back({iOpponent, bWon, bDefended, iSkill});
}

// 0x821ced80
int CPlayerData::RetSkill(int iOwner, int iMemory) const {
    const std::vector<SQuarrelHistoryEntry>& h = m_aHistory[iOwner];
    const int iSize = static_cast<int>(h.size());
    const int iCount = iMemory == 0 ? iSize : iMemory;
    int iSum = m_iBaseSkill;
    int iLeft = iCount;
    for (int i = iSize - 1; i >= 0 && iLeft >= 1; --i, --iLeft) iSum += h[i].iSkill;
    return iSum / (std::min(iCount, iSize) + 1);
}

// 0x821cee28
int CPlayerData::RetProjectedSkill(int iOwner, int iMemory) const {
    int m = static_cast<int>(m_aHistory[iOwner].size());
    if (m < iMemory) m = iMemory;
    return (RetSkill(iOwner, iMemory) * (m + 1) + 100) / (m + 2);
}

// 0x821cecf0
int CPlayerData::RetGrudgeTarget(int iOwner) const {
    int iResult = 0;
    for (int k = 0; k < kMaxOwners; ++k) {
        int n = 0;
        for (const SQuarrelHistoryEntry& e : m_aHistory[iOwner])
            if (e.bDefended && e.iOpponent == k) ++n;
        if (n > 0) iResult = k;
    }
    return iResult;
}

// 0x821cdea0
void CPlayerData::SetGameReviewStat(EReviewStat eStat, int iOwner, int iValue) {
    if (iOwner < 0 || iOwner >= kMaxOwners) return;
    SGameReview& review = m_aReview[iOwner];
    auto value = [&](EReviewStat e) -> int& { return review.aiValues[static_cast<size_t>(e)]; };
    switch (eStat) {
    case EReviewStat::WordsPlayed:
    case EReviewStat::GiantKills:
    case EReviewStat::LostOnTime:
    case EReviewStat::Count15:
    case EReviewStat::TurnsEnded:
    case EReviewStat::Count28:
    case EReviewStat::BackupsCalled:
        ++value(eStat);
        break;
    case EReviewStat::Place:
    case EReviewStat::PlayersBeaten:
    case EReviewStat::RampageTroops:
    case EReviewStat::RampagePoints:
    case EReviewStat::LastPrisoners:
    case EReviewStat::LastTroopsKilled:
    case EReviewStat::MatchTime:
    case EReviewStat::LastRound:
    case EReviewStat::FinalScore:
        value(eStat) = iValue;
        break;
    case EReviewStat::BestRampage:
    case EReviewStat::BiggestUpset:
        value(eStat) = std::max(value(eStat), iValue);
        break;
    case EReviewStat::Prisoners:
        value(eStat) += iValue;
        value(EReviewStat::LastPrisoners) = iValue;
        break;
    case EReviewStat::TroopsKilled:
        value(eStat) += iValue;
        value(EReviewStat::LastTroopsKilled) = iValue;
        break;
    case EReviewStat::PrisonerPoints:
    case EReviewStat::TroopsTransferred:
    case EReviewStat::AnagramsSolved:
    case EReviewStat::QuarrelPoints:
    case EReviewStat::QuarrelsWon:
    case EReviewStat::AttacksWon:
    case EReviewStat::DamageTaken:
    case EReviewStat::QuarrelScore:
        value(eStat) += iValue;
        break;
    case EReviewStat::AverageWordLength:
        review.fAverageWordLength = AddToAverage(review.fAverageWordLength, static_cast<float>(iValue),
                                                 value(EReviewStat::WordsPlayed));
        break;
    case EReviewStat::AverageAnswerTime:
        ++review.iAnswers;
        review.fAverageAnswerTime = AddToAverage(review.fAverageAnswerTime,
                                                 static_cast<float>(iValue) * 0.01f, review.iAnswers);
        break;
    case EReviewStat::AnswerTime:
        review.fAnswerTime = std::fma(static_cast<float>(iValue), 0.01f, review.fAnswerTime);
        break;
    case EReviewStat::BestWordScore:
    case EReviewStat::AverageWordScore:
    case EReviewStat::AverageBestScore:
        break;  // set by SetGameReviewStatBestWord and AddWordIQSample
    }
}

// 0x821ce3e8
int CPlayerData::RetGameReviewStat(EReviewStat eStat, int iOwner) const {
    if (iOwner < 0 || iOwner >= kMaxOwners) return 0;
    const SGameReview& review = m_aReview[iOwner];
    switch (eStat) {
    case EReviewStat::AverageWordScore: return static_cast<int>(review.fAverageWordScore + 0.5f);
    case EReviewStat::AverageBestScore: return static_cast<int>(review.fAveragePossible + 0.5f);
    case EReviewStat::AverageAnswerTime: return static_cast<int>(review.fAverageAnswerTime * 100.0f);
    case EReviewStat::AnswerTime: return static_cast<int>(review.fAnswerTime * 100.0f);
    case EReviewStat::WordsPlayed:
    case EReviewStat::QuarrelPoints:
    case EReviewStat::BiggestUpset:
    case EReviewStat::AttacksWon:
    case EReviewStat::AverageWordLength:
    case EReviewStat::DamageTaken:
    case EReviewStat::Count28:
    case EReviewStat::BackupsCalled: return 0;
    default: return review.aiValues[static_cast<size_t>(eStat)];
    }
}

// 0x821cf640
void CPlayerData::SetGameReviewStatBestWord(int iOwner, std::string_view sWord, int iScore,
                                            bool bAverage) {
    if (iOwner < 0 || iOwner >= kMaxOwners) return;
    SGameReview& review = m_aReview[iOwner];
    if (bAverage) {
        const int iWords = review.aiValues[static_cast<size_t>(EReviewStat::WordsPlayed)];
        // The original divides by zero if no quarrel was counted.
        if (iWords > 0)
            review.fAverageWordScore = AddToAverage(review.fAverageWordScore, static_cast<float>(iScore), iWords);
    }
    int& iBest = review.aiValues[static_cast<size_t>(EReviewStat::BestWordScore)];
    if (iBest >= iScore) return;
    iBest = iScore;
    review.sBestWord = sWord;
}

void CPlayerData::AddPrisoners(int iOwner, int iPrisoners) {
    SetGameReviewStat(EReviewStat::Prisoners, iOwner, iPrisoners);
}

// 0x821ce6a0
void CPlayerData::AddWordIQSample(int iOwner, int iPossible, int iAchieved) {
    if (iOwner < 0 || iOwner >= kMaxOwners) return;
    SGameReview& review = m_aReview[iOwner];
    const int iSamples = ++review.iWordIQSamples;
    review.fAveragePossible = AddToAverage(review.fAveragePossible, static_cast<float>(iPossible), iSamples);
    review.fAverageAchieved = AddToAverage(review.fAverageAchieved, static_cast<float>(iAchieved), iSamples);
}

void CPlayerData::AddQuarrelTally(int iWinner, int iLoser) {
    if (iWinner >= 0 && iWinner < kMaxOwners) ++m_aReview[iWinner].iQuarrelsWonAll;
    if (iLoser >= 0 && iLoser < kMaxOwners) ++m_aReview[iLoser].iQuarrelsLost;
}

void CPlayerData::AddTroopsLost(int iOwner, int iTroops) {
    if (iOwner >= 0 && iOwner < kMaxOwners) m_aReview[iOwner].iTroopsLost += iTroops;
}

// 0x821ce780
int CPlayerData::RetWordIQ(int iOwner) const {
    if (iOwner < 0 || iOwner >= kMaxOwners) return 0;
    const float fHalfPossible = m_aReview[iOwner].fAveragePossible * 0.5f;
    // The original divides anyway; with no samples 0/0 converts to a
    // negative integer, which the final mask turns into 0.
    // Our difference: a player who had no possible word at the start of every quarrel, and
    // made one with a backup troop, gets 2147483647 in the original.
    if (fHalfPossible == 0.0f) return 0;
    const int iIQ = static_cast<int>(m_aReview[iOwner].fAverageAchieved / fHalfPossible * 100.0f + 0.5f);
    return iIQ < 0 ? 0 : iIQ;
}

// 0x821cf8f8
std::string CPlayerData::RetWordIQRankText(int iWordIQ) {
    int iRank = 1;
    if (iWordIQ >= 200) iRank = 21;
    else if (iWordIQ > 10) iRank = (iWordIQ - 1) / 10 + 1;
    return std::string("GameStatistic_WordIQ_Rank_") + (iRank < 10 ? "0" : "") + std::to_string(iRank);
}

// 0x821d6af0
int CPlayerData::AwardWordSpoils(int iOwner, int iWordScore, bool bOnlooker) {
    if (iOwner < 0 || iOwner >= kMaxOwners || iWordScore <= 0) return 0;
    // 0x82006f6c
    const int iSpoils = bOnlooker ? static_cast<int>(static_cast<float>(iWordScore) * 0.2f) : iWordScore;
    AddSpoilsOfWar(iOwner, iSpoils);
    return iSpoils;
}

// 0x821d6c00
int CPlayerData::RetChestSpoils(int iWordScore, int iSquadWins) {
    const int iWins = std::min(iSquadWins, 4);
    const float fFactor = iWins <= 0 ? 0.5f : static_cast<float>(iWins);
    return static_cast<int>(static_cast<float>(iWordScore) * fFactor);
}

// 0x82190820
void CPlayerData::AwardWipedOutSpoils(int iWinner, int iWipedOut) {
    if (iWinner < 0 || iWinner >= kMaxOwners || iWipedOut < 0 || iWipedOut >= kMaxOwners) return;
    AddSpoilsOfWar(iWinner, RetPowerups(iWipedOut) * kSpoilsPerPowerup + RetSpoilsOfWar(iWipedOut));
}

// 0x821cdd08
void CPlayerData::AddSpoilsOfWar(int iOwner, int iSpoils) {
    SOwnerTurnData& o = m_aOwners[iOwner];
    int iTotal = o.iSpoilsOfWar + iSpoils;
    o.iPowerups += iTotal / 50;
    o.iSpoilsOfWar = iTotal % 50;
}

// 0x821cddf8 CPlayerData::SetPowerupUsed
void CPlayerData::SetPowerupUsed(int iOwner, bool bUsed) {
    SOwnerTurnData& o = m_aOwners[iOwner];
    if (bUsed && !o.bPowerupUsed) o.iPowerups -= 1;
    o.bPowerupUsed = bUsed;
}

// 0x821cea58
void CPlayerData::SetDownToOneTerritory(bool b) {
    m_bDownToOne = b;
    m_iWinsSinceDownToOne = 0;
    m_iAttacksOnSamePlayer = 0;
}

// 0x821cea78
void CPlayerData::AddWinWhileDownToOne() {
    if (m_bDownToOne) m_iWinsSinceDownToOne += 1;
}

// 0x821ceaa0 CPlayerData::SetAttacksOnSamePlayer
void CPlayerData::SetAttacksOnSamePlayer(int iAttackedOwner) {
    if (m_iLastAttackedOwner == iAttackedOwner || m_iAttacksOnSamePlayer == 0)
        m_iAttacksOnSamePlayer += 1;
    else
        m_iAttacksOnSamePlayer = 0;
    m_iLastAttackedOwner = iAttackedOwner;
}

// 0x821e09fc (CQuarrel::EnterState ShowWinner, local attacker won)
SQuarrelHistoryFlags CPlayerData::UpdateQuarrelHistory(int iDefenderOwner, int iLocalTerritories,
                                                       int iMapTerritories) {
    SQuarrelHistoryFlags f;
    AddWinWhileDownToOne();
    SetAttacksOnSamePlayer(iDefenderOwner);
    if (RetDownToOneTerritory()) f.bWasDownToOneTerritory = true;
    if (RetWinsWhileDownToOne() == 1) f.bNiceRecovery = true;
    else if (RetWinsWhileDownToOne() == 2) f.bOnTheRebound = true;
    if (RetAttacksOnSamePlayer() == 3) f.bMercyless = true;
    if (RetDownToOneTerritory() && iLocalTerritories >= iMapTerritories / 2 && !f.bMercyless) {
        SetDownToOneTerritory(false);
        f.bNiceComeback = true;
    }
    return f;
}

}  // namespace game
