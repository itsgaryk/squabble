#pragma once
// CPlayerData: per-match player history (..\Source\CPlayerData.cpp), rules
// only. The original object hangs off CMap (+0x40) and also collects the
// game review statistics shown after a match; only the parts that change
// the game or the ceremonies are kept here.
//
// Squads and rampages (winning streaks)
// --------------------------------------
// At the start of a turn (CPlayerData::InitNewRound 0x821d0200) every
// territory of the current player becomes its own squad (0x20-byte records
// in a vector at +0x36c: id, wins, score, points, territory list). When an
// attack from a squad's territory wins (0x821cf060, called from
// CMap::AttackerWins), every territory already in the squad banks one
// reinforcement while troops + banked + 1 < 8, the conquered territory joins
// the squad and the squad's win count increases. When an attack from a squad
// with at least one win is lost (0x821ceb40, from CMap::DefenderWins) the
// rampage flag (+0x3d4) is set and CGame enters RampageEnded, where
// 0x821cf3c0 clears the banked reinforcements of that squad: a streak only
// pays out if the player stops attacking before losing. Banked troops are
// added at the owner's next Reinforcements state (CMap::ApplyReinforcements).
//
// Local player history (ceremony shout-outs)
// -------------------------------------------
// Only the local player's history is kept (+0x35c..+0x368). It produces the
// Quarrel.RetNiceComeback / RetMercyless / RetNiceRecovery / RetOnTheRebound
// / RetWasDownToOneTerritory flags (globals 0x8284cd6c..0x8284cd70), which are
// set only when the local player attacks and wins (see UpdateQuarrelHistory).
#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace game {

class CMap;

inline constexpr int kMaxOwners = 4;  // CGame::Total_EOwnership

// Quarrel.Ret* shout-out flags (0x8284cd6c + i).
struct SQuarrelHistoryFlags {
    bool bNiceComeback = false;           // 0x8284cd6c
    bool bMercyless = false;              // 0x8284cd6d
    bool bNiceRecovery = false;           // 0x8284cd6e
    bool bOnTheRebound = false;           // 0x8284cd6f
    bool bWasDownToOneTerritory = false;  // 0x8284cd70
};

// 12-byte quarrel history entry (+0x380 + owner * 0x10, a vector per owner).
struct SQuarrelHistoryEntry {
    int iOpponent = 0;      // +0
    bool bWon = false;      // +4
    bool bDefended = false; // +5 this owner was the defender
    int iSkill = 0;         // +8 15..90
};

// 0x20-byte squad record (+0x36c).
struct SSquad {
    int iId = 0;       // +0x00 index in the owner's territory list at turn start
    int iWins = 0;     // +0x04 attacks won this turn (rampage length)
    int iKilled = 0;   // +0x08 enemy troops beaten (killed + prisoners)
    int iPoints = 0;   // +0x0c review points (difficulty weighted)
    std::vector<int> aiTerritories;  // +0x10 territory indices, in join order
};

// The match statistics of CPlayerData::SetGameReviewStat (0x821cdea0). Gaps in the numbers are
// values nothing reads or writes.
enum class EReviewStat {
    WordsPlayed = 0,         // +0x10 counts quarrels; the averages below divide by it
    PlayersBeaten = 1,       // +0x14 set: players already out when this one's match ended
    Place = 2,               // +0x18 set: final place, 0 is first
    GiantKills = 3,          // +0x1c counts: won with 3 or more troops fewer
    BestWordScore = 4,       // +0x20 through SetGameReviewStatBestWord
    BestRampage = 5,         // +0x24 highest: attacks won in a row by one squad
    RampageTroops = 6,       // +0x28 set: troops that rampage beat
    RampagePoints = 7,       // +0x2c set
    LostOnTime = 8,          // +0x30 counts: the same score, but the slower answer
    Prisoners = 9,           // +0x34 adds
    LastPrisoners = 10,      // +0x38 set, also by Prisoners
    PrisonerPoints = 11,     // +0x3c adds
    TroopsKilled = 12,       // +0x40 adds
    LastTroopsKilled = 13,   // +0x44 set, also by TroopsKilled
    TroopsTransferred = 14,  // +0x48 adds
    Count15 = 15,            // +0x4c counts; nothing uses it
    TurnsEnded = 16,         // +0x50 counts
    AnagramsSolved = 17,     // +0x54 adds
    AverageWordScore = 18,   // +0x58 read only, rounded
    AverageBestScore = 19,   // +0x60 read only, rounded: the Word IQ's possible score
    QuarrelPoints = 20,      // +0x68 adds: the spoils that words earned
    BiggestUpset = 21,       // +0x6c highest: fewer troops than the defender and still won
    QuarrelsWon = 22,        // +0x70 adds, when both sides had a word
    AttacksWon = 23,         // +0x74 adds, the same for an attacker
    AverageWordLength = 24,  // +0x78 average
    DamageTaken = 25,        // +0x7c adds
    AverageAnswerTime = 26,  // +0x80 average, in hundredths of a second
    AnswerTime = 27,         // +0x84 adds, in hundredths of a second
    Count28 = 28,            // +0x88 counts; nothing uses it
    BackupsCalled = 29,      // +0x8c counts
    MatchTime = 30,          // +0x90 set, seconds
    LastRound = 32,          // +0xb0 set: the last round the player took part in
    QuarrelScore = 33,       // +0xb4 adds
    FinalScore = 34,         // +0xb8 set
};

