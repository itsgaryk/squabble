// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#include "script/hosts/LoggingHosts.h"

#include <sstream>

namespace script {
namespace {

void Append(std::ostringstream& out, std::string_view value) { out << '"' << value << '"'; }
void Append(std::ostringstream& out, bool value) { out << (value ? "true" : "false"); }
void Append(std::ostringstream& out, int value) { out << value; }
void Append(std::ostringstream& out, float value) { out << value; }
void Append(std::ostringstream& out, double value) { out << value; }
void Append(std::ostringstream& out, const ScriptValue& value) {
    if (value.isString) Append(out, std::string_view(value.text)); else out << value.number;
}
void Append(std::ostringstream& out, const std::vector<std::string>& values) {
    for (size_t i = 0; i < values.size(); ++i) {
        if (i) out << ", ";
        Append(out, std::string_view(values[i]));
    }
}

template <class... Args>
std::string Format(const char* function, const Args&... args) {
    std::ostringstream out;
    out << function << '(';
    int index = 0;
    ((out << (index++ ? ", " : ""), Append(out, args)), ...);
    out << ')';
    return out.str();
}

}  // namespace

int LoggingSceneHost::RetNumButtons(int scene) {
    LogCall(Format("Scene.RetNumButtons", scene));
    return {};
}

int LoggingSceneHost::RetButtonData(int scene, int index) {
    LogCall(Format("Scene.RetButtonData", scene, index));
    return {};
}

int LoggingSceneHost::RetFocussedButton(int scene) {
    LogCall(Format("Scene.RetFocussedButton", scene));
    return {};
}

bool LoggingSceneHost::RetIsButtonActive(int scene, int index) {
    LogCall(Format("Scene.RetIsButtonActive", scene, index));
    return {};
}

float LoggingButtonHost::RetX(int button) {
    LogCall(Format("Button.RetX", button));
    return {};
}

float LoggingButtonHost::RetY(int button) {
    LogCall(Format("Button.RetY", button));
    return {};
}

void LoggingButtonHost::SetPosition(int button, float x, float y) {
    LogCall(Format("Button.SetPosition", button, x, y));
}

void LoggingButtonHost::MoveTo(int button, float x, float y, float time) {
    LogCall(Format("Button.MoveTo", button, x, y, time));
}

bool LoggingButtonHost::RetMoveToEnded(int button) {
    LogCall(Format("Button.RetMoveToEnded", button));
    return {};
}

void LoggingButtonHost::SetIsVisible(int button, bool visible) {
    LogCall(Format("Button.SetIsVisible", button, visible));
}

bool LoggingButtonHost::RetIsActive(int button) {
    LogCall(Format("Button.RetIsActive", button));
    return {};
}

int LoggingEntityManagerHost::CreateText(float x, float y, std::string_view textKey, float scale, int style, bool flag) {
    LogCall(Format("EntityManager.CreateText", x, y, textKey, scale, style, flag));
    return {};
}

void LoggingEntityManagerHost::DestroyText(int text) {
    LogCall(Format("EntityManager.DestroyText", text));
}

void LoggingEntityManagerHost::TextFadeOut(int text) {
    LogCall(Format("EntityManager.TextFadeOut", text));
}

void LoggingEntityManagerHost::TextSetSparkle(int text) {
    LogCall(Format("EntityManager.TextSetSparkle", text));
}

void LoggingEntityManagerHost::MarkTextDestructible(int text) {
    LogCall(Format("EntityManager.MarkTextDestructible", text));
}

void LoggingEntityManagerHost::UseSmallFont(bool small) {
    LogCall(Format("EntityManager.UseSmallFont", small));
}

void LoggingAIDataHost::SetArtificialPlayerData(double key, const ScriptValue& value) {
    LogCall(Format("AIData.SetArtificialPlayerData", key, value));
}

void LoggingAIDataHost::SetPlayerOrder(int slot, int player) {
    LogCall(Format("AIData.SetPlayerOrder", slot, player));
}

void LoggingAIDataHost::SkipFFF() {
    LogCall(Format("AIData.SkipFFF"));
}

void LoggingAIDataHost::SetFreeTrial() {
    LogCall(Format("AIData.SetFreeTrial"));
}

void LoggingAIDataHost::StartGame() {
    LogCall(Format("AIData.StartGame"));
}

void LoggingAIDataHost::StartQuarrel() {
    LogCall(Format("AIData.StartQuarrel"));
}

void LoggingAIDataHost::NoAudio() {
    LogCall(Format("AIData.NoAudio"));
}

void LoggingAIDataHost::NoTerrain() {
    LogCall(Format("AIData.NoTerrain"));
}

void LoggingAIDataHost::DebugCam() {
    LogCall(Format("AIData.DebugCam"));
}

void LoggingAIDataHost::SetDictionaryTest() {
    LogCall(Format("AIData.SetDictionaryTest"));
}

void LoggingAmbientEffectManagerHost::EnableEffect(int effect, bool enable) {
    LogCall(Format("AmbientEffectManager.EnableEffect", effect, enable));
}

void LoggingAmbientEffectManagerHost::GenerateRandomFireball() {
    LogCall(Format("AmbientEffectManager.GenerateRandomFireball"));
}

void LoggingAmbientEffectManagerHost::GenerateRainbow(bool flag) {
    LogCall(Format("AmbientEffectManager.GenerateRainbow", flag));
}

bool LoggingAmbientEffectManagerHost::WaitRainbow() {
    LogCall(Format("AmbientEffectManager.WaitRainbow"));
    return {};
}

void LoggingAmbientEffectManagerHost::StopRainbow() {
    LogCall(Format("AmbientEffectManager.StopRainbow"));
}

void LoggingAmbientEffectManagerHost::SetEffectParameter(int effect, int parameter, float value) {
    LogCall(Format("AmbientEffectManager.SetEffectParameter", effect, parameter, value));
}

void LoggingAvatarCameraDataHost::SetAvatarCameraData(double key, double value) {
    LogCall(Format("AvatarCameraData.SetAvatarCameraData", key, value));
}

void LoggingChallengeLevelDataHost::SetChallengeLevelData(double key, const ScriptValue& value) {
    LogCall(Format("ChallengeLevelData.SetChallengeLevelData", key, value));
}

void LoggingChallengeLevelDataHost::SetChallengeMinWordScore(int score) {
    LogCall(Format("ChallengeLevelData.SetChallengeMinWordScore", score));
}

void LoggingGameHost::SetCurrentPlayerName() {
    LogCall(Format("Game.SetCurrentPlayerName"));
}

int LoggingGameHost::RetCurrentPlayerID() {
    LogCall(Format("Game.RetCurrentPlayerID"));
    return {};
}

void LoggingGameHost::SetCeremonyName() {
    LogCall(Format("Game.SetCeremonyName"));
}

bool LoggingGameHost::RetIsPlayerLocal() {
    LogCall(Format("Game.RetIsPlayerLocal"));
    return {};
}

void LoggingGameHost::SetWipedPlayerName() {
    LogCall(Format("Game.SetWipedPlayerName"));
}

void LoggingGameHost::SetLinkingVerb() {
    LogCall(Format("Game.SetLinkingVerb"));
}

void LoggingGameHost::SetOverviewCamera() {
    LogCall(Format("Game.SetOverviewCamera"));
}

bool LoggingGameHost::AddTerritory() {
    LogCall(Format("Game.AddTerritory"));
    return {};
}

bool LoggingGameHost::AddLittlePerson(float flag) {
    LogCall(Format("Game.AddLittlePerson", flag));
    return {};
}

bool LoggingGameHost::ReinforceTerritory() {
    LogCall(Format("Game.ReinforceTerritory"));
    return {};
}

void LoggingGameHost::SetCameraState(int state) {
    LogCall(Format("Game.SetCameraState", state));
}

void LoggingGameHost::WaveLittlePeople() {
    LogCall(Format("Game.WaveLittlePeople"));
}

void LoggingGameHost::StartAvatarAction(int player, int action) {
    LogCall(Format("Game.StartAvatarAction", player, action));
}

void LoggingGameHost::SetMapName() {
    LogCall(Format("Game.SetMapName"));
}

void LoggingGameHost::SetSurvivorNames() {
    LogCall(Format("Game.SetSurvivorNames"));
}

void LoggingGameHost::Vibrate(int strength) {
    LogCall(Format("Game.Vibrate", strength));
}

void LoggingGameHost::ReadySuddenDeath() {
    LogCall(Format("Game.ReadySuddenDeath"));
}

void LoggingGameHost::CreateLightRays(float x, float y, float scale) {
    LogCall(Format("Game.CreateLightRays", x, y, scale));
}

void LoggingGameHost::StopLightRays() {
    LogCall(Format("Game.StopLightRays"));
}

void LoggingGameHost::DarkenTo(float amount) {
    LogCall(Format("Game.DarkenTo", amount));
}

void LoggingGameHost::ReadyStormLevel() {
    LogCall(Format("Game.ReadyStormLevel"));
}

void LoggingGameHost::SetFinalPlacing(int placing) {
    LogCall(Format("Game.SetFinalPlacing", placing));
}

void LoggingGameHost::PlayerUnlock(int player) {
    LogCall(Format("Game.PlayerUnlock", player));
}

std::string LoggingGameHost::RetGameWonCeremony() {
    LogCall(Format("Game.RetGameWonCeremony"));
    return {};
}

std::string LoggingGameHost::RetPlayerKnockedOutCeremony() {
    LogCall(Format("Game.RetPlayerKnockedOutCeremony"));
    return {};
}

void LoggingGameHost::SuddenDeath() {
    LogCall(Format("Game.SuddenDeath"));
}

void LoggingGameHost::StartYouWipedOutTransfer() {
    LogCall(Format("Game.StartYouWipedOutTransfer"));
}

void LoggingGameHost::EndYouWipedOutTransfer() {
    LogCall(Format("Game.EndYouWipedOutTransfer"));
}

bool LoggingGameHost::RetAchievementUnlocked() {
    LogCall(Format("Game.RetAchievementUnlocked"));
    return {};
}

bool LoggingGameHost::RetIsChallengeMode() {
    LogCall(Format("Game.RetIsChallengeMode"));
    return {};
}

void LoggingGameHost::TriggerAchievement() {
    LogCall(Format("Game.TriggerAchievement"));
}

bool LoggingGameHost::RetWorldSeries() {
    LogCall(Format("Game.RetWorldSeries"));
    return {};
}

void LoggingGameHost::RetRoundText() {
    LogCall(Format("Game.RetRoundText"));
}

int LoggingGameHost::RetMedalType() {
    LogCall(Format("Game.RetMedalType"));
    return {};
}

int LoggingGameHost::RetChallengeType() {
    LogCall(Format("Game.RetChallengeType"));
    return {};
}

void LoggingGameHost::RetChallengeName() {
    LogCall(Format("Game.RetChallengeName"));
}

void LoggingGameHost::ClearPlayers() {
    LogCall(Format("Game.ClearPlayers"));
}

void LoggingGameHost::StartLevelCermony(int stage) {
    LogCall(Format("Game.StartLevelCermony", stage));
}

void LoggingGameHost::EndLevelCermony(int stage) {
    LogCall(Format("Game.EndLevelCermony", stage));
}

bool LoggingGameHost::RetHasTargetSpoils() {
    LogCall(Format("Game.RetHasTargetSpoils"));
    return {};
}

void LoggingGameHost::SuspendAt(std::string_view state, bool beforeChange) {
    LogCall(Format("Game.SuspendAt", state, beforeChange));
}

bool LoggingGameHost::RetTutorialSuspended() {
    LogCall(Format("Game.RetTutorialSuspended"));
    return {};
}

void LoggingGameHost::TutorialProceed() {
    LogCall(Format("Game.TutorialProceed"));
}

void LoggingGameHost::SetTerritoryFlashing(int territory, bool flashing) {
    LogCall(Format("Game.SetTerritoryFlashing", territory, flashing));
}

std::string LoggingGameHost::RetState() {
    LogCall(Format("Game.RetState"));
    return {};
}

void LoggingGameHost::SetNextAnagram(std::string_view letters, std::string_view word1, std::string_view word2, std::string_view word3) {
    LogCall(Format("Game.SetNextAnagram", letters, word1, word2, word3));
}

int LoggingGameHost::RetTransferSize() {
    LogCall(Format("Game.RetTransferSize"));
    return {};
}

void LoggingGameHost::SetEndTurnActive(bool active) {
    LogCall(Format("Game.SetEndTurnActive", active));
}

void LoggingGameHost::SetNextAIMove(int from, int to) {
    LogCall(Format("Game.SetNextAIMove", from, to));
}

void LoggingGameHost::StartSpotLight(int territory, float time) {
    LogCall(Format("Game.StartSpotLight", territory, time));
}

void LoggingGameHost::PanSpotLight(int territory, float time) {
    LogCall(Format("Game.PanSpotLight", territory, time));
}

void LoggingGameHost::EndSpotLight() {
    LogCall(Format("Game.EndSpotLight"));
}

bool LoggingGameHost::RetSpotLightScaling() {
    LogCall(Format("Game.RetSpotLightScaling"));
    return {};
}

bool LoggingGameHost::RetMalikPlaying() {
    LogCall(Format("Game.RetMalikPlaying"));
    return {};
}

void LoggingGameHost::StartMalikTip() {
    LogCall(Format("Game.StartMalikTip"));
}

void LoggingGameHost::PlayPalTalk(std::string_view textKey) {
    LogCall(Format("Game.PlayPalTalk", textKey));
}

void LoggingGameHost::PlayPalTip(const std::vector<std::string>& textKeys) {
    LogCall(Format("Game.PlayPalTip", textKeys));
}

void LoggingGameHost::PlayPalAppear() {
    LogCall(Format("Game.PlayPalAppear"));
}

void LoggingGameHost::PlayPalDisappear() {
    LogCall(Format("Game.PlayPalDisappear"));
}

void LoggingGameHost::PlayPalWaitTips(const std::vector<std::string>& textKeys) {
    LogCall(Format("Game.PlayPalWaitTips", textKeys));
}

bool LoggingGameHost::GetPlayPalTipActive() {
    LogCall(Format("Game.GetPlayPalTipActive"));
    return {};
}

bool LoggingGameHost::GetPlayPalVisible() {
    LogCall(Format("Game.GetPlayPalVisible"));
    return {};
}

bool LoggingGameHost::GetCameraFinished() {
    LogCall(Format("Game.GetCameraFinished"));
    return {};
}

void LoggingGameCameraDataHost::SetGameCameraData(double key, double value) {
    LogCall(Format("GameCameraData.SetGameCameraData", key, value));
}

void LoggingGameCameraDataHost::SetFrontEndCameraData(double key, double value) {
    LogCall(Format("GameCameraData.SetFrontEndCameraData", key, value));
}

std::string LoggingGameTextHost::RetText(std::string_view textKey) {
    LogCall(Format("GameText.RetText", textKey));
    return {};
}

int LoggingGameTextHost::RetRandInt(int max) {
    LogCall(Format("GameText.RetRandInt", max));
    return {};
}

void LoggingGameTextHost::ClearDynamicText() {
    LogCall(Format("GameText.ClearDynamicText"));
}

int LoggingQuarrelHost::RetNumPlayers() {
    LogCall(Format("Quarrel.RetNumPlayers"));
    return {};
}

void LoggingQuarrelHost::SetOpponentName(int player, int which) {
    LogCall(Format("Quarrel.SetOpponentName", player, which));
}

std::string LoggingQuarrelHost::RetOpponentWord(int player) {
    LogCall(Format("Quarrel.RetOpponentWord", player));
    return {};
}

void LoggingQuarrelHost::SetCeremonyName() {
    LogCall(Format("Quarrel.SetCeremonyName"));
}

void LoggingQuarrelHost::SetWinnerName() {
    LogCall(Format("Quarrel.SetWinnerName"));
}

void LoggingQuarrelHost::SetLoserName() {
    LogCall(Format("Quarrel.SetLoserName"));
}

void LoggingQuarrelHost::SetAnagramSolverNames() {
    LogCall(Format("Quarrel.SetAnagramSolverNames"));
}

bool LoggingQuarrelHost::RetIsWinnerLocal() {
    LogCall(Format("Quarrel.RetIsWinnerLocal"));
    return {};
}

bool LoggingQuarrelHost::RetIsLocalGiantKilled() {
    LogCall(Format("Quarrel.RetIsLocalGiantKilled"));
    return {};
}

int LoggingQuarrelHost::RetNumAnagramSolvers() {
    LogCall(Format("Quarrel.RetNumAnagramSolvers"));
    return {};
}

int LoggingQuarrelHost::RetNumWins() {
    LogCall(Format("Quarrel.RetNumWins"));
    return {};
}

void LoggingQuarrelHost::SetNumSquadWins() {
    LogCall(Format("Quarrel.SetNumSquadWins"));
}

int LoggingQuarrelHost::RetSabotageType() {
    LogCall(Format("Quarrel.RetSabotageType"));
    return {};
}

int LoggingQuarrelHost::RetDamage() {
    LogCall(Format("Quarrel.RetDamage"));
    return {};
}

void LoggingQuarrelHost::SetLinkingVerb() {
    LogCall(Format("Quarrel.SetLinkingVerb"));
}

bool LoggingQuarrelHost::RetBattleOfGiants() {
    LogCall(Format("Quarrel.RetBattleOfGiants"));
    return {};
}

bool LoggingQuarrelHost::RetDavidVsGoliath() {
    LogCall(Format("Quarrel.RetDavidVsGoliath"));
    return {};
}

bool LoggingQuarrelHost::RetOneTerritoryLeft() {
    LogCall(Format("Quarrel.RetOneTerritoryLeft"));
    return {};
}

void LoggingQuarrelHost::SetAvatarWinCeremony() {
    LogCall(Format("Quarrel.SetAvatarWinCeremony"));
}

void LoggingQuarrelHost::StartGiantKillerCeremony() {
    LogCall(Format("Quarrel.StartGiantKillerCeremony"));
}

void LoggingQuarrelHost::SetGiantKillerCeremony() {
    LogCall(Format("Quarrel.SetGiantKillerCeremony"));
}

bool LoggingQuarrelHost::RetIsAnagramSolver() {
    LogCall(Format("Quarrel.RetIsAnagramSolver"));
    return {};
}

bool LoggingQuarrelHost::RetSetRackState(int state) {
    LogCall(Format("Quarrel.RetSetRackState", state));
    return {};
}

void LoggingQuarrelHost::SetAvatarFaceOff(int state) {
    LogCall(Format("Quarrel.SetAvatarFaceOff", state));
}

void LoggingQuarrelHost::SetAttackCeremonyState(int state) {
    LogCall(Format("Quarrel.SetAttackCeremonyState", state));
}

bool LoggingQuarrelHost::GetCheekyWin() {
    LogCall(Format("Quarrel.GetCheekyWin"));
    return {};
}

bool LoggingQuarrelHost::GetIsHighScoringWin() {
    LogCall(Format("Quarrel.GetIsHighScoringWin"));
    return {};
}

void LoggingQuarrelHost::SetLighting(float on) {
    LogCall(Format("Quarrel.SetLighting", on));
}

void LoggingQuarrelHost::TriggerAchievement() {
    LogCall(Format("Quarrel.TriggerAchievement"));
}

int LoggingQuarrelHost::GetNonQuarrelWordPoints() {
    LogCall(Format("Quarrel.GetNonQuarrelWordPoints"));
    return {};
}

bool LoggingQuarrelHost::GetNonQuarrelAnagram() {
    LogCall(Format("Quarrel.GetNonQuarrelAnagram"));
    return {};
}

bool LoggingQuarrelHost::GetDefenceWon() {
    LogCall(Format("Quarrel.GetDefenceWon"));
    return {};
}

bool LoggingQuarrelHost::RetWasDownToOneTerritory() {
    LogCall(Format("Quarrel.RetWasDownToOneTerritory"));
    return {};
}

bool LoggingQuarrelHost::RetOnTheRebound() {
    LogCall(Format("Quarrel.RetOnTheRebound"));
    return {};
}

bool LoggingQuarrelHost::RetNiceRecovery() {
    LogCall(Format("Quarrel.RetNiceRecovery"));
    return {};
}

bool LoggingQuarrelHost::RetMercyless() {
    LogCall(Format("Quarrel.RetMercyless"));
    return {};
}

bool LoggingQuarrelHost::RetNiceComeback() {
    LogCall(Format("Quarrel.RetNiceComeback"));
    return {};
}

void LoggingQuarrelHost::StartDeaths() {
    LogCall(Format("Quarrel.StartDeaths"));
}

int LoggingQuarrelHost::RetNumOffensivePlayers() {
    LogCall(Format("Quarrel.RetNumOffensivePlayers"));
    return {};
}

void LoggingQuarrelHost::PauseCamera() {
    LogCall(Format("Quarrel.PauseCamera"));
}

void LoggingQuarrelHost::PopLoserBubble() {
    LogCall(Format("Quarrel.PopLoserBubble"));
}

void LoggingQuarrelHost::PopWinnerBubble() {
    LogCall(Format("Quarrel.PopWinnerBubble"));
}

bool LoggingQuarrelHost::StaleMateTimeDiffBreak() {
    LogCall(Format("Quarrel.StaleMateTimeDiffBreak"));
    return {};
}

void LoggingQuarrelHost::AwardCashBonus() {
    LogCall(Format("Quarrel.AwardCashBonus"));
}

int LoggingQuarrelHost::GetWordLength() {
    LogCall(Format("Quarrel.GetWordLength"));
    return {};
}

int LoggingQuarrelHost::GetPixelPanelGreyID() {
    LogCall(Format("Quarrel.GetPixelPanelGreyID"));
    return {};
}

void LoggingQuarrelHost::StartZoomToFormation() {
    LogCall(Format("Quarrel.StartZoomToFormation"));
}

void LoggingQuarrelHost::ShowSuddenDeathPlayers() {
    LogCall(Format("Quarrel.ShowSuddenDeathPlayers"));
}

void LoggingQuarrelHost::ReturnAmbience() {
    LogCall(Format("Quarrel.ReturnAmbience"));
}

bool LoggingQuarrelHost::RetIsFreeTrial() {
    LogCall(Format("Quarrel.RetIsFreeTrial"));
    return {};
}

bool LoggingQuarrelHost::GetSurrendered() {
    LogCall(Format("Quarrel.GetSurrendered"));
    return {};
}

void LoggingQuarrelHost::SuspendAt(std::string_view state) {
    LogCall(Format("Quarrel.SuspendAt", state));
}

bool LoggingQuarrelHost::RetTutorialSuspended() {
    LogCall(Format("Quarrel.RetTutorialSuspended"));
    return {};
}

void LoggingQuarrelHost::TutorialProceed() {
    LogCall(Format("Quarrel.TutorialProceed"));
}

void LoggingQuarrelHost::TutorialBackupRequired(bool a, bool b, bool c, bool d) {
    LogCall(Format("Quarrel.TutorialBackupRequired", a, b, c, d));
}

bool LoggingQuarrelHost::RetIsNotTutorial() {
    LogCall(Format("Quarrel.RetIsNotTutorial"));
    return {};
}

void LoggingWordListHost::SetScoreForLetter(std::string_view letter, float score) {
    LogCall(Format("WordList.SetScoreForLetter", letter, score));
}

LoggingHosts::LoggingHosts(LogSink sink)
    : mScene(sink),
      mButton(sink),
      mEntityManager(sink),
      mAIData(sink),
      mAmbientEffectManager(sink),
      mAvatarCameraData(sink),
      mChallengeLevelData(sink),
      mGame(sink),
      mGameCameraData(sink),
      mGameText(sink),
      mQuarrel(sink),
      mWordList(sink) {}

EngineHosts LoggingHosts::Hosts() {
    EngineHosts hosts;
    hosts.scene = &mScene;
    hosts.button = &mButton;
    hosts.entityManager = &mEntityManager;
    hosts.aiData = &mAIData;
    hosts.ambientEffectManager = &mAmbientEffectManager;
    hosts.avatarCameraData = &mAvatarCameraData;
    hosts.challengeLevelData = &mChallengeLevelData;
    hosts.game = &mGame;
    hosts.gameCameraData = &mGameCameraData;
    hosts.gameText = &mGameText;
    hosts.quarrel = &mQuarrel;
    hosts.wordList = &mWordList;
    return hosts;
}

}  // namespace script
