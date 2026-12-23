// Unit tests for the game-backed Lua hosts and the level transform. No game data.
#include "platform/Platform.h"
#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "ui/FrontEnd.h"
#include "support/Check.h"

#include <cmath>
#include <filesystem>

#include "app/LevelView.h"
#include "app/PlayerProfile.h"
#include "app/SpoilsMeter.h"
#include "engine/PlayerName.h"
#include "engine/TitleStorage.h"
#include "game/WordList.h"
#include "render/FontGlyphs.h"
#include "script/CLuaManager.h"
#include "script/hosts/CameraData.h"
#include "script/hosts/GameHosts.h"

namespace {

class StringFiles final : public script::IScriptFileSystem {
public:
    std::optional<std::string> ReadFile(std::string_view) override { return std::nullopt; }
};

bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

}  // namespace

TEST(DisplayOptions) {
    platform::DisplayMode mode = platform::DisplayMode::Windowed;
    CHECK(platform::ParseDisplayMode("borderless", &mode) && mode == platform::DisplayMode::Borderless);
    CHECK(platform::ParseDisplayMode("fullscreen", &mode) && mode == platform::DisplayMode::FullScreen);
    CHECK(!platform::ParseDisplayMode("tv", &mode));
    int w = 1, h = 2;
    for (const char* bad : {"", "1920", "1920x", "x1080", "1920x1080p", "10x10", "99999x1080", "-1920x1080"})
        CHECK(!platform::ParseResolution(bad, &w, &h));
    CHECK(w == 1 && h == 2);
    CHECK(platform::ParseResolution("3840x2160", &w, &h) && w == 3840 && h == 2160);
    platform::FitSize(1904, 1001, &w, &h);  // 4K on a 1080p desktop
    CHECK(w == 1779 && h == 1001);
    platform::FitSize(5000, 5000, &w, &h);  // fits already
    CHECK(w == 1779 && h == 1001);
}

TEST(GameCameraDataStreamsTables) {
    script::CGameCameraData data;
    // { nCameraStrategicPos, x, y, z, x, y, z } through pairs(): key 1 is the table id.
    const float strategic[] = {2, 0, 201, -168, 0, 157, -183};
    for (int i = 0; i < 7; ++i) data.SetGameCameraData(i + 1, strategic[i]);
    const float lookAt[] = {0, 0, 0, 21};
    for (int i = 0; i < 4; ++i) data.SetGameCameraData(i + 1, lookAt[i]);
    CHECK_EQ(data.RetTable(script::CGameCameraData::kStrategicPos).size(), size_t{2});
    const script::SCameraVec3* second = data.RetEntry(script::CGameCameraData::kStrategicPos, 1);
    CHECK(second && Near(second->y, 157) && Near(second->z, -183));
    CHECK(data.RetEntry(script::CGameCameraData::kLookAt, 0) != nullptr);
    CHECK(data.RetEntry(script::CGameCameraData::kLookAt, 1) == nullptr);
    // Seven floats per front-end entry.
    const float frontEnd[] = {4, 1, 2, 3, 4, 5, 6, 0.005f};
    for (int i = 0; i < 8; ++i) data.SetFrontEndCameraData(i + 1, frontEnd[i]);
    CHECK_EQ(data.RetFrontEndTable(script::CGameCameraData::kFrontEndMatchSelect).size(), size_t{1});
}

TEST(FrontEndLevelChoice) {
    CHECK_EQ(app::CFrontEndHost::LevelFromFile("Q0_Paradise_4Player.txt"), std::string("Q0_Paradise_4Player"));
    CHECK_EQ(app::CFrontEndHost::LevelFromFile("Levels/Q3_Lava_2Player.json"), std::string("Q3_Lava_2Player"));
    ui::SFrontEndState s;
    s.playerSlots[1] = 0;
    s.playerSlots[2] = 4;
    CHECK_EQ(app::CFrontEndHost::LevelForSetup(s), std::string("Q1_Forest_3Player"));
    s.levelName = "Q2_Jungle_3Player";
    CHECK_EQ(app::CFrontEndHost::LevelForSetup(s), std::string("Q2_Jungle_3Player"));
}

TEST(LevelIndexFollowsLevelTable) {
    CHECK_EQ(script::RetLevelIndex("Q2_Jungle_2Player"), 0);
    CHECK_EQ(script::RetLevelIndex("Levels/q1_forest_2player.txt"), 3);
    CHECK_EQ(script::RetLevelIndex("Q0_Paradise_4Player"), 11);
    CHECK_EQ(script::RetLevelIndex("nope"), -1);
}