// 0xb0-byte review record of one owner (CPlayerData +0x0c + owner * 0xb0).
struct SGameReview {
    std::array<int, 35> aiValues{};  // by EReviewStat, except the averages
    int iAnswers = 0;                // +0x0c answers in fAverageAnswerTime
    std::string sBestWord;           // +0x94
    float fAverageWordScore = 0.0f;  // +0x58
    int iWordIQSamples = 0;          // +0x5c
    float fAveragePossible = 0.0f;   // +0x60
    float fAverageAchieved = 0.0f;   // +0x64
    float fAverageWordLength = 0.0f; // +0x78
    float fAverageAnswerTime = 0.0f; // +0x80 seconds
    float fAnswerTime = 0.0f;        // +0x84 seconds
    // The review's score page (0x8284b308..0x8284b344, cleared with each match).
    int iQuarrelsWonAll = 0, iQuarrelsLost = 0, iTroopsLost = 0;
};

// A territory in a squad's chain, for the line of dots drawn between them (0x821f1d88).
struct SSquadLink {
    int iTerritory = -1;
    bool bActive = false;  // the squad has won an attack this turn
    int iNext = -1;        // the squad's next territory in the order they joined, -1 at the end
    int iPrevious = -1;
};

// 0x1c-byte per-owner turn record (+0x2dc + owner * 0x1c).
struct SOwnerTurnData {
    int iWins = 0;        // +0x2dc attacks won this turn (reset each turn)
    int iStreak = 0;      // +0x2e0 current rampage length (reset each turn)
    int iUnknown2e4 = 0;  // +0x2e4 (reset each turn)
    int iSpoilsOfWar = 0;  // +0x2e8 spoils below the next powerup (0..49)
    int iPowerups = 0;     // +0x2ec powerups earned (every 50 spoils)
    bool bPowerupUsed = false;  // +0x2f0
};

class CPlayerData {
public:
    // Difficulty multiplier table 0x8200fb94, indexed by CPlayer vtable +0x48.
    static int RetDifficultyMultiplier(int iDifficulty);

    // 0x821d0200 CPlayerData::InitNewRound: the turn records of every owner
    // are cleared, the old squads dropped and one squad made per territory
    // in aiOwnedTerritories (ids 0..n-1). Called from CMap 0x821c0d10 with
    // the current player's territories in map order.
    void InitNewRound(int iCurrentOwner, const std::vector<int>& aiOwnedTerritories);
    int RetCurrentOwner() const { return m_iCurrentOwner; }  // +0x37c

    // 0x821cec00: id of the squad holding iTerritory, or -1.
    int RetSquadForTerritory(int iTerritory) const;
    // 0x821ceba8: wins of squad iSquadId, or -1.
    int RetSquadWins(int iSquadId) const;
    const std::vector<SSquad>& RetSquads() const { return m_aSquads; }

    // 0x821cf4e8: every squad's win count back to 0, when the turn's reinforcements arrive.
    void ClearSquadWins();
    // 0x821cef50: the chains of all squads. The original redraws them after a win, a rampage's
    // end, ClearSquadWins and InitNewRound.
    std::vector<SSquadLink> RetSquadLinks() const;

