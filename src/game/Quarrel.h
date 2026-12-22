#pragma once
// CQuarrel: the anagram battle (..\Source\CQuarrel.cpp), rules only.
//
// A quarrel starts when a player attacks a neighbouring territory. Both sides
// get the same jumbled 8-letter rack (an 8-letter word from the max list) and
// each may spell a word using at most as many letters as it has troops in its
// territory. Words score the sum of their letter scores. The higher score
// wins; on equal scores the faster answer wins (equal times favour the
// attacker by 0.05s unless only the attacker has the +0x08 player flag set).
// The map then changes as CMap::AttackerWins / DefenderWins describe.
//
// The original runs this as a state machine with ceremonies (CQuarrel::
// EnterState 0x821dda78); the decisions it makes are exposed here as plain
// functions so the UI and scripting layers can drive the presentation.
#include <string>
#include <string_view>
#include <vector>

namespace game {

class CRandom;
class CWordList;

// CQuarrel::EState names (table at 0x827e47c8), used by Tutorial.lua's
// Quarrel.SuspendAt and by the scripting layer.
enum class EQuarrelState {
    NoState, WaitingToStart, ShowingFaceOffCeremony, ZoomToFormation, ShowingStartCeremony,
    Selecting, Jumble, BadWordEntered, WaitForAllPlayers, TransitionAfterBothWords,
    DropAttackerCards, DropDefenderCards, ShowAttackerWord, ShowDefenderWord, ShowWinner,
    Attack, Death, ZoomOutTransfer, Transfer, Celebrate, PrisonerExchange, Rewards, ZoomOut,
    Finished, TutorialSuspend, Total
};
const char* RetQuarrelStateName(EQuarrelState e);

enum class EQuarrelWinner { None = 0, Attacker = 1, Defender = 2 };

// Ceremony_* names indexed by SQuarrelResult::iCeremony (0x827e47b0), from
// the attacker's point of view (the original flips it, 5 - i, when the local
// player is the defender).
inline constexpr const char* kQuarrelCeremonies[6] = {
    "Ceremony_LostQuarrelWell", "Ceremony_LostQuarrel",  "Ceremony_LostQuarrelJust",
    "Ceremony_WonQuarrelJust",  "Ceremony_WonQuarrel",   "Ceremony_WonQuarrelWell"};

struct SAnagramOptions {
    // 0x821d9470: normally the rack word is limited to rating 2 (common
    // words), with a 15% chance of allowing rating 3.
    bool bFreeTrial = false;           // always rating 2
    bool bRestrictToCommon = false;    // challenge mode with match type 7 or 8
    int iMinWordScore = 10;            // 10, or the challenge minimum (15)
    std::string sTutorialRack;         // Game.SetNextAnagram: fixed rack
};

struct SQuarrelSide {
    std::string sWord;      // empty if no word was submitted
    float fTime = 0.0f;     // seconds taken to submit (+0x168 + owner * 4)
    int iTroops = 0;        // troops in the side's territory (+0x13c / +0x140)
    bool bFlag08 = false;   // CPlayer +0x08 (decides exact time ties)
};

// A player who is not in the quarrel but builds a word from the same rack
// (CQuarrel non-quarrel words, 0x821d5858 GetNonQuarrelWordPoints).
struct SOnlookerWord {
    int iOwner = -1;
    std::string sWord;
    int iScore = 0;  // letter score of a valid word, else 0
};

struct SQuarrelResult {
    EQuarrelWinner eWinner = EQuarrelWinner::None;
    bool bNoWords = false;              // neither side made a word (Ceremony_NoWords)
    int iAttackerScore = 0;
    int iDefenderScore = 0;
    float fAttackerTime = 0.0f;         // after the 0.05s exact-tie adjustment
    float fDefenderTime = 0.0f;
    bool bDecidedOnTime = false;        // equal scores, faster answer won
    bool bIdenticalWords = false;       // ... with the same word
    bool bStaleMateTimeDiffBreak = false;  // equal scores, times >= 3s apart
    int iCeremony = 0;                  // index into kQuarrelCeremonies
    int iMagnitude = 0;                 // 0 just, 1 normal, 2 well
    // Quarrel.Ret* flags read by ceremonies.lua.
    bool bBattleOfGiants = false;       // both sides have 7+ troops
    bool bDavidVsGoliath = false;       // 7+ troops against 3 or fewer
    bool bCheekyWin = false;            // one word is the other plus 's'
    bool bHighScoringWin = false;       // a score over 25 or a word using the whole rack
    bool bGiantKiller = false;          // winner had 3+ fewer troops than the loser
    bool bGiantKillerAchievement = false;  // ... 4+ fewer
    int iAttackerPoints = 0;            // RetQuarrelPoints for the attacker's word
    int iDefenderPoints = 0;
    // The best score each side could have made with its troops, for Word IQ
    // (CPlayerData::AddWordIQSample). SetBestScores fills them; without it CGame
    // adds no sample.
    bool bHasBestScores = false;
    int iAttackerBestScore = 0;
    int iDefenderBestScore = 0;
    std::vector<SOnlookerWord> aOnlookers;  // words of the players watching
    int iRackLength = 0;
    bool bAttackerSolvedAnagram = false;  // the word uses the whole rack (+0x200 + owner, 0x821d6af0)
    bool bDefenderSolvedAnagram = false;
};

// One player's entry in a multi-player quarrel (who-goes-first and sudden
// death), ranked by score + (30 - time) / 100.
struct SSuddenDeathEntry {
    int iOwner = 0;
    std::string sWord;
    float fTime = 0.0f;
    bool bHasTerritories = true;
    // 0x821d6a70 scores a word as RetScoreForWord(word) * this multiplier:
    // CPlayerData +0x2ec[owner] + CMap::RetNumTroops(owner) +
    // CMap::RetNumReinforcements(owner) (see RetSuddenDeathMultiplier).
    int iMultiplier = 1;
    int iScore = 0;      // filled by RankSuddenDeath
    float fRank = 0.0f;  // filled by RankSuddenDeath
};

enum class ESuddenDeathOutcome { Ranked, Stalemate, IdenticalWords, NoWords };

class CQuarrel {
public:
    // 0x821d9470: picks the 8-letter word the rack is made from.
    static std::string ChooseAnagram(CWordList& wordList, CRandom& rng,
                                     const SAnagramOptions& options);
    // EnterState(WaitingToStart): chooses an anagram and shuffles it until
    // the rack is not itself a word and contains no offensive word, choosing
    // a new anagram after 50 failed shuffles. Returns the jumbled rack;
    // *pAnagram receives the word it came from.
    static std::string GenerateRack(CWordList& wordList, CRandom& rng,
                                    const SAnagramOptions& options,
                                    std::string* pAnagram = nullptr);
    // One shuffle pass: swap(rack[RandInt(n-1)], rack[i]) for each i.
    static void ShuffleLetters(std::string& sRack, CRandom& rng);

