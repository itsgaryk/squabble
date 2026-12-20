#pragma once
// CGame: turn flow of a Quarrel match (..\Source\CGame.cpp), rules only.
//
// The original is a state machine (CGame::EnterState 0x8218e4a8) whose
// states are listed in EGameState. This class keeps the parts that decide
// the game: the turn order, reinforcements, applying a quarrel's outcome to
// the map and the end of the game. Ceremonies, cameras and input belong to
// the UI/scripting layers, which call these methods as the states advance.
//
// Two ways to use it:
//  * piecemeal: StartTurn / CanAttack / ApplyQuarrelResult / EndTurn, as the
//    Lua host interfaces do;
//  * as the original state machine: Update(controller) performs one state
//    transition of CGame::Update (0x82193608) and the matching
//    CGame::EnterState (0x8218e4a8). Ceremonies take no time; the decisions
//    that need a player (moves, quarrels) come from an IGameController.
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

// A move chosen in SelectingTerritory.
enum class EPlayerMove { EndTurn, Attack, Transfer };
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
    // Quarrel: plays the battle between iFrom's and iTo's owners.
    virtual SQuarrelResult PlayQuarrel(CGame& game, int iFrom, int iTo) = 0;
    // WhoGoesFirst / SuddenDeath: one entry per owner in aiOwners (word and
    // time); CGame fills the multipliers and ranks them. The default makes
    // every owner answer nothing.
    virtual std::vector<SSuddenDeathEntry> PlayMultiQuarrel(CGame& game,
                                                            const std::vector<int>& aiOwners,
                                                            bool bSuddenDeath);
};

// Match options set before StartGame (CGame +0x1dc order, globals 0x8284b6xx).
struct SGameOptions {
    bool bStorm = false;            // starting troops fill to 8 (AddLittlePerson(1))
    bool bSkipWhoGoesFirst = false;  // AIData.SkipFFF / SetPlayerOrder: keep the given order
    int iLocalOwner = kNoOwner;     // the local (human) player, for the shout-out history
    bool bLocalMultiplayer = false;  // 0x8284b6a1: losing a local player does not end the game
    float fTimeLimit = 0.0f;        // seconds of play before sudden death (0 = none)
    bool bTutorial = false;         // match type 8 (0x82139478): Game.SetNextAnagram / SetNextAIMove apply
};

// Outcome of a challenge, showdown or domination level, decided when the
// game ends (0x8218d400 / 0x8218d160). Profile writes, unlocks and
// achievements are left to the front end.
struct SChallengeResult {
    bool bValid = false;      // a challenge level was played to GameOver
    bool bCompleted = false;  // Ceremony_*_LevelComplete (else Ceremony_ChallengeFailed)
    int iScore = 0;           // see ChallengeData.h
    EMedal eMedal = EMedal::None;
};

// Per-owner tallies the original reports as profile statistics
// (FUN_821ba328 ids 0x43, 0x44, 0x41, 0x54, 0x29).
struct SOwnerTally {
    int iTurnsGained = 0;       // 0x43: ended a turn with more territories
    int iTurnsNotGained = 0;    // 0x44
    int iPlayersWipedOut = 0;   // 0x41
    int iGamesWon = 0;          // 0x54
    int iGamesDrawn = 0;        // 0x29
};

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
    EGameState Update(IGameController& controller, float fDeltaTime = 0.0f);
    // Advances until Finished or iMaxSteps transitions. Returns the steps run.
    int RunToCompletion(IGameController& controller, int iMaxSteps = 1000000);

    // Called on every state change, after the new state's rule side effects
    // (ExitCurrentState of eFrom, then EnterState of eTo). The original's
    // EnterState / ExitCurrentState also start sounds, cameras and ceremonies;
    // those layers listen here (app/GameAudio.h for the sounds).
    using StateListener = std::function<void(const CGame& game, EGameState eFrom, EGameState eTo)>;
    void SetStateListener(StateListener listener) { m_stateListener = std::move(listener); }

    int RetNumPlayers() const { return static_cast<int>(m_aiOrder.size()); }  // +0x1f4
    // 0x821a36b0: an owner is out once it holds no territory.
    bool RetIsEliminated(int iOwner) const { return !m_map.HasTerritories(iOwner); }
    // Final placings (+0x280): index 0 is the winner. Eliminated owners
    // fill it from the back. kNoOwner until decided.
    const std::vector<int>& RetFinalOrder() const { return m_aiFinalOrder; }
    bool RetIsDraw() const { return m_bDraw; }  // +0x1d0
    int RetGameWinner() const { return m_iGameWinner; }
    const SOwnerTally& RetTally(int iOwner) const { return m_aTally[iOwner]; }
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
    EGameState SelectingTerritory(IGameController& controller);
    EGameState ResolveMultiQuarrel(IGameController& controller, bool bSuddenDeath);
    void RecordElimination(int iOwner);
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
    int m_iTerritoriesAtTurnStart = 0;  // +0x2a4
    int m_iFrom = -1, m_iTo = -1;       // map +0x34 / +0x30
    int m_iDefenderOwner = kNoOwner;    // +0x278
    int m_iEliminated = 0;              // +0x27c
    std::vector<int> m_aiFinalOrder;    // +0x280
    bool m_bDraw = false;
    int m_iGameWinner = kNoOwner;
    int m_iQuarrels = 0;
    float m_fElapsed = 0.0f;
    SOwnerTally m_aTally[kMaxOwners];
    SQuarrelHistoryFlags m_historyFlags;
    SQuarrelResult m_lastQuarrel;
    SPlayerMove m_pendingTransfer;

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