    // 0x821cf060 CPlayerData::SetGameReviewStat (AttackerWins): squad
    // iSquadId took iNewTerritory, beating iKilled troops and taking
    // iPrisoners. iDefenderDifficulty indexes the multiplier table.
    void AttackerWon(CMap& map, int iSquadId, int iKilled, int iPrisoners, int iNewTerritory,
                     int iDefenderDifficulty = 0);
    // 0x821ceb40 (DefenderWins): the rampage flag is set when squad iSquadId
    // had won at least once this turn.
    void SetRampage(int iSquadId);
    bool RetIsRampage() const { return m_bRampage; }  // 0x821cdce0 (+0x3d4)
    int RetRampageSquad() const { return m_iRampageSquad; }  // +0x3d8
    // 0x821cf3c0 (EnterState RampageEnded): the rampaging squad loses its
    // banked reinforcements and its win count; the owner's streak resets.
    // Returns the number of banked troops that were cleared.
    int EndRampage(CMap& map);

    const SOwnerTurnData& RetOwnerData(int iOwner) const { return m_aOwners[iOwner]; }
    // ---- match statistics (the review screen) ----
    // 0x821cdea0: counts, adds, keeps or averages iValue, depending on the statistic.
    void SetGameReviewStat(EReviewStat eStat, int iOwner, int iValue = 0);
    // 0x821ce3e8: 0 for the statistics the original cannot read back.
    int RetGameReviewStat(EReviewStat eStat, int iOwner) const;
    // 0x821cf640: keeps the word when it beats the best one. In a quarrel it also joins the
    // average (bAverage), after WordsPlayed counted it; onlookers' words do not.
    void SetGameReviewStatBestWord(int iOwner, std::string_view sWord, int iScore, bool bAverage);
    const std::string& RetBestWord(int iOwner) const { return m_aReview[iOwner].sBestWord; }  // 0x821bf410
    int RetBestRampage(int iOwner) const { return RetGameReviewStat(EReviewStat::BestRampage, iOwner); }
    // Review stat 9 (+0x34, SetGameReviewStat 0x821cdea0 case 9 adds, +0x38
    // keeps the last amount): prisoners taken. CMap::AttackerWins and
    // DefenderWins add the troops by which the loser outnumbered the winner.
    // The Prisoners challenges (ids 9..11) score this.
    void AddPrisoners(int iOwner, int iPrisoners);
    int RetPrisoners(int iOwner) const { return RetGameReviewStat(EReviewStat::Prisoners, iOwner); }

    // 0x821ce6a0: after each quarrel (CQuarrel 0x821dc4b8) both sides add the
    // best score they could have made with their troops (iPossible) and the
    // score of the word they played (iAchieved) to running averages (+0x5c count,
    // +0x60, +0x64).
    void AddWordIQSample(int iOwner, int iPossible, int iAchieved);
    void AddQuarrelTally(int iWinner, int iLoser);
    void AddTroopsLost(int iOwner, int iTroops);
    const SGameReview& RetReview(int iOwner) const { return m_aReview[iOwner]; }
    // 0x821ce780 Word IQ: avg achieved / (avg possible * 0.5) * 100 + 0.5,
    // truncated, never negative. Domination levels score this.
    int RetWordIQ(int iOwner) const;
    // 0x821cf8f8: the text key of the rank for a Word IQ. A new rank starts at 11, 21 and so
    // on; the last at 200.
    static std::string RetWordIQRankText(int iWordIQ);

