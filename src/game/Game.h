#pragma once
// CGame: turn flow of a Quarrel match (..\Source\CGame.cpp), rules only.
//
// The original is a state machine whose states are listed in EGameState.
// Update(controller) performs one state transition of CGame::Update
// (0x82193608), with the rules of the matching CGame::ExitCurrentState
// (0x82192160) and CGame::EnterState (0x8218e4a8). Ceremonies, cameras and
// input belong to the layers above, which decide when to call Update. The
// decisions that need a player (moves, transfers, quarrels) come from an
// IGameController.
#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "game/ChallengeData.h"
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

class CGame;

// A player's decision in one of the selecting states. Attack and Transfer
// name both territories at once; Select names only the player's own squad,
// and the target is asked for when the game reaches SelectingTargetTerritory.
enum class EPlayerMove { EndTurn, Attack, Transfer, Select, Cancel };
struct SPlayerMove {
    EPlayerMove eType = EPlayerMove::EndTurn;
    int iFrom = -1;
    int iTo = -1;
    int iTroops = 1;  // Transfer: troops to move (CMap::TransferTroop per troop)
};

// Supplies the decisions CGame::Update needs.
class IGameController {
public:
    virtual ~IGameController() = default;
    // EnterState(StartTurn): CPlayer vtable +4 (StartTurn) for iOwner.
    virtual void StartTurn(CGame& /*game*/, int /*iOwner*/) {}
    // SelectingTerritory: the current player's next move. Invalid moves end
    // the turn.
    virtual SPlayerMove ChooseMove(CGame& game, int iOwner) = 0;
    // SelectingTargetTerritory after a Select: Attack or Transfer with iTo
    // set, Cancel (another squad) or EndTurn.
    virtual SPlayerMove ChooseTarget(CGame& /*game*/, int /*iOwner*/, int /*iFrom*/) {
        return {EPlayerMove::Cancel, -1, -1, 0};
    }
    // Transfer: moves the troops with CGame::TransferTroop. Returns
    // Transfer (confirm), Cancel (put the troops back) or EndTurn. The
    // default moves move.iTroops of them.
    virtual EPlayerMove PlayTransfer(CGame& game, const SPlayerMove& move);
    // Quarrel: plays the battle between iFrom's and iTo's owners.
    virtual SQuarrelResult PlayQuarrel(CGame& game, int iFrom, int iTo) = 0;
    // One word per owner in aiOwners (word and time); CGame fills the
    // multipliers and ranks them. bSuddenDeath: the word quarrel of the
    // SuddenDeath state. Otherwise the battle for the order of play, or ForceWinner, wants a word of up to eight
    // letters from each computer player. The default answers nothing.
    virtual std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame& game,
                                                            const std::vector<int>& aiOwners,
                                                            bool bSuddenDeath);
};

// Match options set before StartGame (globals 0x8284b6xx).
struct SGameOptions {
    bool bStorm = false;            // starting troops fill to 8 (AddLittlePerson(1))
    bool bKeepOrder = false;        // AIData.SetPlayerOrder (0x82170ba8): play in the order given
    // KEEP(order-battle): all the players make a word before the first turn, and the best plays first. The
    // original has the state (WhoGoesFirstCeremony) and scripts for it, but never goes there.
    bool bBattleForOrder = false;
    int iLocalOwner = kNoOwner;     // the local (human) player (0x821a2348)
    bool bLocalMultiplayer = false;  // 0x8284b6a1: losing a local player does not end the game
    // An online match (src/online), which several people play, each on a copy of the game. iLocalOwner is
    // still the one at this copy, but the rules go by abPeople, so that every copy decides the same.
    bool bOnline = false;
    std::array<bool, kMaxOwners> abPeople{};
    bool bTrial = false;            // 0x821a2158: free trial, players take turns in seat order
    bool bTutorial = false;         // match type 8 (0x82139478): Game.SetNextAnagram / SetNextAIMove apply
    // The order of the match before (0x827e4208); a random order never repeats it.
    std::array<int, kMaxOwners> aiLastOrder = {-1, -1, -1, -1};
};

// Outcome of a challenge, showdown or domination level (0x8218d400 / 0x8218d160). Profile writes, unlocks and
// achievements are left to the front end.
struct SChallengeResult {
    bool bValid = false;      // the original judged the level: a win, or a challenge that ran out
    bool bCompleted = false;  // Ceremony_*_LevelComplete (else Ceremony_ChallengeFailed)
    int iScore = 0;           // see ChallengeData.h
    EMedal eMedal = EMedal::None;
};

