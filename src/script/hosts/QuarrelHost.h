// The Lua Quarrel table (0x827e45e8): the result the ceremony scripts read, the effects
// they ask for and the tutorial's hold on the quarrel's states.
#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "game/Game.h"
#include "game/Quarrel.h"
#include "script/hosts/LoggingHosts.h"

namespace script {

// The quarrel (battle) globals the ceremony scripts read (0x8284cd88..0x8284cdc8).
struct SQuarrelCeremonyState {
    int numPlayers = 2;               // 0x8284cdc8
    bool winnerLocal = false;         // 0x8284cdb3 (also RetIsLoserLocal, folded)
    bool battleOfGiants = false;      // 0x8284cdb1
    bool davidVsGoliath = false;      // 0x8284cdb0
    bool oneTerritoryLeft = false;    // 0x8284cdaf
    bool avatarWinCeremony = false;   // 0x8284cdae
    bool giantKillerCeremony = false; // 0x8284cdad
    bool anagramSolver = false;       // 0x8284cdac
    bool rackStateFlag = false;       // 0x8284cdab
    bool cheekyWin = false;           // 0x8284cdaa
    bool highScoringWin = false;      // 0x8284cda9
    bool lighting = false;            // 0x8284cda8
    int numAnagramSolvers = 0;        // 0x8284cda4
    int numWins = 0;                  // 0x8284cda0
    int numSquadWins = 0;             // 0x8284cd9c
    int numOffensivePlayers = 0;      // 0x8284cd7c
    int nonQuarrelWordPoints = 0;     // 0x8284cd84
    bool nonQuarrelAnagram = false;   // 0x8284cd81
    int sabotageType = 0;             // 0x8284cd98
    int damage = 0;                   // 0x8284cd94
    int rackState = 0;                // 0x8284cd90
    int avatarFaceOff = 0;            // 0x8284cd8c
    int attackCeremonyState = 0;      // 0x8284cd88
    bool staleMateTimeDiffBreak = false;
    int wordLength = 0;
    // Filled by the quarrel screen (DECOMP-67) for the result ceremonies.
    bool defenceWon = false;          // the defender won and the local player did not attack
    bool surrendered = false;         // the loser conceded (LT+RT)
    bool localGiantKilled = false;
    game::SQuarrelHistoryFlags history;  // 0x8284cd6c..0x8284cd70 (CPlayerData)
    std::string ceremonyName;         // 0x827e4980
    std::string winnerName;           // 0x827e49b8
    std::string loserName;            // 0x827e49d4
    std::vector<std::string> names;   // players in the quarrel
    std::vector<std::string> words;   // their words
    std::string anagramAnd = "and";           // GameText Script_And, between two names
    std::vector<std::string> anagramSolvers;  // 0x827e4964 names for SetAnagramSolverNames
};

// What the Quarrel.* ceremony calls ask the screen to show (the original sets flags at
// 0x8284cd72..0x8284cd7a that CQuarrel / CGame poll once per frame). The app takes the
// pending ones with CQuarrelHost::TakeFx and draws them (ui::CCeremonyHud).
struct SQuarrelFx {
    bool popLoserBubble = false;          // 0x821d5a08 -> 0x8284cd7a
    bool popWinnerBubble = false;         // 0x821d5a20 -> 0x8284cd79
    bool awardCashBonus = false;          // 0x821d5a68 -> 0x8284cd73
    bool showSuddenDeathPlayers = false;  // 0x821d5ad8 -> 0x8284cd72
    bool startDeaths = false;             // 0x821d6560
    bool startGiantKillerCeremony = false;  // 0x821d5660
    bool any() const {
        return popLoserBubble || popWinnerBubble || awardCashBonus || showSuddenDeathPlayers || startDeaths ||
               startGiantKillerCeremony;
    }
};

// Quarrel (0x827e45e8).
class CQuarrelHost : public LoggingQuarrelHost {
public:
    using LoggingQuarrelHost::LoggingQuarrelHost;

    // Copies the flags the rules decide (game::CQuarrel::ResolveQuarrel).
    void SetFromResult(const game::SQuarrelResult& result);
    SQuarrelCeremonyState& RetState() { return mState; }

