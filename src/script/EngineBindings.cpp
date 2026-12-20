// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#include "script/EngineBindings.h"

#include "script/CLuaManager.h"
#include "script/LuaBind.h"

namespace script {
namespace {

// GameText.CreateText (0x821a0888): localised text in a Script text object.
int GameTextCreateText(lua_State* L) {
    auto& manager = *XBJam::CLuaManager::FromState(L);
    if (lua_gettop(L) == 4 && lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3) && lua_isstring(L, 4)) {
        auto* host = static_cast<IGameTextHost*>(lua_touserdata(L, lua_upvalueindex(1)));
        const std::string text = host->RetText(lua_tostring(L, 4));
        XBJam::CLuaThread* thread = manager.GetLuaThread(L);
        if (!thread) return 0;
        const float x = static_cast<float>(lua_tonumber(L, 1));
        const float y = static_cast<float>(lua_tonumber(L, 2));
        lua_pushinteger(L, thread->CreateText(x, y, bind::ToInt(L, 3), text));
        return 1;
    }
    manager.Log("CreateText usage: CreateText [x] [y] [fonthandle] [text]");
    manager.DumpStack(L);
    return 0;
}

const luaL_Reg kScene[] = {
    {"RetNumButtons", bind::Thunk<&ISceneHost::RetNumButtons>},  // 0x8213dad0
    {"RetButtonData", bind::Thunk<&ISceneHost::RetButtonData>},  // 0x8213db20
    {"RetFocussedButton", bind::Thunk<&ISceneHost::RetFocussedButton>},  // 0x8213d348
    {"RetIsButtonActive", bind::Thunk<&ISceneHost::RetIsButtonActive>},  // 0x8213db88
    {nullptr, nullptr},
};

const luaL_Reg kButton[] = {
    {"RetX", bind::Thunk<&IButtonHost::RetX>},  // 0x8215ce48
    {"RetY", bind::Thunk<&IButtonHost::RetY>},  // 0x8215ce90
    {"SetPosition", bind::Thunk<&IButtonHost::SetPosition>},  // 0x8215ced8
    {"MoveTo", bind::Thunk<&IButtonHost::MoveTo>},  // 0x8215cf58
    {"RetMoveToEnded", bind::Thunk<&IButtonHost::RetMoveToEnded>},  // 0x8215d008
    {"SetIsVisible", bind::Thunk<&IButtonHost::SetIsVisible>},  // 0x8215d058
    {"Move", bind::NoOp},  // 0x824d75e0
    {"RetIsActive", bind::Thunk<&IButtonHost::RetIsActive>},  // 0x8215d0d8
    {nullptr, nullptr},
};

const luaL_Reg kEntityManager[] = {
    {"CreateText", bind::Thunk<&IEntityManagerHost::CreateText>},  // 0x821637e8
    {"DestroyText", bind::Thunk<&IEntityManagerHost::DestroyText>},  // 0x821632d8
    {"TextFadeOut", bind::Thunk<&IEntityManagerHost::TextFadeOut>},  // 0x82162960
    {"TextSetSparkle", bind::Thunk<&IEntityManagerHost::TextSetSparkle>},  // 0x82162990
    {"MarkTextDestructible", bind::Thunk<&IEntityManagerHost::MarkTextDestructible>},  // 0x821629c0
    {"UseSmallFont", bind::Thunk<&IEntityManagerHost::UseSmallFont>},  // 0x821629f0
    {nullptr, nullptr},
};

const luaL_Reg kAIData[] = {
    {"SetArtificialPlayerData", bind::KeyValueThunk<&IAIDataHost::SetArtificialPlayerData>},  // 0x821717c0
    {"SetPlayerOrder", bind::Thunk<&IAIDataHost::SetPlayerOrder>},  // 0x82170c60
    {"SkipFFF", bind::Thunk<&IAIDataHost::SkipFFF>},  // 0x82170cc8
    {"SetFreeTrial", bind::Thunk<&IAIDataHost::SetFreeTrial>},  // 0x82170ce0
    {"StartGame", bind::Thunk<&IAIDataHost::StartGame>},  // 0x82170cf8
    {"StartQuarrel", bind::Thunk<&IAIDataHost::StartQuarrel>},  // 0x82170d10
    {"NoAudio", bind::Thunk<&IAIDataHost::NoAudio>},  // 0x82170dc8
    {"NoTerrain", bind::Thunk<&IAIDataHost::NoTerrain>},  // 0x82170de0
    {"DebugCam", bind::Thunk<&IAIDataHost::DebugCam>},  // 0x82170d28
    {"SetDictionaryTest", bind::Thunk<&IAIDataHost::SetDictionaryTest>},  // 0x82170df8
    {nullptr, nullptr},
};

const luaL_Reg kAmbientEffectManager[] = {
    {"EnableEffect", bind::Thunk<&IAmbientEffectManagerHost::EnableEffect>},  // 0x82172658
    {"GenerateRandomFireball", bind::Thunk<&IAmbientEffectManagerHost::GenerateRandomFireball>},  // 0x82172b78
    {"GenerateRainbow", bind::Thunk<&IAmbientEffectManagerHost::GenerateRainbow>},  // 0x82171cd8
    {"WaitRainbow", bind::Thunk<&IAmbientEffectManagerHost::WaitRainbow>},  // 0x82171d88
    {"StopRainbow", bind::Thunk<&IAmbientEffectManagerHost::StopRainbow>},  // 0x82171e00
    {"SetEffectParameter", bind::Thunk<&IAmbientEffectManagerHost::SetEffectParameter>},  // 0x821726c8
    {nullptr, nullptr},
};

const luaL_Reg kAvatarCameraData[] = {
    {"SetAvatarCameraData", bind::KeyValueThunk<&IAvatarCameraDataHost::SetAvatarCameraData>},  // 0x82183ca8
    {nullptr, nullptr},
};

const luaL_Reg kChallengeLevelData[] = {
    {"SetChallengeLevelData", bind::KeyValueThunk<&IChallengeLevelDataHost::SetChallengeLevelData>},  // 0x821860a0
    {"SetChallengeMinWordScore", bind::Thunk<&IChallengeLevelDataHost::SetChallengeMinWordScore>},  // 0x82184ca8
    {nullptr, nullptr},
};

const luaL_Reg kGame[] = {
    {"SetCurrentPlayerName", bind::Thunk<&IGameHost::SetCurrentPlayerName>},  // 0x8218a500
    {"RetCurrentPlayerID", bind::Thunk<&IGameHost::RetCurrentPlayerID>},  // 0x82187158
    {"SetCeremonyName", bind::Thunk<&IGameHost::SetCeremonyName>},  // 0x8218a588
    {"RetIsPlayerLocal", bind::Thunk<&IGameHost::RetIsPlayerLocal>},  // 0x82187128
    {"SetWipedPlayerName", bind::Thunk<&IGameHost::SetWipedPlayerName>},  // 0x8218a610
    {"SetLinkingVerb", bind::Thunk<&IGameHost::SetLinkingVerb>},  // 0x8218b7b0
    {"SetOverviewCamera", bind::Thunk<&IGameHost::SetOverviewCamera>},  // 0x82187188
    {"AddTerritory", bind::Thunk<&IGameHost::AddTerritory>},  // 0x821871a0
    {"AddLittlePerson", bind::Thunk<&IGameHost::AddLittlePerson>},  // 0x821871e8
    {"ReinforceTerritory", bind::Thunk<&IGameHost::ReinforceTerritory>},  // 0x82187258
    {"SetCameraState", bind::Thunk<&IGameHost::SetCameraState>},  // 0x821872a0
    {"WaveLittlePeople", bind::Thunk<&IGameHost::WaveLittlePeople>},  // 0x821872e8
    {"StartAvatarAction", bind::Thunk<&IGameHost::StartAvatarAction>},  // 0x821875d8
    {"SetMapName", bind::Thunk<&IGameHost::SetMapName>},  // 0x8218b838
    {"SetSurvivorNames", bind::Thunk<&IGameHost::SetSurvivorNames>},  // 0x8218a698
    {"Vibrate", bind::Thunk<&IGameHost::Vibrate>},  // 0x82187638
    {"ReadySuddenDeath", bind::Thunk<&IGameHost::ReadySuddenDeath>},  // 0x82187850
    {"CreateLightRays", bind::Thunk<&IGameHost::CreateLightRays>},  // 0x82187928
    {"StopLightRays", bind::Thunk<&IGameHost::StopLightRays>},  // 0x821879a8
    {"DarkenTo", bind::Thunk<&IGameHost::DarkenTo>},  // 0x821879e0
    {"ReadyStormLevel", bind::Thunk<&IGameHost::ReadyStormLevel>},  // 0x82187ab8
    {"SetFinalPlacing", bind::Thunk<&IGameHost::SetFinalPlacing>},  // 0x82187ae8
    {"PlayerUnlock", bind::Thunk<&IGameHost::PlayerUnlock>},  // 0x82187b30
    {"RetGameWonCeremony", bind::Thunk<&IGameHost::RetGameWonCeremony>},  // 0x82189808
    {"RetPlayerKnockedOutCeremony", bind::Thunk<&IGameHost::RetPlayerKnockedOutCeremony>},  // 0x82189870
    {"SuddenDeath", bind::Thunk<&IGameHost::SuddenDeath>},  // 0x821898d8
    {"StartYouWipedOutTransfer", bind::Thunk<&IGameHost::StartYouWipedOutTransfer>},  // 0x821899f0
    {"EndYouWipedOutTransfer", bind::Thunk<&IGameHost::EndYouWipedOutTransfer>},  // 0x82187b70
    {"RetAchievementUnlocked", bind::Thunk<&IGameHost::RetAchievementUnlocked>},  // 0x82187bb0
    {"RetIsChallengeMode", bind::Thunk<&IGameHost::RetIsChallengeMode>},  // 0x82189a20
    {"TriggerAchievement", bind::Thunk<&IGameHost::TriggerAchievement>},  // 0x8218b8d0
    {"RetWorldSeries", bind::Thunk<&IGameHost::RetWorldSeries>},  // 0x82189a70
    {"RetRoundText", bind::Thunk<&IGameHost::RetRoundText>},  // 0x8218b9a0
    {"RetMedalType", bind::Thunk<&IGameHost::RetMedalType>},  // 0x82189ef8
    {"RetChallengeType", bind::Thunk<&IGameHost::RetChallengeType>},  // 0x82189f40
    {"RetChallengeName", bind::Thunk<&IGameHost::RetChallengeName>},  // 0x8218ba98
    {"ClearPlayers", bind::Thunk<&IGameHost::ClearPlayers>},  // 0x82189fc8
    {"StartLevelCermony", bind::Thunk<&IGameHost::StartLevelCermony>},  // 0x82189aa0
    {"EndLevelCermony", bind::Thunk<&IGameHost::EndLevelCermony>},  // 0x8218a750
    {"RetHasTargetSpoils", bind::Thunk<&IGameHost::RetHasTargetSpoils>},  // 0x82187be0
    {"SuspendAt", bind::Thunk<&IGameHost::SuspendAt>},  // 0x8218a0a0
    {"RetTutorialSuspended", bind::Thunk<&IGameHost::RetTutorialSuspended>},  // 0x8218a118
    {"TutorialProceed", bind::Thunk<&IGameHost::TutorialProceed>},  // 0x8218ab38
    {"SetTerritoryFlashing", bind::Thunk<&IGameHost::SetTerritoryFlashing>},  // 0x8218a1b0
    {"RetState", bind::Thunk<&IGameHost::RetState>},  // 0x8218a360
    {"SetNextAnagram", bind::Thunk<&IGameHost::SetNextAnagram>},  // 0x82187e70
    {"RetTransferSize", bind::Thunk<&IGameHost::RetTransferSize>},  // 0x8218ab98
    {"SetConfirmActive", bind::NoOp},  // 0x824d75e0
    {"SetEndTurnActive", bind::Thunk<&IGameHost::SetEndTurnActive>},  // 0x8218a3e0
    {"SetNextAIMove", bind::Thunk<&IGameHost::SetNextAIMove>},  // 0x82187f68
    {"StartSpotLight", bind::Thunk<&IGameHost::StartSpotLight>},  // 0x82187fc0
    {"PanSpotLight", bind::Thunk<&IGameHost::PanSpotLight>},  // 0x821880b0
    {"EndSpotLight", bind::Thunk<&IGameHost::EndSpotLight>},  // 0x82188170
    {"RetSpotLightScaling", bind::Thunk<&IGameHost::RetSpotLightScaling>},  // 0x821881c0
    {"RetMalikPlaying", bind::Thunk<&IGameHost::RetMalikPlaying>},  // 0x8218a450
    {"StartMalikTip", bind::Thunk<&IGameHost::StartMalikTip>},  // 0x82188280
    {"PlayPalTalk", bind::Thunk<&IGameHost::PlayPalTalk>},  // 0x821882b0
    {"PlayPalTip", bind::StringListThunk<&IGameHost::PlayPalTip>},  // 0x821882e8
    {"PlayPalAppear", bind::Thunk<&IGameHost::PlayPalAppear>},  // 0x821883c0
    {"PlayPalDisappear", bind::Thunk<&IGameHost::PlayPalDisappear>},  // 0x821883e8
    {"PlayPalWaitTips", bind::StringListThunk<&IGameHost::PlayPalWaitTips>},  // 0x82188410
    {"GetPlayPalTipActive", bind::Thunk<&IGameHost::GetPlayPalTipActive>},  // 0x821884e8
    {"GetPlayPalVisible", bind::Thunk<&IGameHost::GetPlayPalVisible>},  // 0x82188518
    {"GetCameraFinished", bind::Thunk<&IGameHost::GetCameraFinished>},  // 0x8218a4b0
    {nullptr, nullptr},
};

const luaL_Reg kGameCameraData[] = {
    {"SetGameCameraData", bind::KeyValueThunk<&IGameCameraDataHost::SetGameCameraData>},  // 0x8219a8b0
    {"SetFrontEndCameraData", bind::KeyValueThunk<&IGameCameraDataHost::SetFrontEndCameraData>},  // 0x8219a960
    {nullptr, nullptr},
};

const luaL_Reg kGameText[] = {
    {"CreateText", GameTextCreateText},  // 0x821a0888
    {"RetRandInt", bind::Thunk<&IGameTextHost::RetRandInt>},  // 0x8219edf0
    {"ClearDynamicText", bind::Thunk<&IGameTextHost::ClearDynamicText>},  // 0x821a05c8
    {nullptr, nullptr},
};

const luaL_Reg kQuarrel[] = {
    {"RetNumPlayers", bind::Thunk<&IQuarrelHost::RetNumPlayers>},  // 0x821d51f8
    {"SetOpponentName", bind::Thunk<&IQuarrelHost::SetOpponentName>},  // 0x821d6df8
    {"RetOpponentWord", bind::Thunk<&IQuarrelHost::RetOpponentWord>},  // 0x821d6ef8
    {"SetCeremonyName", bind::Thunk<&IQuarrelHost::SetCeremonyName>},  // 0x821d6f68
    {"SetWinnerName", bind::Thunk<&IQuarrelHost::SetWinnerName>},  // 0x821d6ff0
    {"SetLoserName", bind::Thunk<&IQuarrelHost::SetLoserName>},  // 0x821d7078
    {"SetAnagramSolverNames", bind::Thunk<&IQuarrelHost::SetAnagramSolverNames>},  // 0x821d7100
    {"RetIsWinnerLocal", bind::Thunk<&IQuarrelHost::RetIsWinnerLocal>},  // 0x821d5228
    {"RetIsLoserLocal", bind::Thunk<&IQuarrelHost::RetIsWinnerLocal>},  // 0x821d5228
    {"RetIsLocalGiantKilled", bind::Thunk<&IQuarrelHost::RetIsLocalGiantKilled>},  // 0x821d5328
    {"RetNumAnagramSolvers", bind::Thunk<&IQuarrelHost::RetNumAnagramSolvers>},  // 0x821d5370
    {"RetNumWins", bind::Thunk<&IQuarrelHost::RetNumWins>},  // 0x821d5498
    {"SetNumSquadWins", bind::Thunk<&IQuarrelHost::SetNumSquadWins>},  // 0x821d53d0
    {"RetSabotageType", bind::Thunk<&IQuarrelHost::RetSabotageType>},  // 0x821d54c8
    {"RetDamage", bind::Thunk<&IQuarrelHost::RetDamage>},  // 0x821d54f8
    {"SetLinkingVerb", bind::Thunk<&IQuarrelHost::SetLinkingVerb>},  // 0x821d9960
    {"RetBattleOfGiants", bind::Thunk<&IQuarrelHost::RetBattleOfGiants>},  // 0x821d5528
    {"RetDavidVsGoliath", bind::Thunk<&IQuarrelHost::RetDavidVsGoliath>},  // 0x821d5558
    {"RetOneTerritoryLeft", bind::Thunk<&IQuarrelHost::RetOneTerritoryLeft>},  // 0x821d5588
    {"SetAvatarWinCeremony", bind::Thunk<&IQuarrelHost::SetAvatarWinCeremony>},  // 0x821d55b8
    {"StartGiantKillerCeremony", bind::Thunk<&IQuarrelHost::StartGiantKillerCeremony>},  // 0x821d5660
    {"SetGiantKillerCeremony", bind::Thunk<&IQuarrelHost::SetGiantKillerCeremony>},  // 0x821d5690
    {"RetIsAnagramSolver", bind::Thunk<&IQuarrelHost::RetIsAnagramSolver>},  // 0x821d56a8
    {"RetSetRackState", bind::Thunk<&IQuarrelHost::RetSetRackState>},  // 0x821d56d8
    {"SetAvatarFaceOff", bind::Thunk<&IQuarrelHost::SetAvatarFaceOff>},  // 0x821d5730
    {"SetAttackCeremonyState", bind::Thunk<&IQuarrelHost::SetAttackCeremonyState>},  // 0x821d5770
    {"GetCheekyWin", bind::Thunk<&IQuarrelHost::GetCheekyWin>},  // 0x821d57b0
    {"GetIsHighScoringWin", bind::Thunk<&IQuarrelHost::GetIsHighScoringWin>},  // 0x821d57e0
    {"SetLighting", bind::Thunk<&IQuarrelHost::SetLighting>},  // 0x821d5810
    {"TriggerAchievement", bind::Thunk<&IQuarrelHost::TriggerAchievement>},  // 0x8272a640
    {"GetNonQuarrelWordPoints", bind::Thunk<&IQuarrelHost::GetNonQuarrelWordPoints>},  // 0x821d5858
    {"GetNonQuarrelAnagram", bind::Thunk<&IQuarrelHost::GetNonQuarrelAnagram>},  // 0x821d58a0
    {"GetDefenceWon", bind::Thunk<&IQuarrelHost::GetDefenceWon>},  // 0x821d58d0
    {"RetWasDownToOneTerritory", bind::Thunk<&IQuarrelHost::RetWasDownToOneTerritory>},  // 0x821d5900
    {"RetOnTheRebound", bind::Thunk<&IQuarrelHost::RetOnTheRebound>},  // 0x821d5930
    {"RetNiceRecovery", bind::Thunk<&IQuarrelHost::RetNiceRecovery>},  // 0x821d5960
    {"RetMercyless", bind::Thunk<&IQuarrelHost::RetMercyless>},  // 0x821d5990
    {"RetNiceComeback", bind::Thunk<&IQuarrelHost::RetNiceComeback>},  // 0x821d59c0
    {"StartDeaths", bind::Thunk<&IQuarrelHost::StartDeaths>},  // 0x821d6560
    {"RetNumOffensivePlayers", bind::Thunk<&IQuarrelHost::RetNumOffensivePlayers>},  // 0x821d53a0
    {"PauseCamera", bind::Thunk<&IQuarrelHost::PauseCamera>},  // 0x821d59f0
    {"PopLoserBubble", bind::Thunk<&IQuarrelHost::PopLoserBubble>},  // 0x821d5a08
    {"PopWinnerBubble", bind::Thunk<&IQuarrelHost::PopWinnerBubble>},  // 0x821d5a20
    {"StaleMateTimeDiffBreak", bind::Thunk<&IQuarrelHost::StaleMateTimeDiffBreak>},  // 0x821d5a38
    {"AwardCashBonus", bind::Thunk<&IQuarrelHost::AwardCashBonus>},  // 0x821d5a68
    {"GetWordLength", bind::Thunk<&IQuarrelHost::GetWordLength>},  // 0x821d5a80
    {"GetPixelPanelGreyID", bind::Thunk<&IQuarrelHost::GetPixelPanelGreyID>},  // 0x821d5ab0
    {"StartZoomToFormation", bind::Thunk<&IQuarrelHost::StartZoomToFormation>},  // 0x821d66d8
    {"ShowSuddenDeathPlayers", bind::Thunk<&IQuarrelHost::ShowSuddenDeathPlayers>},  // 0x821d5ad8
    {"ReturnAmbience", bind::Thunk<&IQuarrelHost::ReturnAmbience>},  // 0x821d5af0
    {"RetIsFreeTrial", bind::Thunk<&IQuarrelHost::RetIsFreeTrial>},  // 0x821d5b28
    {"GetSurrendered", bind::Thunk<&IQuarrelHost::GetSurrendered>},  // 0x821d5b88
    {"SuspendAt", bind::Thunk<&IQuarrelHost::SuspendAt>},  // 0x821d6708
    {"RetTutorialSuspended", bind::Thunk<&IQuarrelHost::RetTutorialSuspended>},  // 0x821d6748
    {"TutorialProceed", bind::Thunk<&IQuarrelHost::TutorialProceed>},  // 0x821d6798
    {"TutorialBackupRequired", bind::Thunk<&IQuarrelHost::TutorialBackupRequired>},  // 0x821d5ce8
    {"RetIsNotTutorial", bind::Thunk<&IQuarrelHost::RetIsNotTutorial>},  // 0x821d5ca0
    {nullptr, nullptr},
};

const luaL_Reg kWordList[] = {
    {"SetScoreForLetter", bind::Thunk<&IWordListHost::SetScoreForLetter>},  // 0x821f4560
    {"SetScoreForLetterGerman", bind::NoOp},  // 0x824d75e0
    {nullptr, nullptr},
};

}  // namespace