TEST(HostsThroughLua) {
    StringFiles files;
    std::vector<std::string> log;
    XBJam::CLuaManager manager({&files, nullptr, nullptr, [&log](std::string_view l) { log.emplace_back(l); }});
    game::CAIData aiData;
    script::CAIDataHost aiHost(aiData);
    script::CWordListHost wordListHost;
    script::CGameCameraData cameras;
    script::CGameCameraDataHost cameraHost(cameras);
    script::EngineHosts hosts;
    hosts.aiData = &aiHost;
    hosts.wordList = &wordListHost;
    hosts.gameCameraData = &cameraHost;
    script::RegisterEngineBindings(manager, hosts);
    game::CWordList::ResetLetterScores();
    lua_State* L = manager.RetMasterState();
    const char* chunk =
        "WordList.SetScoreForLetter('Q', 10)\n"
        "local t = {3, 'TheGood'} for i = 3, 26 do t[i] = 1 end\n"
        "for k, v in pairs(t) do AIData.SetArtificialPlayerData(k, v) end\n"
        "for k, v in pairs({1, 0, 400, -360}) do GameCameraData.SetGameCameraData(k, v) end\n"
        "AIData.SkipFFF()\n";
    CHECK_EQ(luaL_loadstring(L, chunk), 0);
    CHECK_EQ(lua_pcall(L, 0, 0, 0), 0);
    CHECK_EQ(game::CWordList::RetScoreForLetter('q'), 10);
    // Entry 0 is the default record; the last field (key 26) commits the new one.
    CHECK_EQ(aiData.RetNumArtificialPlayers(), 2);
    CHECK_EQ(aiData.RetArtificialPlayerData(1).sName, std::string("TheGood"));
    CHECK(aiHost.RetFlags().skipFFF);
    CHECK_EQ(cameras.RetTable(script::CGameCameraData::kEstablishingPos).size(), size_t{1});
    game::CWordList::ResetLetterScores();
}

TEST(GameHostDrivesTheMap) {
    game::SLevelData level;
    level.iNumPlayers = 2;
    level.aTerritories = {{"A", 0, 2, {{"B", true}}}, {"B", 1, 2, {{"A", true}}}};
    game::CGame g;
    g.Create(level);
    game::CRandom random(1);
    std::vector<std::string> cues;
    script::CGameHost::SServices services;
    services.game = [&g] { return &g; };
    services.random = &random;
    services.playSound = [&cues](std::string_view cue) { cues.emplace_back(cue); };
    std::vector<int> shown;
    services.territoryAdded = [&shown](int territory) { shown.push_back(territory); };
    script::CGameHost host(services, {});
    CHECK(host.AddTerritory());
    CHECK(host.AddTerritory());
    CHECK(!host.AddTerritory());  // none left
    CHECK_EQ(cues.size(), size_t{2});
    CHECK(shown == std::vector<int>({0, 1}) || shown == std::vector<int>({1, 0}));
    int added = 0;
    while (host.AddLittlePerson(0.0f)) ++added;
    CHECK_EQ(added, 4);
    CHECK_EQ(g.RetMap().RetNumTroops(0), 2);
    host.SetNextAnagram("stragint", "rating", "string", "grit");
    CHECK_EQ(host.RetNextAnagramWords().size(), size_t{3});
}

// 0x821dc4b8: "You AND Ann", but only commas between more than two.
TEST(AnagramSolversAreNamed) {
    script::CQuarrelHost host(script::LogSink{});
    std::string text;
    host.SetDynamicTextSink([&](int, std::string_view t) { text = t; });
    host.RetState().anagramAnd = "und";
    host.RetState().anagramSolvers = {"You", "Ann"};
    host.SetAnagramSolverNames();
    CHECK_EQ(text, std::string("You UND Ann"));
    host.RetState().anagramSolvers = {"You", "Ann", "Bob"};
    host.SetAnagramSolverNames();
    CHECK_EQ(text, std::string("You, Ann, Bob"));
}

TEST(QuarrelHostFlags) {
    script::CQuarrelHost host(script::LogSink{});
    game::SQuarrelResult result;
    result.bBattleOfGiants = true;
    result.bCheekyWin = true;
    host.SetFromResult(result);
    CHECK(host.RetBattleOfGiants());
    CHECK(host.GetCheekyWin());
    CHECK(!host.RetDavidVsGoliath());
    host.RetState().rackStateFlag = true;
    CHECK(host.RetSetRackState(3));
    CHECK_EQ(host.RetState().rackState, 3);
}

