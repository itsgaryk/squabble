// Tests for the XBJam Lua host (threads, waits, require, print, Script objects)
// and the engine bindings, using inline Lua written for the tests.
#include "ScriptTestSupport.h"

#include "script/CLuaManager.h"
#include "script/EngineBindings.h"
#include "script/hosts/LoggingHosts.h"
#include "script/hosts/PlayPalTips.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using XBJam::CLuaManager;

class MemoryFileSystem final : public script::IScriptFileSystem {
public:
    std::map<std::string, std::string> files;
    int reads = 0;
    std::optional<std::string> ReadFile(std::string_view path) override {
        ++reads;
        auto it = files.find(std::string(path));
        if (it == files.end()) return std::nullopt;
        return it->second;
    }
};

class RecordingRenderer final : public script::IScriptRenderer {
public:
    struct Node {
        std::string texture;
        std::string text;
        int font = -1;
        float x = 0, y = 0, sx = 1, sy = 1, rotation = 0, alpha = 1;
        int anchor = 0, depth = 0;
        bool alive = true;
    };
    std::vector<Node> nodes;
    std::vector<std::string> fonts;

    int CreateBitmapFont(std::string_view texture, float) override {
        fonts.emplace_back(texture);
        return 100 + static_cast<int>(fonts.size()) - 1;
    }
    NodeId CreateSprite(std::string_view texture) override {
        nodes.push_back(Node{std::string(texture)});
        return static_cast<NodeId>(nodes.size()) - 1;
    }
    NodeId CreateText(int font, std::string_view text) override {
        Node node;
        node.text = std::string(text);
        node.font = font;
        nodes.push_back(node);
        return static_cast<NodeId>(nodes.size()) - 1;
    }
    void DestroyNode(NodeId node) override { nodes[node].alive = false; }
    void SetSpriteTexture(NodeId node, std::string_view texture, int) override { nodes[node].texture = texture; }
    void SetText(NodeId node, std::string_view text) override { nodes[node].text = text; }
    void SetPosition(NodeId node, float x, float y) override { nodes[node].x = x, nodes[node].y = y; }
    void SetScale(NodeId node, float x, float y) override { nodes[node].sx = x, nodes[node].sy = y; }
    void SetRotation(NodeId node, float r) override { nodes[node].rotation = r; }
    void SetColour(NodeId node, float, float, float, float a) override { nodes[node].alpha = a; }
    void SetAnchor(NodeId node, int anchor) override { nodes[node].anchor = anchor; }
    void SetDepth(NodeId node, int depth) override { nodes[node].depth = depth; }
};

class RecordingAudio final : public script::IScriptAudio {
public:
    std::vector<std::string> cues;
    void PlayCue(std::string_view cue) override { cues.emplace_back(cue); }
};

struct Fixture {
    MemoryFileSystem files;
    RecordingRenderer renderer;
    RecordingAudio audio;
    std::vector<std::string> log;
    std::unique_ptr<CLuaManager> manager;

    Fixture() {
        CLuaManager::Services services;
        services.files = &files;
        services.renderer = &renderer;
        services.audio = &audio;
        services.log = [this](std::string_view line) { log.emplace_back(line); };
        manager = std::make_unique<CLuaManager>(services);
    }

    // Loads a chunk through require so it runs exactly like a game script.
    void Run(const std::string& source) {
        const std::string name = "test" + std::to_string(files.files.size()) + ".lua";
        files.files[name] = source;
        manager->RunScript(name);
    }

    double Global(const char* name) {
        lua_State* L = manager->RetMasterState();
        lua_getglobal(L, name);
        const double value = lua_tonumber(L, -1);
        lua_pop(L, 1);
        return value;
    }

    std::string GlobalString(const char* name) {
        lua_State* L = manager->RetMasterState();
        lua_getglobal(L, name);
        const char* value = lua_tostring(L, -1);
        std::string result = value ? value : "";
        lua_pop(L, 1);
        return result;
    }

    bool Logged(std::string_view text) const {
        for (const std::string& line : log) {
            if (line.find(text) != std::string::npos) return true;
        }
        return false;
    }
};