    // 0x821dda78 CQuarrel::EnterState(ShowWinner): decides the quarrel. iRackLength is
    // the number of letters on the rack (+0x224, 8).
    static SQuarrelResult Resolve(SQuarrelSide attacker, SQuarrelSide defender,
                                  int iRackLength = 8);

    // 0x821d4a88 + table 0x82010fe0: match-score points for a word, from its
    // average letter score and a bonus/penalty for its length against the
    // attacking territory's troops.
    static int RetQuarrelPoints(std::string_view sWord, int iAttackerTroops);

    // 0x821dae50: best score among the words that fit iMaxLength letters.
    static int RetBestWordScore(const std::vector<std::string>& asWords, int iMaxLength,
                                std::string* pBestWord = nullptr);
    // 0x821dc8bc, 0x821dc8e8: the best score each side could have made. The limit is the
    // troops it had when the quarrel started (+0x13c, +0x140, set by 0x821d9470), so a
    // backup troop called during the quarrel does not count. The words are every one the
    // rack can make (+0x58c, 0x821e56a4).
    static void SetBestScores(SQuarrelResult& result, const CWordList& wordList,
                              std::string_view sRack, int iAttackerStartTroops,
                              int iDefenderStartTroops);

    // EnterState(ShowWinner) multi-player branch: sorts entries by rank,
    // highest first, and reports ties for first place.
    static int RetSuddenDeathMultiplier(int iPlayerDataValue, int iTotalTroops,
                                        int iTotalReinforcements) {
        return iPlayerDataValue + iTotalTroops + iTotalReinforcements;
    }
    static ESuddenDeathOutcome RankSuddenDeath(std::vector<SSuddenDeathEntry>& entries,
                                               bool* pStaleMateTimeDiffBreak = nullptr);
};

}  // namespace game