TEST(QuarrelHostCeremonyCalls) {
    script::CQuarrelHost host(script::LogSink{});
    std::vector<std::string> sounds, texts;
    int zooms = 0;
    host.SetPlaySound([&](std::string_view cue) { sounds.emplace_back(cue); });
    host.SetStartZoom([&] { ++zooms; });
    host.SetDynamicTextSink([&](int token, std::string_view text) {
        CHECK_EQ(token, 1);
        texts.emplace_back(text);
    });
    // The streak sound starts at three wins and stops rising at seven.
    for (int wins : {2, 3, 6, 7, 11}) {
        host.RetState().numSquadWins = wins;
        host.SetNumSquadWins();
    }
    CHECK(sounds == std::vector<std::string>({"Rampage_01", "Rampage_04", "Rampage_05", "Rampage_05"}));
    CHECK(texts == std::vector<std::string>({"2", "3", "6", "7", "11"}));
    host.RetState().nonQuarrelWordPoints = 14;
    CHECK_EQ(host.GetNonQuarrelWordPoints(), 14);
    CHECK_EQ(texts.back(), std::string("14"));
    host.RetState().nonQuarrelAnagram = true;
    CHECK(host.GetNonQuarrelAnagram());
    host.RetState().numOffensivePlayers = 3;
    CHECK_EQ(host.RetNumOffensivePlayers(), 3);
    CHECK_EQ(host.GetPixelPanelGreyID(), 48);
    host.StartZoomToFormation();
    CHECK_EQ(zooms, 1);
    int pauses = 0;
    host.SetPauseCamera([&] { ++pauses; });
    host.PauseCamera();
    CHECK_EQ(pauses, 1);
}

TEST(ChallengeLevelDataHostDecodesLevels) {
    script::CChallengeLevelDataHost host;
    auto num = [](double v) { return script::ScriptValue{false, v, {}}; };
    auto str = [](const char* t) { return script::ScriptValue{true, 0.0, t}; };
    // Invented level: showdown 2, thresholds 1/2/3, no opponent overrides.
    int k = 1;
    for (double v : {1.0, 2.0, 5.0, 4.0, 3.0}) host.SetChallengeLevelData(k++, num(v));
    for (int p = 0; p < 3; ++p)
        for (double v : {9.0, -1.0, -1.0, -1.0}) host.SetChallengeLevelData(k++, num(v));
    host.SetChallengeLevelData(k++, str("ring.txt"));
    host.SetChallengeLevelData(k++, str("A"));
    host.SetChallengeLevelData(k++, num(1));
    host.SetChallengeLevelData(k++, num(4));
    host.SetChallengeLevelData(k, num(game::kEndOfLevelData));
    host.SetChallengeMinWordScore(12);
    const game::CChallengeData& data = host.RetData();
    CHECK_EQ(data.RetNumLevels(), 1);
    CHECK_EQ(data.RetChallengeMinWordScore(), 12);
    CHECK_EQ(data.RetTreshhold(game::EChallengeType::Showdown, 2, 2), 3);
    int owner = -1, troops = -1;
    CHECK(data.RetTerritoryDetails(game::EChallengeType::Showdown, 2, "ring.txt", "A", owner, troops));
    CHECK_EQ(owner, 1);
    CHECK_EQ(troops, 4);
    CHECK(host.RetRecords().size() > 18);
}