TEST(OnlyTheFourLibrariesTheGameOpenedAreAvailable) {
    Fixture f;
    f.Run(
        "hasString = string ~= nil and 1 or 0\n"
        "hasMath = math ~= nil and 1 or 0\n"
        "hasTable = table ~= nil and 1 or 0\n"
        "hasCoroutine = coroutine ~= nil and 1 or 0\n"
        "hasIo = io ~= nil and 1 or 0\n"
        "hasOs = os ~= nil and 1 or 0\n"
        "hasPackage = package ~= nil and 1 or 0\n");
    CHECK_EQ(f.Global("hasString"), 1.0);
    CHECK_EQ(f.Global("hasMath"), 1.0);
    CHECK_EQ(f.Global("hasTable"), 1.0);
    CHECK_EQ(f.Global("hasCoroutine"), 1.0);
    CHECK_EQ(f.Global("hasIo"), 0.0);
    CHECK_EQ(f.Global("hasOs"), 0.0);
    CHECK_EQ(f.Global("hasPackage"), 0.0);
}

TEST(PrintGoesToTheLogAndRetMemUsedCountsLuaMemory) {
    Fixture f;
    f.Run("print('hello', 42, true)\nmem = RetMemUsed()");
    CHECK(f.Logged("hello\t42\ttrue"));
    CHECK(f.Global("mem") > 1000.0);
    CHECK_EQ(static_cast<double>(f.manager->RetMemUsed()) > 0.0, true);
}

TEST(RequireRunsAFileOnceCaseInsensitivelyAndReportsMissingFiles) {
    Fixture f;
    f.files.files["Scripts/counter.lua"] = "counter = (counter or 0) + 1";
    f.Run("require('Scripts/counter.lua')\nrequire('Scripts/counter.lua')\nrequire('SCRIPTS/COUNTER.LUA')");
    CHECK_EQ(f.Global("counter"), 1.0);
    f.Run("require('Scripts/missing.lua')");
    CHECK(f.Logged("Failed to find script file 'Scripts/missing.lua'"));
    f.Run("require()");
    CHECK(f.Logged("require usage: require [filename]"));
}

TEST(ScriptErrorsAreLoggedNotThrown) {
    Fixture f;
    f.Run("this is not lua");
    CHECK(!f.log.empty());
    f.Run("function Broken() error('boom') end");
    f.manager->StartThread("Broken");
    CHECK(f.Logged("boom"));
    f.manager->Update(0.016f);
    CHECK_EQ(f.manager->RetNumThreads(), size_t{0});
}

TEST(StartThreadRunsToTheFirstWaitSecondsAndResumesAfterTheTime) {
    Fixture f;
    f.Run(
        "steps = 0\n"
        "function Worker()\n"
        "  steps = 1\n"
        "  Script.WaitSeconds(0.5)\n"
        "  steps = 2\n"
        "  Script.WaitSeconds(1)\n"
        "  steps = 3\n"
        "end\n");
    const int id = f.manager->StartThread("Worker");
    CHECK_EQ(f.Global("steps"), 1.0);  // ran synchronously up to the first wait
    CHECK(f.manager->RetIsThreadRunning(id));

    f.manager->Update(0.25f);
    CHECK_EQ(f.Global("steps"), 1.0);
    f.manager->Update(0.25f);  // 0.5 s elapsed
    CHECK_EQ(f.Global("steps"), 2.0);
    for (int i = 0; i < 3; ++i) f.manager->Update(0.25f);
    CHECK_EQ(f.Global("steps"), 2.0);
    f.manager->Update(0.25f);  // 1.0 s elapsed in the second wait
    CHECK_EQ(f.Global("steps"), 3.0);
    CHECK(!f.manager->RetIsThreadRunning(id));
}

TEST(ThreadsStartedFromLuaGetTheirUserDataAndCanBeWaitedOn) {
    Fixture f;
    f.Run(
        "results = ''\n"
        "function Child()\n"
        "  local d = Script.RetUserData()\n"
        "  Script.WaitSeconds(d / 10)\n"
        "  results = results .. d\n"
        "end\n"
        "function Parent()\n"
        "  local t = {}\n"
        "  for i = 1, 3 do t[i] = StartThread('Child', 4 - i) end\n"
        "  repeat\n"
        "    running = false\n"
        "    for i = 1, 3 do if RetIsThreadRunning(t[i]) then running = true end end\n"
        "    Script.WaitSeconds(0.01)\n"
        "  until running == false\n"
        "  results = results .. '!'\n"
        "end\n");
    f.manager->StartThread("Parent");
    for (int i = 0; i < 100 && f.manager->RetNumThreads() > 0; ++i) f.manager->Update(0.05f);
    CHECK_EQ(f.GlobalString("results"), std::string("123!"));
    CHECK_EQ(f.manager->RetNumThreads(), size_t{0});
}

