// Rules of CQuarrel (..\Source\CQuarrel.cpp) reconstructed from the Xbox 360
// executable. See Quarrel.h.
#include "game/Quarrel.h"

#include <cmath>
#include <utility>

#include "game/Random.h"
#include "game/WordList.h"

namespace game {

namespace {

// 0x827e47c8 CQuarrel state names.
constexpr const char* kStateNames[] = {
    "NoState", "WaitingToStart", "ShowingFaceOffCeremony", "ZoomToFormation",
    "ShowingStartCeremony", "Selecting", "Jumble", "BadWordEntered", "WaitForAllPlayers",
    "TransitionAfterBothWords", "DropAttackerCards", "DropDefenderCards", "ShowAttackerWord",
    "ShowDefenderWord", "ShowWinner", "Attack", "Death", "ZoomOutTransfer", "Transfer",
    "Celebrate", "PrisonerExchange", "Rewards", "ZoomOut",
    "Finished", "TutorialSuspend"};

// 0x82010fe0: length bonus, indexed [(attacker troops - 1) * 8 + (length - 1)].
constexpr int kLengthBonus[8][8] = {
    {0, 0, 0, 0, 0, 0, 0, 0},       {0, 0, 0, 0, 0, 0, 0, 0},
    {-1, 0, 1, 0, 0, 0, 0, 0},      {-2, 0, 0, 1, 0, 0, 0, 0},
    {-3, -1, 0, 0, 2, 0, 0, 0},     {-4, -3, -1, 0, 1, 3, 0, 0},
    {-5, -4, -3, -1, 0, 2, 5, 0},   {-6, -4, -3, -2, -1, 0, 4, 8}};

constexpr float kExactTieAdjust = 0.05f;   // 0x821dda78: breaks exact time ties
constexpr float kTimeDiffBreak = 3.0f;     // StaleMateTimeDiffBreak threshold
constexpr int kHighScore = 25;             // HighScoringWin threshold
constexpr float kSuddenDeathTime = 30.0f;  // rank = score + (30 - time) * 0.01

// 0x821d4a88: points for a word's average letter score.
int RetAverageLetterPoints(int iScore, int iLength) {
    float fAverage = 0.0f;
    if (iLength >= 1) fAverage = static_cast<float>(iScore) / static_cast<float>(iLength);
    int iRounded = static_cast<int>(fAverage + 0.5f);
    return iRounded > 14 ? 15 : iRounded - 1;
}

// Common prefix over the shorter word, longer word one letter longer and
// ending in 's' (CheekyWin).
bool IsPluralOf(const std::string& a, const std::string& b) {
    const std::string& sShort = a.size() < b.size() ? a : b;
    const std::string& sLong = a.size() < b.size() ? b : a;
    if (sLong.size() != sShort.size() + 1) return false;
    if (sLong.compare(0, sShort.size(), sShort) != 0) return false;
    char c = sLong.back();
    return c == 's' || c == 'S';
}

}  // namespace

const char* RetQuarrelStateName(EQuarrelState e) {
    int i = static_cast<int>(e);
    if (i < 0 || i >= static_cast<int>(EQuarrelState::Total)) return "";
    return kStateNames[i];
}

// 0x821d9470
std::string CQuarrel::ChooseAnagram(CWordList& wordList, CRandom& rng,
                                    const SAnagramOptions& options) {
    int iRoll = rng.RetRandInt(99);
    float fMaxRating = 2.0f;
    if (iRoll + 1 > 85 && !options.bRestrictToCommon) fMaxRating = 3.0f;
    if (options.bFreeTrial) fMaxRating = 2.0f;
    return wordList.RetRandomAnagram(fMaxRating, 8, options.iMinWordScore, rng);
}

void CQuarrel::ShuffleLetters(std::string& sRack, CRandom& rng) {
    int iLength = static_cast<int>(sRack.size());
    for (int i = 0; i < iLength; ++i) {
        int j = rng.RetRandInt(iLength - 1);
        std::swap(sRack[j], sRack[i]);
    }
}

// 0x821dda78 CQuarrel::EnterState(WaitingToStart), rack jumble.
std::string CQuarrel::GenerateRack(CWordList& wordList, CRandom& rng,
                                   const SAnagramOptions& options, std::string* pAnagram) {
    if (!options.sTutorialRack.empty()) {
        if (pAnagram) *pAnagram = options.sTutorialRack;
        return options.sTutorialRack;
    }
    for (;;) {
        std::string sAnagram = ChooseAnagram(wordList, rng, options);
        if (sAnagram.empty()) {  // no usable max-list word (the original would hang)
            if (pAnagram) pAnagram->clear();
            return {};
        }
        std::string sRack = sAnagram;
        int iTries = 0;
        bool bGaveUp = false;
        do {
            do {
                ShuffleLetters(sRack, rng);
                ++iTries;
                if (iTries > 49) {  // "Over 50 tries"
                    bGaveUp = true;
                    break;
                }
            } while (wordList.IsValidWord(sRack, 3.0f));
            if (bGaveUp) break;
        } while (wordList.ContainsOffensiveWord(sRack, static_cast<int>(sRack.size())));
        if (!bGaveUp) {
            if (pAnagram) *pAnagram = sAnagram;
            return sRack;
        }
    }
}

// 0x821dda78 CQuarrel::EnterState(ShowWinner), two-player branch.
SQuarrelResult CQuarrel::Resolve(SQuarrelSide attacker, SQuarrelSide defender, int iRackLength) {
    SQuarrelResult r;
    r.iRackLength = iRackLength;
    if (attacker.sWord.empty() && defender.sWord.empty()) {
        r.bNoWords = true;  // Ceremony_NoWords, no winner
        r.fAttackerTime = attacker.fTime;
        r.fDefenderTime = defender.fTime;
        return r;
    }
    int a = CWordList::RetScoreForWord(attacker.sWord);
    int d = CWordList::RetScoreForWord(defender.sWord);
    r.iAttackerScore = a;
    r.iDefenderScore = d;

    if (a == d && attacker.fTime == defender.fTime) {
        if (!attacker.bFlag08 || defender.bFlag08) attacker.fTime -= kExactTieAdjust;
        else defender.fTime -= kExactTieAdjust;
    }
    r.fAttackerTime = attacker.fTime;
    r.fDefenderTime = defender.fTime;

    if (a > d) r.eWinner = EQuarrelWinner::Attacker;
    else if (a < d) r.eWinner = EQuarrelWinner::Defender;
    else r.eWinner = defender.fTime <= attacker.fTime ? EQuarrelWinner::Defender
                                                       : EQuarrelWinner::Attacker;

    int iDiff = a - d;
    if (iDiff == 0) r.iCeremony = 0;
    else if (iDiff == 1) r.iCeremony = 3;
    else if (iDiff >= 2 && iDiff <= 5) r.iCeremony = 4;
    else if (iDiff >= 6) r.iCeremony = 5;
    else if (iDiff == -1) r.iCeremony = 2;
    else if (iDiff >= -5) r.iCeremony = 1;
    else r.iCeremony = 0;
    int iAbs = iDiff < 0 ? -iDiff : iDiff;
    r.iMagnitude = iAbs <= 1 ? 0 : (iAbs <= 5 ? 1 : 2);

    if (a == d) {
        r.bDecidedOnTime = true;
        r.bIdenticalWords = attacker.sWord == defender.sWord;
        r.bStaleMateTimeDiffBreak = std::fabs(attacker.fTime - defender.fTime) >= kTimeDiffBreak;
    }

    r.bBattleOfGiants = attacker.iTroops >= 7 && defender.iTroops >= 7;
    r.bDavidVsGoliath = (attacker.iTroops >= 7 && defender.iTroops <= 3) ||
                        (defender.iTroops >= 7 && attacker.iTroops <= 3);
    r.bCheekyWin = IsPluralOf(attacker.sWord, defender.sWord);
    int iLenA = static_cast<int>(attacker.sWord.size());
    int iLenD = static_cast<int>(defender.sWord.size());
    r.bAttackerSolvedAnagram = iLenA > 0 && iLenA == iRackLength;
    r.bDefenderSolvedAnagram = iLenD > 0 && iLenD == iRackLength;
    r.bHighScoringWin = a > kHighScore || d > kHighScore || iLenA == iRackLength ||
                        iLenD == iRackLength;

    int iWinnerTroops = r.eWinner == EQuarrelWinner::Attacker ? attacker.iTroops : defender.iTroops;
    int iLoserTroops = r.eWinner == EQuarrelWinner::Attacker ? defender.iTroops : attacker.iTroops;
    r.bGiantKiller = iWinnerTroops + 3 <= iLoserTroops;
    r.bGiantKillerAchievement = iWinnerTroops + 4 <= iLoserTroops;

    r.iAttackerPoints = RetQuarrelPoints(attacker.sWord, attacker.iTroops);
    r.iDefenderPoints = RetQuarrelPoints(defender.sWord, attacker.iTroops);
    return r;
}

int CQuarrel::RetQuarrelPoints(std::string_view sWord, int iAttackerTroops) {
    int iLength = static_cast<int>(sWord.size());
    int iPoints = RetAverageLetterPoints(CWordList::RetScoreForWord(sWord), iLength);
    if (iAttackerTroops >= 1 && iAttackerTroops <= 8 && iLength >= 1 && iLength <= 8)
        iPoints += kLengthBonus[iAttackerTroops - 1][iLength - 1];
    return iPoints;
}

// 0x821dae50
int CQuarrel::RetBestWordScore(const std::vector<std::string>& asWords, int iMaxLength,
                               std::string* pBestWord) {
    int iBest = 0;
    const std::string* pBest = nullptr;
    for (const std::string& s : asWords) {
        if (static_cast<int>(s.size()) > iMaxLength) continue;
        int iScore = CWordList::RetScoreForWord(s);
        if (!pBest || iScore > iBest) {
            iBest = iScore;
            pBest = &s;
        }
    }
    if (pBestWord) *pBestWord = pBest ? *pBest : std::string();
    return iBest;
}

// 0x821dc8bc, 0x821dc8e8
void CQuarrel::SetBestScores(SQuarrelResult& result, const CWordList& wordList,
                             std::string_view sRack, int iAttackerStartTroops,
                             int iDefenderStartTroops) {
    const std::vector<std::string> asWords =
        wordList.RetWordsFromLetters(wordList.RetMaxRating(), sRack, static_cast<int>(sRack.size()));
    result.iAttackerBestScore = RetBestWordScore(asWords, iAttackerStartTroops);
    result.iDefenderBestScore = RetBestWordScore(asWords, iDefenderStartTroops);
    result.bHasBestScores = true;
}

// 0x821dda78 CQuarrel::EnterState(ShowWinner), multi-player branch.
ESuddenDeathOutcome CQuarrel::RankSuddenDeath(std::vector<SSuddenDeathEntry>& entries,
                                              bool* pStaleMateTimeDiffBreak) {
    if (pStaleMateTimeDiffBreak) *pStaleMateTimeDiffBreak = false;
    bool bAnyWord = false;
    for (SSuddenDeathEntry& e : entries) {
        e.iScore = CWordList::RetScoreForWord(e.sWord) * e.iMultiplier;  // 0x821d6a70
        float fTimeBonus = static_cast<float>(
            static_cast<double>(kSuddenDeathTime - e.fTime) * static_cast<double>(0.01f));
        e.fRank = static_cast<float>(static_cast<double>(fTimeBonus) + e.iScore);
        if (e.iScore == 0) e.fRank = e.bHasTerritories ? 0.1f : 0.0f;
        if (!e.sWord.empty()) bAnyWord = true;
    }
    for (size_t i = 0; i < entries.size(); ++i)
        for (size_t j = i + 1; j < entries.size(); ++j)
            if (entries[i].fRank < entries[j].fRank) std::swap(entries[i], entries[j]);
    if (!bAnyWord) return ESuddenDeathOutcome::NoWords;
    if (entries.size() < 2) return ESuddenDeathOutcome::Ranked;

    bool bTie = false;
    for (size_t j = 1; j < entries.size(); ++j) {
        if (entries[j].iScore != entries[0].iScore) continue;
        if (!bTie && pStaleMateTimeDiffBreak)
            *pStaleMateTimeDiffBreak =
                std::fabs(entries[0].fTime - entries[j].fTime) >= kTimeDiffBreak;
        bTie = true;
    }
    if (!bTie) return ESuddenDeathOutcome::Ranked;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].iScore != entries[0].iScore) continue;
        for (size_t j = i + 1; j < entries.size(); ++j)
            if (entries[j].iScore == entries[0].iScore && entries[j].sWord == entries[i].sWord)
                return ESuddenDeathOutcome::IdenticalWords;
    }
    return ESuddenDeathOutcome::Stalemate;
}

}  // namespace game