void RegisterEngineBindings(XBJam::CLuaManager& manager, const EngineHosts& hosts) {
    if (hosts.scene) manager.RegisterTable("Scene", kScene, hosts.scene);
    if (hosts.button) manager.RegisterTable("Button", kButton, hosts.button);
    if (hosts.entityManager) manager.RegisterTable("EntityManager", kEntityManager, hosts.entityManager);
    if (hosts.aiData) manager.RegisterTable("AIData", kAIData, hosts.aiData);
    if (hosts.ambientEffectManager) manager.RegisterTable("AmbientEffectManager", kAmbientEffectManager, hosts.ambientEffectManager);
    if (hosts.avatarCameraData) manager.RegisterTable("AvatarCameraData", kAvatarCameraData, hosts.avatarCameraData);
    if (hosts.challengeLevelData) manager.RegisterTable("ChallengeLevelData", kChallengeLevelData, hosts.challengeLevelData);
    if (hosts.game) manager.RegisterTable("Game", kGame, hosts.game);
    if (hosts.gameCameraData) manager.RegisterTable("GameCameraData", kGameCameraData, hosts.gameCameraData);
    if (hosts.gameText) manager.RegisterTable("GameText", kGameText, hosts.gameText);
    if (hosts.quarrel) manager.RegisterTable("Quarrel", kQuarrel, hosts.quarrel);
    if (hosts.wordList) manager.RegisterTable("WordList", kWordList, hosts.wordList);
}

const luaL_Reg* EngineTable(std::string_view tableName) {
    if (tableName == "Scene") return kScene;
    if (tableName == "Button") return kButton;
    if (tableName == "EntityManager") return kEntityManager;
    if (tableName == "AIData") return kAIData;
    if (tableName == "AmbientEffectManager") return kAmbientEffectManager;
    if (tableName == "AvatarCameraData") return kAvatarCameraData;
    if (tableName == "ChallengeLevelData") return kChallengeLevelData;
    if (tableName == "Game") return kGame;
    if (tableName == "GameCameraData") return kGameCameraData;
    if (tableName == "GameText") return kGameText;
    if (tableName == "Quarrel") return kQuarrel;
    if (tableName == "WordList") return kWordList;
    return nullptr;
}

}  // namespace script