// What all the little people of a player do at some moments of the match (0x821ba328; the actions of
// app/LittlePeople.h).
namespace people_action {
constexpr int kDraw = 0x29;             // nobody won
constexpr int kWipedOut = 0x41;         // they wiped a player out
constexpr int kTurnGained = 0x43;       // the turn ends with more territories
constexpr int kTurnNotGained = 0x44;
constexpr int kSuddenDeath = 0x4c;
constexpr int kGameWon = 0x54;
}  // namespace people_action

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

    // Seats the players: owners in the order they take turns (+0x1dc).
    // StartGame replaces it unless SGameOptions::bKeepOrder is set.
    void SetPlayerOrder(std::vector<int> aiOrder);
    const std::vector<int>& RetPlayerOrder() const { return m_aiOrder; }
    int RetCurrentPlayer() const;              // +0x1ec
    int RetRound() const { return m_iRound; }  // +0x290

    // Whether the current player may attack iTo from iFrom
    // (CMap::RetSelectionType == Attack, own source territory).
    bool CanAttack(int iFrom, int iTo) const;

    // The game is over when at most one owner holds territory.
    bool IsGameOver() const;

    // ---- state machine (CGame::Update / EnterState) ----
    void SetOptions(const SGameOptions& options) { m_options = options; }
    const SGameOptions& RetOptions() const { return m_options; }
    // Seeds the generator used for the opening troops. The original uses
    // the shared generator (0x8284b628); pass the same one the controller
    // uses to reproduce a match.
    void SetRandom(CRandom* pRandom) { m_pRandom = pRandom; }
    // WaitForGameStart -> StartGame. Call after Create and SetPlayerOrder.
    void StartGame();
    EGameState RetState() const { return m_eState; }  // +0x1f8
    // Performs one transition. Returns the new state; Finished stays put.
    // fDeltaTime: the time since the last call, for the match clock.
    EGameState Update(IGameController& controller, float fDeltaTime = 0.0f);
    // Advances until Finished or iMaxSteps transitions. Returns the steps run.
    int RunToCompletion(IGameController& controller, int iMaxSteps = 1000000);

    // The squad and target of the current move (map +0x34 / +0x30).
    int RetMoveFrom() const { return m_iFrom; }
    int RetMoveTo() const { return m_iTo; }
    // 0x821889f0, state Transfer: moves one troop to the target (bOut) or
    // back. Returns false when the squads do not allow it.
    bool TransferTroop(bool bOut);

    // ---- sudden death ----
    // 0x82188b90: a player asks for sudden death. Every player with
    // territories has to; once all the human ones have, the computers
    // follow after up to two seconds.
    void VoteSuddenDeath(int iOwner);
    bool RetHasVoted(int iOwner) const { return m_abVoted[iOwner]; }  // +0x213
    // Every player with territories has voted.
    bool RetEveryoneVoted() const;
    // The next Update goes to SuddenDeathCeremony. An online match's referee says when, instead of UpdateVotes.
    void BeginSuddenDeath();
    // Every frame of the selecting states. A second after the last vote
    // the next Update goes to SuddenDeathCeremony; returns true then.
    bool UpdateVotes(float fDeltaTime);

    // Called on every state change, after the new state's rule side effects
    // (ExitCurrentState of eFrom, then EnterState of eTo). The original's
    // EnterState / ExitCurrentState also start sounds, cameras and ceremonies;
    // those layers listen here (app/GameAudio.h for the sounds).
    using StateListener = std::function<void(const CGame& game, EGameState eFrom, EGameState eTo)>;
    void SetStateListener(StateListener listener) { m_stateListener = std::move(listener); }
    // 0x821ba328: all the people of iOwner play an action.
    using PeopleListener = std::function<void(int iOwner, int iAction)>;
    void SetPeopleListener(PeopleListener listener) { m_peopleListener = std::move(listener); }

    int RetNumPlayers() const { return static_cast<int>(m_aiOrder.size()); }  // +0x1f4
    // Played by a person: the local player, or in an online match any of abPeople.
    bool RetIsPerson(int iOwner) const;
    // Online: a computer player goes on for a person, or the person is back.
    void SetPerson(int iOwner, bool bPerson) { m_options.abPeople[iOwner] = bPerson; }
    // The match goes on where `other` is. Who listens to this one, and its random numbers, stay.
    void GoOnFrom(const CGame& other);
    // State PlayerWipedOut: the match stops here although two or more computer players are left, and their
    // words decide it (ForceWinner asks for them).
    bool RetWinnerIsForced() const;
    // 0x821a36b0: an owner is out once it holds no territory.
    bool RetIsEliminated(int iOwner) const { return !m_map.HasTerritories(iOwner); }
    // Final placings (+0x280): index 0 is the winner. Eliminated owners
    // fill it from the back. kNoOwner until decided.
    const std::vector<int>& RetFinalOrder() const { return m_aiFinalOrder; }
    bool RetIsDraw() const { return m_bDraw; }  // +0x1d0
    // The place of each position in RetFinalOrder after a sudden death
    // (+0x1c0): 0 is first, tied players share one.
    const std::array<int, kMaxOwners>& RetSuddenDeathPlaces() const { return m_aiPlaces; }
    int RetDefender() const { return m_iDefenderOwner; }  // +0x278
    int RetGameWinner() const { return m_iGameWinner; }
    // Game.SuddenDeath 0x821898d8
    void PlaySuddenDeathAction() const { TellPeople(RetCurrentPlayer(), people_action::kSuddenDeath); }
    int RetNumQuarrels() const { return m_iQuarrels; }  // +0x294 + +0x298
    // Ceremony flags of the last quarrel the local player won as attacker.
    const SQuarrelHistoryFlags& RetHistoryFlags() const { return m_historyFlags; }
    const SQuarrelResult& RetLastQuarrel() const { return m_lastQuarrel; }
    float RetElapsedTime() const { return m_fElapsed; }  // +0x2d0

    // ---- challenge levels ----
    // Selects a challenge level (front-end globals: 0x8284b6d8 challenge,
    // 0x8284b6d3 showdown, 0x8284b6d2 domination; 0x8284b6e4 level id). Set
    // before Create: challenge and showdown levels override the map's owners
    // and troops (ApplyChallengeTerritories). pData must outlive the game.
    void SetChallenge(EChallengeType eType, int iLevelId, const CChallengeData* pData);
    void ClearChallenge() { m_pChallengeData = nullptr; }
    bool RetIsChallengeLevel() const { return m_pChallengeData != nullptr; }
    // 0x8284b6d8: the Challenge type only (not showdown or domination).
    bool RetIsChallengeMode() const {
        return m_pChallengeData && m_eChallengeType == EChallengeType::Challenge;
    }
    EChallengeType RetChallengeType() const { return m_eChallengeType; }
    int RetChallengeLevelId() const { return m_iChallengeLevelId; }
    // +0x2a8: challenge mode counts the local player's won attacks; other
    // matches count the local player's attacks (the showdown score).
    int RetChallengeCount() const { return m_iChallengeCount; }
    // +0x2ac: the local player has not lost a quarrel it attacked in.
    bool RetIsSuddenDeathPlayed() const { return m_bSuddenDeathPlayed; }  // +0x23a
    bool RetIsUnbeaten() const { return m_bUnbeaten; }
    // Ceremony_ChallengeOver: challenge mode ended because the current
    // player had nothing left to attack.
    bool RetIsChallengeOver() const { return m_bChallengeOver; }
    const SChallengeResult& RetChallengeResult() const { return m_challengeResult; }
    // Rack options for this match: the challenge minimum word score
    // (0x821f4848) and the common-words-only rack of challenges 6..8
    // (0x821d94a8) in challenge mode; the tutorial rack in the tutorial.
    SAnagramOptions RetAnagramOptions() const;

    // ---- tutorial (Tutorial.lua) ----
    // 0x82187cb0 Game.SuspendAt. bBeforeChange: the game stops in
    // TutorialSuspend instead of entering eState; otherwise it enters
    // eState and stays there. Returns false for an unknown state name.
    bool SuspendAt(std::string_view sState, bool bBeforeChange);
    void SuspendAt(EGameState eState, bool bBeforeChange);
    // 0x8218a118 Game.RetTutorialSuspended
    bool RetTutorialSuspended() const;
    // 0x8218ab38 Game.TutorialProceed
    void TutorialProceed();
    // 0x82187e70 Game.SetNextAnagram: the next rack (0x82848138) and the
    // words the artificial players answer with, one per owner slot
    // (0x8284811c, 9 bytes each; CPlayer +0x18 picks the slot).
    void SetNextAnagram(std::string_view sRack, std::string_view sWord0, std::string_view sWord1,
                        std::string_view sWord2);
    const std::string& RetTutorialRack() const { return m_sTutorialRack; }
    std::string_view RetTutorialWord(int iSlot) const;
    // 0x82187f68 Game.SetNextAIMove (0x82848114 / 0x82848118). In the
    // tutorial the artificial player attacks iFrom -> iTo, or ends its turn
    // when iFrom is -1 (CPlayerArtificial::Update 0x821cc950). The move is
    // not cleared after use.
    void SetNextAIMove(int iFrom, int iTo) { m_iNextAIMoveFrom = iFrom; m_iNextAIMoveTo = iTo; }
    int RetNextAIMoveFrom() const { return m_iNextAIMoveFrom; }
    int RetNextAIMoveTo() const { return m_iNextAIMoveTo; }