    // 0x821cdd08 (via CAvatar::AddSpoilsOfWar): every 50 spoils is a powerup.
    void AddSpoilsOfWar(int iOwner, int iSpoils);
    // 0x821d6af0 CQuarrel::AwardWordPoints (-> 0x821c8aa8 -> AddSpoilsOfWar): a fighter's
    // word earns its letter score, once, when it is shown (0x821df688 attacker, 0x821e01c8
    // defender). A player who is only watching earns a fifth of it, when the word is
    // submitted (0x821d9210, 0x821d923c: the owners at +0x14c and +0x150, whom 0x821db3cc
    // fills with the players outside the quarrel). Returns the spoils earned.
    int AwardWordSpoils(int iOwner, int iWordScore, bool bOnlooker);
    // 0x821d6c00: an attacker who wins also opens the chest on the defender's territory. It
    // holds the word's score times the attacking squad's wins so far this turn, 4 at most;
    // a squad's first win (0), or no squad (-1), gives half the score.
    static int RetChestSpoils(int iWordScore, int iSquadWins);
    // 0x821e3b08: a word that uses the whole rack, once "Anagram solved" has been shown.
    static constexpr int kAnagramSpoils = 50;
    // 0x82190820, 0x82189928: whoever wipes a player out gets that player's powerups, 50
    // spoils each, and spoils. Nothing is taken from the loser's own record.
    void AwardWipedOutSpoils(int iWinner, int iWipedOut);
    int RetSpoilsOfWar(int iOwner) const { return m_aOwners[iOwner].iSpoilsOfWar; }
    static constexpr int kSpoilsPerPowerup = 50;
    int RetPowerups(int iOwner) const { return m_aOwners[iOwner].iPowerups; }  // 0x821cde90
    bool RetHasPowerup(int iOwner) const { return m_aOwners[iOwner].iPowerups > 0; }  // 0x821cddd8
    bool RetPowerupUsed(int iOwner) const { return m_aOwners[iOwner].bPowerupUsed; }  // 0x821ba3a8
    // 0x821cddf8: using a powerup spends one (once until cleared).
    void SetPowerupUsed(int iOwner, bool bUsed);

    // ---- quarrel history (artificial players' skill estimates) ----
    // 0x821cf7c8 CPlayerData::SetQuarrelHistory: records a quarrel for
    // iActive. The skill value is 90 for a win and 15 for a loss, moved
    // against the result by iBonusMultiplier (AIData bonus multiplier,
    // 0x82170b98) times the word's quarrel points when those are positive,
    // and clamped to 15..90.
    void SetQuarrelHistory(int iActive, int iOpponent, bool bWon, bool bDefended,
                           int iQuarrelPoints, int iBonusMultiplier);
    const std::vector<SQuarrelHistoryEntry>& RetQuarrelHistory(int iOwner) const {
        return m_aHistory[iOwner];
    }
    // 0x821ced80: (base 50 + skill of the last iMemory quarrels) /
    // (quarrels counted + 1). iMemory 0 counts the whole history.
    int RetSkill(int iOwner, int iMemory) const;
    // 0x821cee28: the skill after one more quarrel worth 100.
    int RetProjectedSkill(int iOwner, int iMemory) const;
    // 0x821cecf0: the highest owner index that attacked iOwner (Grudger).
    int RetGrudgeTarget(int iOwner) const;

    // ---- local player history ----
    // 0x821cea58: also clears both counters.
    void SetDownToOneTerritory(bool b);
    bool RetDownToOneTerritory() const { return m_bDownToOne; }  // 0x821cea70
    // 0x821cea78: counts wins while the flag is set.
    void AddWinWhileDownToOne();
    int RetWinsWhileDownToOne() const { return m_iWinsSinceDownToOne; }  // 0x821cea98
    // 0x821ceaa0: consecutive attacks on the same owner. Attacking a
    // different owner resets the count to 0 (not 1), as in the original.
    void SetAttacksOnSamePlayer(int iAttackedOwner);
    int RetAttacksOnSamePlayer() const { return m_iAttacksOnSamePlayer; }  // 0x821ceb38

    // CQuarrel::EnterState(ShowWinner) 0x821e09fc: called when the local
    // player attacked and won, before the map changes. iLocalTerritories is
    // the local player's territory count and iMapTerritories the total.
    SQuarrelHistoryFlags UpdateQuarrelHistory(int iDefenderOwner, int iLocalTerritories,
                                              int iMapTerritories);

private:
    std::array<SOwnerTurnData, kMaxOwners> m_aOwners{};
    std::array<SGameReview, kMaxOwners> m_aReview{};
    std::vector<SSquad> m_aSquads;
    std::array<std::vector<SQuarrelHistoryEntry>, kMaxOwners> m_aHistory;
    int m_iBaseSkill = 50;  // +0x3c0
    int m_iCurrentOwner = 0;
    bool m_bRampage = false;
    int m_iRampageSquad = -1;
    bool m_bDownToOne = false;          // +0x35c
    int m_iAttacksOnSamePlayer = 0;     // +0x360
    int m_iWinsSinceDownToOne = 0;      // +0x364
    int m_iLastAttackedOwner = -1;      // +0x368
};

}  // namespace game
