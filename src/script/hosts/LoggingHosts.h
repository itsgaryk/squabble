// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

// Logging stubs for every engine binding interface, so the bindings compile and
// run before the game, render and audio modules implement them. Each call logs
// "Table.Function(args)" and returns a default value (0, false, "").
#pragma once

#include "script/hosts/ISceneHost.h"
#include "script/hosts/IButtonHost.h"
#include "script/hosts/IEntityManagerHost.h"
#include "script/hosts/IAIDataHost.h"
#include "script/hosts/IAmbientEffectManagerHost.h"
#include "script/hosts/IAvatarCameraDataHost.h"
#include "script/hosts/IChallengeLevelDataHost.h"
#include "script/hosts/IGameHost.h"
#include "script/hosts/IGameCameraDataHost.h"
#include "script/hosts/IGameTextHost.h"
#include "script/hosts/IQuarrelHost.h"
#include "script/hosts/IWordListHost.h"
#include "script/EngineBindings.h"

namespace script {

class LoggingHostBase {
public:
    explicit LoggingHostBase(LogSink sink) : mSink(std::move(sink)) {}

protected:
    void LogCall(std::string_view call) const {
        if (mSink) mSink(call);
    }

private:
    LogSink mSink;
};

class LoggingSceneHost : public ISceneHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    int RetNumButtons(int scene) override;
    int RetButtonData(int scene, int index) override;
    int RetFocussedButton(int scene) override;
    bool RetIsButtonActive(int scene, int index) override;
};

class LoggingButtonHost : public IButtonHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    float RetX(int button) override;
    float RetY(int button) override;
    void SetPosition(int button, float x, float y) override;
    void MoveTo(int button, float x, float y, float time) override;
    bool RetMoveToEnded(int button) override;
    void SetIsVisible(int button, bool visible) override;
    bool RetIsActive(int button) override;
};

class LoggingEntityManagerHost : public IEntityManagerHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    int CreateText(float x, float y, std::string_view textKey, float scale, int style, bool flag) override;
    void DestroyText(int text) override;
    void TextFadeOut(int text) override;
    void TextSetSparkle(int text) override;
    void MarkTextDestructible(int text) override;
    void UseSmallFont(bool small) override;
};

class LoggingAIDataHost : public IAIDataHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    void SetArtificialPlayerData(double key, const ScriptValue& value) override;
    void SetPlayerOrder(int slot, int player) override;
    void SkipFFF() override;
    void SetFreeTrial() override;
    void StartGame() override;
    void StartQuarrel() override;
    void NoAudio() override;
    void NoTerrain() override;
    void DebugCam() override;
    void SetDictionaryTest() override;
};

class LoggingAmbientEffectManagerHost : public IAmbientEffectManagerHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    void EnableEffect(int effect, bool enable) override;
    void GenerateRandomFireball() override;
    void GenerateRainbow(bool flag) override;
    bool WaitRainbow() override;
    void StopRainbow() override;
    void SetEffectParameter(int effect, int parameter, float value) override;
};

class LoggingAvatarCameraDataHost : public IAvatarCameraDataHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    void SetAvatarCameraData(double key, double value) override;
};

class LoggingChallengeLevelDataHost : public IChallengeLevelDataHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    void SetChallengeLevelData(double key, const ScriptValue& value) override;
    void SetChallengeMinWordScore(int score) override;
};

class LoggingGameHost : public IGameHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    void SetCurrentPlayerName() override;
    int RetCurrentPlayerID() override;
    void SetCeremonyName() override;
    bool RetIsPlayerLocal() override;
    void SetWipedPlayerName() override;
    void SetLinkingVerb() override;
    void SetOverviewCamera() override;
    bool AddTerritory() override;
    bool AddLittlePerson(float flag) override;
    bool ReinforceTerritory() override;
    void SetCameraState(int state) override;
    void WaveLittlePeople() override;
    void StartAvatarAction(int player, int action) override;
    void SetMapName() override;
    void SetSurvivorNames() override;
    void Vibrate(int strength) override;
    void ReadySuddenDeath() override;
    void CreateLightRays(float x, float y, float scale) override;
    void StopLightRays() override;
    void DarkenTo(float amount) override;
    void ReadyStormLevel() override;
    void SetFinalPlacing(int placing) override;
    void PlayerUnlock(int player) override;
    std::string RetGameWonCeremony() override;
    std::string RetPlayerKnockedOutCeremony() override;
    void SuddenDeath() override;
    void StartYouWipedOutTransfer() override;
    void EndYouWipedOutTransfer() override;
    bool RetAchievementUnlocked() override;
    bool RetIsChallengeMode() override;
    void TriggerAchievement() override;
    bool RetWorldSeries() override;
    void RetRoundText() override;
    int RetMedalType() override;
    int RetChallengeType() override;
    void RetChallengeName() override;
    void ClearPlayers() override;
    void StartLevelCermony(int stage) override;
    void EndLevelCermony(int stage) override;
    bool RetHasTargetSpoils() override;
    void SuspendAt(std::string_view state, bool beforeChange) override;
    bool RetTutorialSuspended() override;
    void TutorialProceed() override;
    void SetTerritoryFlashing(int territory, bool flashing) override;
    std::string RetState() override;
    void SetNextAnagram(std::string_view letters, std::string_view word1, std::string_view word2, std::string_view word3) override;
    int RetTransferSize() override;
    void SetEndTurnActive(bool active) override;
    void SetNextAIMove(int from, int to) override;
    void StartSpotLight(int territory, float time) override;
    void PanSpotLight(int territory, float time) override;
    void EndSpotLight() override;
    bool RetSpotLightScaling() override;
    bool RetMalikPlaying() override;
    void StartMalikTip() override;
    void PlayPalTalk(std::string_view textKey) override;
    void PlayPalTip(const std::vector<std::string>& textKeys) override;
    void PlayPalAppear() override;
    void PlayPalDisappear() override;
    void PlayPalWaitTips(const std::vector<std::string>& textKeys) override;
    bool GetPlayPalTipActive() override;
    bool GetPlayPalVisible() override;
    bool GetCameraFinished() override;
};

