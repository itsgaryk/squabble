// Unit tests for the game-backed Lua hosts and the level transform. No game data.
#include "support/Check.h"

#include <cmath>

#include "app/LevelView.h"
#include "game/WordList.h"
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
    script::CGameHost host(services, {});
    CHECK(host.AddTerritory());   // one of two revealed, more remain
    CHECK(!host.AddTerritory());  // last one
    CHECK(!host.AddTerritory());
    CHECK_EQ(cues.size(), size_t{2});
    int added = 0;
    while (host.AddLittlePerson(0.0f)) ++added;
    CHECK_EQ(added, 4);
    CHECK_EQ(g.RetMap().RetNumTroops(0), 2);
    host.SetNextAnagram("stragint", "rating", "string", "grit");
    CHECK_EQ(host.RetNextAnagramWords().size(), size_t{3});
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