    int RetNumPlayers() override { return mState.numPlayers; }
    bool RetIsWinnerLocal() override { return mState.winnerLocal; }
    int RetNumAnagramSolvers() override { return mState.numAnagramSolvers; }
    int RetNumWins() override { return mState.numWins; }
    int RetSabotageType() override { return mState.sabotageType; }
    int RetDamage() override { return mState.damage; }
    bool RetBattleOfGiants() override { return mState.battleOfGiants; }
    bool RetDavidVsGoliath() override { return mState.davidVsGoliath; }
    bool RetOneTerritoryLeft() override { return mState.oneTerritoryLeft; }
    void SetAvatarWinCeremony() override { mState.avatarWinCeremony = true; }
    void SetGiantKillerCeremony() override { mState.giantKillerCeremony = true; }
    bool RetIsAnagramSolver() override { return mState.anagramSolver; }
    bool RetSetRackState(int state) override;
    void SetAvatarFaceOff(int state) override { mState.avatarFaceOff = state; }
    void SetAttackCeremonyState(int state) override { mState.attackCeremonyState = state; }
    bool GetCheekyWin() override { return mState.cheekyWin; }
    bool GetIsHighScoringWin() override { return mState.highScoringWin; }
    void SetLighting(float on) override { mState.lighting = on != 0.0f; }
    bool StaleMateTimeDiffBreak() override { return mState.staleMateTimeDiffBreak; }
    int GetWordLength() override { return mState.wordLength; }
    // 0x821d5af0: the ambience comes back after the quarrel ceremony
    // (CMusicManager::FadeAmbience(1, 1 s, 0)); the app supplies it.
    void ReturnAmbience() override {
        LoggingQuarrelHost::ReturnAmbience();
        if (mReturnAmbience) mReturnAmbience();
    }
    void SetReturnAmbience(std::function<void()> fn) { mReturnAmbience = std::move(fn); }

    // Ceremony presentation (DECOMP-88): the Quarrel.* calls queue effects for the screen.
    void StartDeaths() override { mFx.startDeaths = true; }                          // 0x821d6560
    void PopLoserBubble() override { mFx.popLoserBubble = true; }                    // 0x821d5a08
    void PopWinnerBubble() override { mFx.popWinnerBubble = true; }                  // 0x821d5a20
    void AwardCashBonus() override { mFx.awardCashBonus = true; ++mCashBonuses; }    // 0x821d5a68
    void ShowSuddenDeathPlayers() override { mFx.showSuddenDeathPlayers = true; }    // 0x821d5ad8
    void StartGiantKillerCeremony() override { mFx.startGiantKillerCeremony = true; }  // 0x821d5660
    void PauseCamera() override {                                                    // 0x821d59f0
        if (mPauseCamera) mPauseCamera();
    }
    void SetNumSquadWins() override;                                                 // 0x821d53d0
    int RetNumOffensivePlayers() override { return mState.numOffensivePlayers; }     // 0x821d53a0
    int GetNonQuarrelWordPoints() override;                                          // 0x821d5858
    bool GetNonQuarrelAnagram() override { return mState.nonQuarrelAnagram; }        // 0x821d58a0
    // The bar behind the start text: the plain grey frame of Textures/HUD.xbjampack.
    int GetPixelPanelGreyID() override { return 48; }                                // 0x821d5ab0
    void StartZoomToFormation() override {                                           // 0x821d66d8
        if (mStartZoom) mStartZoom();
    }
    // The quarrel screen's sound player and its camera moves (0x821d6590, 0x821e8b3c).
    void SetPlaySound(std::function<void(std::string_view)> fn) { mPlaySound = std::move(fn); }
    void SetStartZoom(std::function<void()> fn) { mStartZoom = std::move(fn); }
    void SetPauseCamera(std::function<void()> fn) { mPauseCamera = std::move(fn); }
    void SetLinkingVerb() override;                                                  // 0x821d9960
    void SetAnagramSolverNames() override;                                           // 0x821d7100
    // Achievements are Xbox Live; squabble logs and drops the call (DECOMP-28).
    void TriggerAchievement() override { LoggingQuarrelHost::TriggerAchievement(); }  // 0x8272a640
    // Returns the pending effects and clears them.
    SQuarrelFx TakeFx() { SQuarrelFx fx = mFx; mFx = SQuarrelFx{}; return fx; }
    int RetCashBonuses() const { return mCashBonuses; }
    void ResetCashBonuses() { mCashBonuses = 0; }
    void SetDynamicTextKeySink(std::function<void(int, std::string_view)> sink) { mSetDynamicTextKey = std::move(sink); }