TEST(GameHostChallengeAndTutorial) {
    game::SLevelData level;
    level.iNumPlayers = 2;
    level.aTerritories = {{"A", 0, 2, {{"B", true}}}, {"B", 1, 2, {{"A", true}}}};
    game::CChallengeData data;
    game::CGame g;
    std::vector<std::pair<int, std::string>> dynamicText;
    script::CGameHost::SServices services;
    bool live = false;
    services.game = [&] { return live ? &g : nullptr; };
    services.setDynamicTextKey = [&](int token, std::string_view key) { dynamicText.emplace_back(token, key); };
    script::CGameHost host(services, {});
    // No game: the front-end level id decides.
    host.SetChallengeLevelId(4);
    CHECK_EQ(host.RetChallengeType(), 1);
    host.RetChallengeName();
    CHECK(dynamicText.size() == 1 && dynamicText[0].first == 1 &&
          dynamicText[0].second == "Challenges_Fightback_02");
    CHECK(!host.RetIsChallengeMode());
    CHECK(!host.RetTutorialSuspended());
    CHECK_EQ(host.RetMedalType(), 3);

    g.SetChallenge(game::EChallengeType::Challenge, 10, &data);
    g.Create(level);
    g.SetPlayerOrder({0, 1});
    live = true;
    CHECK(host.RetIsChallengeMode());
    CHECK_EQ(host.RetChallengeType(), 3);
    host.RetChallengeName();
    CHECK(dynamicText.back().second == "Challenge_Prisoners_02");
    // Tutorial.lua: SuspendAt -> wait for RetTutorialSuspended -> TutorialProceed.
    host.SuspendAt("WhoGoesFirst", true);
    host.SetNextAnagram("stragint", "rag", "gas", "ring");
    host.SetNextAIMove(1, 0);
    CHECK_EQ(g.RetTutorialRack(), std::string("stragint"));
    CHECK(g.RetTutorialWord(2) == "ring");
    CHECK_EQ(g.RetNextAIMoveFrom(), 1);
    g.StartGame();
    CHECK_EQ(host.RetState(), std::string("StartGame"));
    struct SIdle : game::IGameController {
        game::SPlayerMove ChooseMove(game::CGame&, int) override { return {}; }
        game::SQuarrelResult PlayQuarrel(game::CGame&, int, int) override { return {}; }
    } controller;
    for (int i = 0; i < 4 && !host.RetTutorialSuspended(); ++i) g.Update(controller);
    CHECK(host.RetTutorialSuspended());
    CHECK_EQ(host.RetState(), std::string("TutorialSuspend"));
    host.TutorialProceed();
    g.Update(controller);
    CHECK_EQ(host.RetState(), std::string("WhoGoesFirst"));
}

TEST(QuarrelHostTutorialSuspend) {
    script::CQuarrelHost host(script::LogSink{});
    CHECK(host.RetIsNotTutorial());
    host.SetTutorial(true);
    CHECK(!host.RetIsNotTutorial());
    host.SuspendAt("Selecting");
    CHECK(!host.EnterQuarrelState("Intro"));
    CHECK(!host.RetTutorialSuspended());
    CHECK(host.EnterQuarrelState("Selecting"));
    CHECK(host.RetTutorialSuspended());
    CHECK(host.RetIsQuarrelSuspended());
    host.TutorialProceed();
    CHECK(!host.RetTutorialSuspended());
    host.ResumeQuarrel();
    CHECK(!host.EnterQuarrelState("Selecting"));  // one request, one stop
    host.TutorialBackupRequired(true, false, true, false);
    CHECK(host.RetBackupRequired()[2]);
}

TEST(LevelObjectMatrixSwapsYZ) {
    engine::data::LevelObject o;
    o.position = {10, 20, 30};
    const XBJam::Mat4 m = app::CLevelView::ObjectMatrix(o);
    // Max (X, Y, Z) -> game (X, Z, Y).
    const XBJam::Vec4 origin = m * XBJam::Vec4{0, 0, 0, 1};
    CHECK(Near(origin.x, 10) && Near(origin.y, 30) && Near(origin.z, 20));
    // glTF vertices have z negated; the matrix undoes it.
    const XBJam::Vec4 v = m * XBJam::Vec4{0, 0, -1, 1};
    CHECK(Near(v.z, 21));
    // Rot Z (Max, up axis) turns about the game's Y axis: x stays in the XZ plane.
    o.position = {0, 0, 0};
    o.rotation = {0, 0, 90};
    const XBJam::Vec4 r = app::CLevelView::ObjectMatrix(o) * XBJam::Vec4{1, 0, 0, 0};
    CHECK(Near(r.y, 0) && Near(std::fabs(r.z), 1));
}

TEST(DynamicTextFillsPlaceholdersInTheOrderItWasQueued) {
    engine::data::StringTable table;
    table.set("One", "%s");
    table.set("Two", "%s of %s");
    game::CRandom random;
    script::CGameTextHost host(&table, random);
    host.SetDynamicText(0, "first");
    CHECK_EQ(host.RetText("One"), std::string("first"));
    host.SetDynamicText(1, "3");
    CHECK_EQ(host.RetText("Two"), std::string("3 of %s"));
    host.SetDynamicText(1, "stale");
    host.ClearDynamicText();
    CHECK_EQ(host.RetText("One"), std::string("%s"));
    CHECK_EQ(host.RetText("Missing"), std::string("Missing#"));
}