class LoggingGameCameraDataHost : public IGameCameraDataHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    void SetGameCameraData(double key, double value) override;
    void SetFrontEndCameraData(double key, double value) override;
};

class LoggingGameTextHost : public IGameTextHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    std::string RetText(std::string_view textKey) override;
    int RetRandInt(int max) override;
    void ClearDynamicText() override;
};

class LoggingQuarrelHost : public IQuarrelHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    int RetNumPlayers() override;
    void SetOpponentName(int player, int which) override;
    std::string RetOpponentWord(int player) override;
    void SetCeremonyName() override;
    void SetWinnerName() override;
    void SetLoserName() override;
    void SetAnagramSolverNames() override;
    bool RetIsWinnerLocal() override;
    bool RetIsLocalGiantKilled() override;
    int RetNumAnagramSolvers() override;
    int RetNumWins() override;
    void SetNumSquadWins() override;
    int RetSabotageType() override;
    int RetDamage() override;
    void SetLinkingVerb() override;
    bool RetBattleOfGiants() override;
    bool RetDavidVsGoliath() override;
    bool RetOneTerritoryLeft() override;
    void SetAvatarWinCeremony() override;
    void StartGiantKillerCeremony() override;
    void SetGiantKillerCeremony() override;
    bool RetIsAnagramSolver() override;
    bool RetSetRackState(int state) override;
    void SetAvatarFaceOff(int state) override;
    void SetAttackCeremonyState(int state) override;
    bool GetCheekyWin() override;
    bool GetIsHighScoringWin() override;
    void SetLighting(float on) override;
    void TriggerAchievement() override;
    int GetNonQuarrelWordPoints() override;
    bool GetNonQuarrelAnagram() override;
    bool GetDefenceWon() override;
    bool RetWasDownToOneTerritory() override;
    bool RetOnTheRebound() override;
    bool RetNiceRecovery() override;
    bool RetMercyless() override;
    bool RetNiceComeback() override;
    void StartDeaths() override;
    int RetNumOffensivePlayers() override;
    void PauseCamera() override;
    void PopLoserBubble() override;
    void PopWinnerBubble() override;
    bool StaleMateTimeDiffBreak() override;
    void AwardCashBonus() override;
    int GetWordLength() override;
    int GetPixelPanelGreyID() override;
    void StartZoomToFormation() override;
    void ShowSuddenDeathPlayers() override;
    void ReturnAmbience() override;
    bool RetIsFreeTrial() override;
    bool GetSurrendered() override;
    void SuspendAt(std::string_view state) override;
    bool RetTutorialSuspended() override;
    void TutorialProceed() override;
    void TutorialBackupRequired(bool a, bool b, bool c, bool d) override;
    bool RetIsNotTutorial() override;
};

class LoggingWordListHost : public IWordListHost, protected LoggingHostBase {
public:
    using LoggingHostBase::LoggingHostBase;
    void SetScoreForLetter(std::string_view letter, float score) override;
};

// Owns one logging stub per table.
class LoggingHosts {
public:
    explicit LoggingHosts(LogSink sink);
    EngineHosts Hosts();

private:
    LoggingSceneHost mScene;
    LoggingButtonHost mButton;
    LoggingEntityManagerHost mEntityManager;
    LoggingAIDataHost mAIData;
    LoggingAmbientEffectManagerHost mAmbientEffectManager;
    LoggingAvatarCameraDataHost mAvatarCameraData;
    LoggingChallengeLevelDataHost mChallengeLevelData;
    LoggingGameHost mGame;
    LoggingGameCameraDataHost mGameCameraData;
    LoggingGameTextHost mGameText;
    LoggingQuarrelHost mQuarrel;
    LoggingWordListHost mWordList;
};

}  // namespace script