    // Result details (DECOMP-67/59).
    void SetDynamicTextSink(std::function<void(int, std::string_view)> sink) { mSetDynamicText = std::move(sink); }
    void SetOpponentName(int player, int which) override;               // 0x821d6df8
    std::string RetOpponentWord(int player) override;                   // 0x821d6ef8
    void SetCeremonyName() override { SetName(mState.ceremonyName); }   // 0x821d6f68
    void SetWinnerName() override { SetName(mState.winnerName); }       // 0x821d6ff0
    void SetLoserName() override { SetName(mState.loserName); }         // 0x821d7078
    bool RetIsLocalGiantKilled() override { return mState.localGiantKilled; }  // 0x821d5328
    bool GetDefenceWon() override { return mState.defenceWon; }
    bool RetWasDownToOneTerritory() override { return mState.history.bWasDownToOneTerritory; }
    bool RetOnTheRebound() override { return mState.history.bOnTheRebound; }
    bool RetNiceRecovery() override { return mState.history.bNiceRecovery; }
    bool RetMercyless() override { return mState.history.bMercyless; }
    bool RetNiceComeback() override { return mState.history.bNiceComeback; }
    bool GetSurrendered() override { return mState.surrendered; }
    bool RetIsFreeTrial() override { return false; }                    // squabble is the full game

    // Tutorial (DECOMP-42). The quarrel's own state machine (CQuarrel +0x64,
    // state 0x18 = suspended) belongs to the quarrel screen; it reports each
    // state it enters through EnterQuarrelState and holds while
    // RetIsQuarrelSuspended is true.
    void SuspendAt(std::string_view state) override;  // 0x821d6708 -> CQuarrel::SuspendAt (+0x5b8, +0x5b5)
    bool RetTutorialSuspended() override;             // 0x821d6748: state 0x18 and not proceeding (+0x5b6)
    void TutorialProceed() override;                  // 0x821d6798
    void TutorialBackupRequired(bool a, bool b, bool c, bool d) override;  // 0x821d5ce8 (0x8284cdcc..cf)
    bool RetIsNotTutorial() override { return !mbTutorial; }               // 0x821d5ca0: match type != 8
    void SetTutorial(bool tutorial) { mbTutorial = tutorial; }
    // Returns true when the quarrel must stop in its suspended state.
    bool EnterQuarrelState(std::string_view state);
    bool RetIsQuarrelSuspended() const { return mbQuarrelSuspended && !mbQuarrelProceed; }
    // Called by the quarrel screen when it leaves the suspended state.
    void ResumeQuarrel() { mbQuarrelSuspended = false; mbQuarrelProceed = false; }
    const std::string& RetQuarrelSuspendState() const { return msQuarrelSuspendState; }
    const bool* RetBackupRequired() const { return mabBackupRequired; }

private:
    void SetName(const std::string& name) {
        if (mSetDynamicText) mSetDynamicText(1, name);
    }
    std::function<void(int, std::string_view)> mSetDynamicText;
    std::function<void(int, std::string_view)> mSetDynamicTextKey;  // token <- text of a game text key
    std::function<void(std::string_view)> mPlaySound;
    std::function<void()> mStartZoom, mPauseCamera;
    SQuarrelFx mFx;
    int mCashBonuses = 0;
    SQuarrelCeremonyState mState;
    bool mbTutorial = false;
    std::function<void()> mReturnAmbience;
    bool mbQuarrelSuspendRequested = false;  // +0x5b5
    bool mbQuarrelSuspended = false;         // state 0x18
    bool mbQuarrelProceed = false;           // +0x5b6
    std::string msQuarrelSuspendState;       // +0x5b8
    bool mabBackupRequired[4] = {};          // 0x8284cdcc..0x8284cdcf
};

}  // namespace script