private:
    void EnterState(EGameState e);
    void ExitCurrentState();
    void ExitQuarrel();
    void ApplyQuarrel(IGameController& controller);
    void DetermineOrder();
    void NextPlayer();
    void TellPeople(int iOwner, int iAction) const;
    void SuddenDeathResults();
    void ForceWinner(IGameController& controller);
    void ScoreMatch();
    void ClearVotes();
    void SetReviewStat(EReviewStat eStat, int iOwner, int iValue);
    EGameState SelectingTerritory(IGameController& controller);
    EGameState SelectingTarget(IGameController& controller);
    EGameState Transfer(IGameController& controller);
    void PlaySuddenDeath(IGameController& controller);
    void PlayForOrder(IGameController& controller);
    void EvaluateChallenge();
    // 0x82193130: a state change, diverted to TutorialSuspend when the
    // tutorial asked to stop before eNext.
    void ChangeState(IGameController& controller, EGameState eNext);

    CMap m_map;
    std::vector<int> m_aiOrder;
    int m_iOrderIndex = 0;  // +0x1f0
    int m_iRound = 0;
    SGameOptions m_options;
    CRandom* m_pRandom = nullptr;
    EGameState m_eState = EGameState::NoState;
    StateListener m_stateListener;
    PeopleListener m_peopleListener;
    int m_iTerritoriesAtTurnStart = 0;  // +0x2a4
    bool m_bNoQuarrelThisTurn = true;   // +0x23b
    bool m_bSuddenDeathPlayed = false;  // +0x23a
    std::array<bool, kMaxOwners> m_abVoted{};         // +0x213
    std::array<bool, kMaxOwners> m_abVotePending{};   // +0x22c
    std::array<float, kMaxOwners> m_afVoteDelay{};    // +0x21c
    float m_fVotedTime = 0.0f;                        // +0x370
    std::vector<SSuddenDeathEntry> m_aSuddenDeath;    // +0x1a0 / +0x1b0
    std::array<int, kMaxOwners> m_aiPlaces{};         // +0x1c0
    int m_iFromTroops = 0, m_iToTroops = 0;           // +0x25c / +0x260
    bool m_bFromUsed = false, m_bToUsed = false;      // +0x264 / +0x265
    int m_iFrom = -1, m_iTo = -1;       // map +0x34 / +0x30
    int m_iAttackerOwner = kNoOwner;    // +0x08
    int m_iDefenderOwner = kNoOwner;    // +0x278
    int m_iEliminated = 0;              // +0x27c
    std::vector<int> m_aiFinalOrder;    // +0x280
    bool m_bDraw = false;
    int m_iGameWinner = kNoOwner;
    int m_iQuarrels = 0;
    float m_fElapsed = 0.0f;
    SQuarrelHistoryFlags m_historyFlags;
    SQuarrelResult m_lastQuarrel;
    SPlayerMove m_move;  // the current player's decision

    const CChallengeData* m_pChallengeData = nullptr;
    EChallengeType m_eChallengeType = EChallengeType::Challenge;
    int m_iChallengeLevelId = -1;       // 0x8284b6e4
    int m_iChallengeCount = 0;          // +0x2a8
    bool m_bUnbeaten = true;            // +0x2ac
    bool m_bChallengeOver = false;      // +0x38 in challenge mode
    SChallengeResult m_challengeResult;

    bool m_bSuspendRequested = false;   // +0x380
    bool m_bSuspendProceed = false;     // +0x381
    bool m_bSuspendBeforeChange = false;  // +0x382
    bool m_bSuspendReleased = false;    // +0x383
    EGameState m_eSuspendState = EGameState::NoState;  // +0x384
    EGameState m_eResumeState = EGameState::NoState;   // +0x388
    std::string m_sTutorialRack;                       // 0x82848138
    std::array<std::string, 3> m_asTutorialWords;      // 0x8284811c
    int m_iNextAIMoveFrom = -1;  // 0x82848114
    int m_iNextAIMoveTo = -1;    // 0x82848118
};

}  // namespace game