TEST(ScriptSetUserDataAndEngineArgumentsIn1616FixedPoint) {
    Fixture f;
    f.Run(
        "function ArgReader()\n"
        "  a = Script.RetArgumentInteger(0)\n"
        "  b = Script.RetArgumentFloat(1)\n"
        "  Script.SetUserData(77)\n"
        "  u = Script.RetUserData()\n"
        "end\n");
    const int arguments[] = {5, 0x18000};  // 1.5 in 16.16
    f.manager->StartThread("ArgReader", 0, arguments);
    CHECK_EQ(f.Global("a"), 5.0);
    CHECK_EQ(f.Global("b"), 1.5);
    CHECK_EQ(f.Global("u"), 77.0);
}

TEST(WaitSecondsFromTheMasterStateIsRefusedUsageErrorsAreLogged) {
    Fixture f;
    f.Run("Script.WaitSeconds(1)");
    CHECK(f.Logged("Can't use main Lua state as a thread"));
    f.Run("Script.WaitSeconds('x', 2)");
    CHECK(f.Logged("WaitSeconds usage: WaitSeconds [seconds]"));
    f.Run("StartThread(1, 2, 3)");
    CHECK(f.Logged("startthread usage"));
}

TEST(ScriptObjectsAreCreatedTweenedAndDestroyedPerThread) {
    Fixture f;
    f.Run(
        "function Sprites()\n"
        "  local font = CreateFont('Textures/Font', 16)\n"
        "  s = Script.CreateSprite(10, 20, 'Textures/Box')\n"
        "  t = Script.CreateText(1, 2, font, 'Hi')\n"
        "  Script.SetAnchor(t, 4)\n"
        "  Script.SetDepth(s, 89)\n"
        "  Script.SetScale(s, 2, 3)\n"
        "  Script.SetRotation(s, 180)\n"
        "  Script.SetData(t, 'Bye')\n"
        "  Script.MovePosition(s, 110, 220, 1.0)\n"
        "  Script.MoveOpacity(s, 0, 0.5)\n"
        "  Script.PlaySound('Audio/UI.xsb', 'Game_Preview')\n"
        "  Script.WaitSeconds(2)\n"
        "  Script.Destroy(s)\n"
        "  Script.WaitSeconds(1)\n"
        "end\n");
    f.manager->StartThread("Sprites");
    auto& nodes = f.renderer.nodes;
    CHECK_EQ(nodes.size(), size_t{2});
    CHECK_EQ(nodes[0].texture, std::string("Textures/Box"));
    CHECK_EQ(nodes[1].text, std::string("Bye"));
    CHECK_EQ(nodes[1].font, 100);
    CHECK_EQ(nodes[1].anchor, 4);
    CHECK_EQ(nodes[0].depth, 89);
    CHECK_NEAR(nodes[0].sx, 2.0, 1e-6);
    CHECK_NEAR(nodes[0].rotation, 3.14159265, 1e-5);
    CHECK_EQ(f.audio.cues, std::vector<std::string>{"Game_Preview"});

    f.manager->Update(0.25f);
    CHECK_NEAR(nodes[0].x, 35.0, 1e-4);
    CHECK_NEAR(nodes[0].y, 70.0, 1e-4);
    CHECK_NEAR(nodes[0].alpha, 0.5, 1e-5);
    f.manager->Update(0.25f);
    f.manager->Update(0.25f);
    f.manager->Update(0.25f);
    CHECK_NEAR(nodes[0].x, 110.0, 1e-4);
    CHECK_NEAR(nodes[0].alpha, 0.0, 1e-5);
    f.manager->Update(0.5f);
    f.manager->Update(0.5f);  // 2 s: Destroy(s)
    CHECK(!nodes[0].alive);
    CHECK(nodes[1].alive);
    f.manager->Update(1.0f);  // thread ends, its remaining objects go with it
    CHECK(!nodes[1].alive);
}

// A host that answers a few calls, to check arguments and results cross the
// Lua boundary.
class TestGameHost final : public script::LoggingGameHost {
public:
    using LoggingGameHost::LoggingGameHost;
    int RetCurrentPlayerID() override { return 3; }
    bool RetIsPlayerLocal() override { return true; }
    std::string RetState() override { return "STATE_TURN"; }
    void StartAvatarAction(int player, int action) override { lastAvatarAction = {player, action}; }
    void SetNextAnagram(std::string_view letters, std::string_view, std::string_view, std::string_view w3) override {
        anagram = std::string(letters) + "/" + std::string(w3);
    }
    void PlayPalWaitTips(const std::vector<std::string>& keys) override { tips = keys; }
    void SetFinalPlacing(int placing) override { finalPlacing = placing; }
    std::pair<int, int> lastAvatarAction{-1, -1};
    std::string anagram;
    std::vector<std::string> tips;
    int finalPlacing = -1;
};