// The spoils meter of a player's badge: 20 spoils a second, and at 50 a backup troop.
TEST(SpoilsMeterEarnsBackup) {
    app::match::CSpoilsMeter meter;
    meter.SetTotal(30);
    CHECK(meter.RetMoving());
    CHECK(!meter.Update(1.0f));
    CHECK(Near(meter.RetSpoils(), 20.0f));
    CHECK(!meter.Update(0.6f));
    CHECK(Near(meter.RetSpoils(), 30.0f));  // it stops at its mark
    CHECK(!meter.RetMoving());

    meter.SetTotal(110);
    int earned = 0;
    for (int i = 0; i < 600; ++i) earned += meter.Update(1.0f / 60.0f);
    CHECK_EQ(earned, 2);
    CHECK_EQ(meter.RetPowerups(), 2);
    CHECK(Near(meter.RetSpoils(), 10.0f));

    meter.UsePowerup(1);
    meter.SetTotal(60);
    CHECK_EQ(meter.RetPowerups(), 1);
    CHECK(!meter.RetMoving());
    meter.Update(0.05f);
    CHECK(meter.RetNumberScale() > 0.3f);
    CHECK(meter.RetIconScale() != 1.0f);
    for (int i = 0; i < 240; ++i) meter.Update(1.0f / 60.0f);
    CHECK(Near(meter.RetNumberScale(), 0.3f));
    CHECK(Near(meter.RetIconScale(), 1.0f));
}

TEST(SpoilsMeterBurst) {
    app::match::CSpoilsMeter meter;
    meter.SetTotal(50);
    bool earned = false;
    for (int i = 0; i < 200 && !earned; ++i) earned = meter.Update(1.0f / 60.0f);
    CHECK(earned);
    CHECK(meter.RetGroupScale() > 1.9f);
    meter.Update(0.3f);
    CHECK(Near(meter.RetBurstScale(), 1.8f));
    CHECK(Near(meter.RetBurstAlpha(), 1.0f));
    CHECK(Near(meter.RetGroupScale(), 1.0f));
    meter.Update(0.5f);
    CHECK(Near(meter.RetBurstAlpha(), 0.0f));
}

// docs/DIFFERENCES.md, no-logos: unless asked for, start-up goes straight to the main menu.
TEST(NoOpeningLogos) { CHECK(!app::SStartupOptions{}.intro); }

// ---- the player's name ----

TEST(PlayerNameCharacters) {
    // Whatever a name may hold, the fonts have.
    for (char32_t c = 0; c < 0x3000; ++c) {
        const char32_t shown = XBJam::PlayerNameChar(c);
        if (shown) CHECK(XBJam::kGameTextGlyphs.find(shown) != std::u32string_view::npos);
    }
    CHECK_EQ(XBJam::CleanPlayerName("  Mary   Ann "), std::string("Mary Ann"));
    CHECK_EQ(XBJam::CleanPlayerName("Zo\xC3\xAB"), std::string("Zo\xC3\xAB"));
    CHECK_EQ(XBJam::CleanPlayerName("Pe\xC3\xB1" "a O\xE2\x80\x99" "Neil"), std::string("Pena O'Neil"));
    CHECK_EQ(XBJam::CleanPlayerName("\xE6\x97\xA5\xF0\x9F\x98\x80%s<b>\xFF\n"), std::string("sb"));
    CHECK_EQ(XBJam::CleanPlayerName("12345678901234567890"), std::string("123456789012345"));
    CHECK(XBJam::CleanPlayerName(" ").empty());
}

TEST(PlayerNameIsSaved) {
    namespace fs = std::filesystem;
    const fs::path folder = fs::temp_directory_path() / "squabble_app_test_name";
    fs::remove_all(folder);
    app::CPlayerProfile::Install(folder);
    CHECK_EQ(app::CPlayerProfile::RetPlayerName(0), std::string("Player 1"));
    ui::SFrontEndState state;
    app::CPlayerProfile::Apply(state);
    CHECK(state.playerName.empty());
    state.playerName = "Zo\xC3\xAB";
    app::CPlayerProfile::Collect(state);
    CHECK_EQ(app::CPlayerProfile::RetPlayerName(0), std::string("Zo\xC3\xAB"));
    // The launcher reads and writes the same file.
    const XBJam::CTitleStorage launcher(folder);
    CHECK_EQ(XBJam::LoadPlayerName(launcher), std::string("Zo\xC3\xAB"));
    CHECK(XBJam::SavePlayerName(launcher, "Ann"));
    app::CPlayerProfile::Install(folder);
    CHECK_EQ(app::CPlayerProfile::RetPlayerName(0), std::string("Ann"));
    CHECK(XBJam::SavePlayerName(launcher, ""));
    app::CPlayerProfile::Install(folder);
    CHECK_EQ(app::CPlayerProfile::RetPlayerName(0), std::string("Player 1"));
    fs::remove_all(folder);
    app::CGameGlobals::Uninstall();
}