class TestAIDataHost final : public script::LoggingAIDataHost {
public:
    using LoggingAIDataHost::LoggingAIDataHost;
    void SetArtificialPlayerData(double key, const script::ScriptValue& value) override { pairs.emplace_back(key, value.number); }
    std::vector<std::pair<double, double>> pairs;
};

class TestChallengeHost final : public script::LoggingChallengeLevelDataHost {
public:
    using LoggingChallengeLevelDataHost::LoggingChallengeLevelDataHost;
    void SetChallengeLevelData(double key, const script::ScriptValue& value) override { values.push_back(value); keys.push_back(key); }
    std::vector<script::ScriptValue> values;
    std::vector<double> keys;
};

TEST(EngineBindingsForwardToTheHostInterfaces) {
    Fixture f;
    std::vector<std::string> calls;
    script::LoggingHosts stubs([&calls](std::string_view line) { calls.emplace_back(line); });
    TestGameHost game([&calls](std::string_view line) { calls.emplace_back(line); });
    TestAIDataHost aiData(nullptr);
    TestChallengeHost challenge(nullptr);
    script::EngineHosts hosts = stubs.Hosts();
    hosts.game = &game;
    hosts.aiData = &aiData;
    hosts.challengeLevelData = &challenge;
    script::RegisterEngineBindings(*f.manager, hosts);

    f.Run(
        "id = Game.RetCurrentPlayerID()\n"
        "localPlayer = Game.RetIsPlayerLocal()\n"
        "state = Game.RetState()\n"
        "Game.StartAvatarAction(2, 5)\n"
        "Game.SetNextAnagram('stragint', 'rag', 'gas', 'ring')\n"
        "Game.PlayPalWaitTips('TIP_A', 'TIP_B')\n"
        "Game.SetFinalPlacing(2.9)\n"
        "Game.AddTerritory()\n"
        "Game.SetCameraState(24)\n"
        "Quarrel.SetOpponentName(3, 1)\n"
        "loser = Quarrel.RetIsLoserLocal()\n"
        "nothing = Button.Move(1)\n"
        "WordList.SetScoreForLetterGerman('a', 1)\n"
        "WordList.SetScoreForLetter('q', 10)\n"
        "for k, v in pairs({3, 1, 12}) do AIData.SetArtificialPlayerData(k, v) end\n"
        "ChallengeLevelData.SetChallengeLevelData(5, 'Level name')\n"
        "ChallengeLevelData.SetChallengeLevelData(6, 250)\n");
    CHECK(f.log.empty() || !f.Logged("attempt"));
    CHECK_EQ(f.Global("id"), 3.0);
    CHECK_EQ(f.GlobalString("state"), std::string("STATE_TURN"));
    CHECK(game.lastAvatarAction == std::make_pair(2, 5));
    CHECK_EQ(game.anagram, std::string("stragint/ring"));
    CHECK_EQ(game.tips, (std::vector<std::string>{"TIP_A", "TIP_B"}));
    CHECK_EQ(game.finalPlacing, 2);  // truncated like fctiwz
    CHECK_EQ(aiData.pairs.size(), size_t{3});
    CHECK(aiData.pairs[2] == std::make_pair(3.0, 12.0));
    CHECK_EQ(challenge.values.size(), size_t{2});
    CHECK(challenge.values[0].isString);
    CHECK_EQ(challenge.values[0].text, std::string("Level name"));
    CHECK(!challenge.values[1].isString);
    CHECK_EQ(challenge.values[1].number, 250.0);

    auto called = [&calls](std::string_view text) {
        for (const std::string& c : calls) {
            if (c == text) return true;
        }
        return false;
    };
    CHECK(called("Game.AddTerritory()"));
    CHECK(called("Game.SetCameraState(24)"));
    CHECK(called("Quarrel.SetOpponentName(3, 1)"));
    CHECK(called("Quarrel.RetIsWinnerLocal()"));  // RetIsLoserLocal is the same function
    CHECK(called("WordList.SetScoreForLetter(\"q\", 10)"));
    CHECK(!called("WordList.SetScoreForLetterGerman(\"a\", 1)"));
}

TEST(GameTextCreateTextUsesTheLocalisedText) {
    Fixture f;
    class TextHost final : public script::LoggingGameTextHost {
    public:
        using LoggingGameTextHost::LoggingGameTextHost;
        std::string RetText(std::string_view key) override { return "<" + std::string(key) + ">"; }
        int RetRandInt(int max) override { return max; }
    } text(nullptr);
    script::EngineHosts hosts;
    hosts.gameText = &text;
    script::RegisterEngineBindings(*f.manager, hosts);
    f.Run(
        "function Show()\n"
        "  local font = CreateFont('Textures/GenericFont.xbjampack', -16)\n"
        "  h = GameText.CreateText(640, 360, font, 'Script_AnagramSolved')\n"
        "  r = GameText.RetRandInt(7)\n"
        "  Script.WaitSeconds(1)\n"
        "end\n");
    f.manager->StartThread("Show");
    CHECK_EQ(f.Global("h"), 0.0);
    CHECK_EQ(f.Global("r"), 7.0);
    CHECK_EQ(f.renderer.nodes.size(), size_t{1});
    CHECK_EQ(f.renderer.nodes[0].text, std::string("<Script_AnagramSolved>"));
    CHECK_NEAR(f.renderer.nodes[0].x, 640.0, 1e-6);
}

TEST(EveryTableAndFunctionFromTheBinaryInventoryIsRegistered) {
    Fixture f;
    script::LoggingHosts stubs(nullptr);
    script::RegisterEngineBindings(*f.manager, stubs.Hosts());
    struct Expected {
        const char* table;
        int count;
    };
    // Entry counts of the luaL_Reg tables in default.xex.
    const Expected expected[] = {{"Scene", 4}, {"Button", 8}, {"EntityManager", 6}, {"AIData", 10},
                                 {"AmbientEffectManager", 6}, {"AvatarCameraData", 1}, {"ChallengeLevelData", 2},
                                 {"Game", 64}, {"GameCameraData", 2}, {"GameText", 3}, {"Quarrel", 57},
                                 {"WordList", 2}, {"Script", 20}};
    lua_State* L = f.manager->RetMasterState();
    for (const Expected& e : expected) {
        lua_getglobal(L, e.table);
        CHECK(lua_istable(L, -1));
        int count = 0;
        lua_pushnil(L);
        while (lua_next(L, -2)) {
            CHECK(lua_isfunction(L, -1));
            ++count;
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
        if (count != e.count) ::test::Fail(__FILE__, __LINE__, std::string(e.table) + " has " + std::to_string(count));
    }
    for (const char* global : {"print", "require", "StartThread", "SetThreadUserData", "RetIsThreadRunning", "RetMemUsed", "CreateFont"}) {
        lua_getglobal(L, global);
        CHECK(lua_isfunction(L, -1));
        lua_pop(L, 1);
    }
}

// Moves `pal` on with a character that stands idle.
void RunPal(script::CPlayPalTips& pal, float seconds, bool ready = true) {
    const int steps = static_cast<int>(seconds * 60.0f + 0.5f);
    for (int i = 0; i < steps; ++i) pal.Update(1.0f / 60.0f, ready, 30);
}

// 0x821d32f0: a menu line types out, stays 7 s and gives way to waiting lines of 5 s each.
TEST(PlayPalSaysTheMenuLineThenWaitingLines) {
    script::CPlayPalTips pal;
    pal.Appear();
    pal.Talk("LINE");
    RunPal(pal, 1.0f);
    CHECK(pal.RetState().bubble == script::EPlayPalBubble::Shown);
    CHECK_EQ(pal.RetState().scale, 1.05f);
    CHECK_EQ(pal.RetState().text, std::string("LINE"));
    RunPal(pal, 6.5f);
    CHECK_EQ(pal.RetState().text, std::string("LINE"));
    RunPal(pal, 1.3f);
    CHECK_EQ(pal.RetState().text, std::string("PlayPal_Waiting_01"));
    RunPal(pal, 5.5f);
    CHECK_EQ(pal.RetState().text, std::string("PlayPal_Waiting_02"));
    RunPal(pal, 6.0f);
    CHECK_EQ(pal.RetState().text, std::string("LINE"));
    pal.Talk("");
    CHECK(pal.RetState().text.empty());
    RunPal(pal, 0.5f);
    CHECK(pal.RetState().visible);
    CHECK(pal.RetState().bubble == script::EPlayPalBubble::None);
}

// 0x8284b6d0 and 0x8284c88b: no waiting lines where a player chooses, or while the game loads.
TEST(PlayPalKeepsItsLineWhereAPlayerChooses) {
    script::CPlayPalTips pal;
    pal.Appear();
    pal.SetHold(true);
    pal.Talk("LINE");
    RunPal(pal, 20.0f);
    CHECK_EQ(pal.RetState().text, std::string("LINE"));
    pal.SetHold(false);
    RunPal(pal, 1.0f);
    CHECK_EQ(pal.RetState().text, std::string("PlayPal_Waiting_01"));
    pal.Talk("LOADING", false);
    RunPal(pal, 20.0f);
    CHECK_EQ(pal.RetState().text, std::string("LOADING"));
}

// 0x821d32f0: it waits for the character, and one waiting line in five is a silence of 5 s.
TEST(PlayPalWaitsAndIsSometimesSilent) {
    script::CPlayPalTips pal;
    int next = 0;
    pal.SetRandom([&](int max) { return max == 4 ? next : 0; });
    pal.Appear();
    pal.Talk("LINE");
    RunPal(pal, 3.0f, false);
    CHECK(pal.RetState().bubble == script::EPlayPalBubble::None);
    RunPal(pal, 9.0f);
    CHECK(pal.RetState().bubble == script::EPlayPalBubble::None);
    next = 1;
    RunPal(pal, 5.0f);
    CHECK_EQ(pal.RetState().text, std::string("PlayPal_Waiting_01"));
}

// 0x821d2280: a tip is given once, waits for A and then the pal leaves.
TEST(PlayPalGivesATipOnce) {
    script::CPlayPalTips pal;
    std::map<int, bool> profile;
    pal.SetProfile([&](int n) { return profile[n]; }, [&](int n) { profile[n] = true; });
    pal.Once(21);
    CHECK(profile[29]);
    CHECK_EQ(pal.RetState().lines.size(), 2u);
    for (int i = 0; i < 80 && pal.RetState().visible; ++i) {
        pal.Update(0.05f, true, 3);
        if (i % 10 == 9) pal.Confirm();
    }
    CHECK(!pal.RetState().visible);
    CHECK(!pal.RetState().tip);
    pal.Once(21);
    CHECK(!pal.RetState().visible);
    // The tutorial's reminder comes every time; another tip does not wait for it.
    profile[28] = true;
    pal.Once(20, true);
    CHECK(pal.RetState().visible);
    pal.Once(7);
    CHECK(!profile[15]);
    CHECK_EQ(pal.RetState().lines.front(), std::string("TUTORIAL_QUARREL_TIME_01"));
}

// 0x821d1d70 and 0x821d32f0: a tip that the pause menu's lines came over is given again after them,
// a once-only one from the bubble it had reached.
TEST(PlayPalGivesAnInterruptedTipAgain) {
    script::CPlayPalTips pal;
    std::map<int, bool> profile;
    pal.SetProfile([&](int n) { return profile[n]; }, [&](int n) { profile[n] = true; });
    const auto pause = [&] {
        pal.Appear();
        pal.Talk("PAUSED");
        CHECK(pal.RetState().tip);
        RunPal(pal, 1.0f);
        CHECK_EQ(pal.RetState().text, std::string("PAUSED"));
        pal.Confirm();  // answers nothing: the tip is not the one up
        CHECK_EQ(pal.RetState().text, std::string("PAUSED"));
        pal.Disappear();
        RunPal(pal, 1.0f);
    };
    pal.Once(21);
    RunPal(pal, 1.0f);
    pal.Confirm();
    RunPal(pal, 1.0f);
    const std::string second = pal.RetState().text;
    CHECK_EQ(second, pal.RetState().lines[1]);
    pause();
    CHECK(pal.RetState().visible && pal.RetState().tip);
    CHECK_EQ(pal.RetState().text, second);
    pal.Confirm();
    RunPal(pal, 0.5f);
    CHECK(!pal.RetState().tip && !pal.RetState().visible);

    pal.WaitTips({"A", "B"});
    RunPal(pal, 1.0f);
    pal.Confirm();
    RunPal(pal, 1.0f);
    CHECK_EQ(pal.RetState().text, std::string("B"));
    pause();
    CHECK_EQ(pal.RetState().text, std::string("A"));
    pal.Confirm();
    RunPal(pal, 1.0f);
    pal.Confirm();
    RunPal(pal, 0.5f);
    CHECK(!pal.RetState().tip && pal.RetState().visible);  // it stays after waiting tips
}

}  // namespace
