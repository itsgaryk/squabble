// Boots the game headless on the imported assets ($SQUABBLE_ASSETS) through
// the original start-up and checks what the scripts and loaders produced.
// Skips when no assets are set: no game data is in this repository.
#include "support/Check.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "audio/SoundBank.h"
#include "engine/Globals.h"
#include "game/ChallengeData.h"
#include "game/EngineData.h"
#include "game/Game.h"
#include "input/FrontEndInput.h"
#include "script/EngineLuaManager.h"
#include "ui/FrontEnd.h"
#include "ui/Scene.h"

TEST(HeadlessStartupWithAssets) {
    const char* assets = std::getenv("SQUABBLE_ASSETS");
    if (!assets || !*assets) {
        std::puts("SKIP HeadlessStartupWithAssets: SQUABBLE_ASSETS not set");
        return;
    }
    app::SStartupOptions options;
    options.headless = true;
    options.audioDevice = false;
    app::CGameGlobals::Install(options);
    CHECK(CGlobals::Init());
    CHECK(app::CGameGlobals::RetLoadFinished());
    // gameinit.lua streamed the data tables.
    CHECK(app::CGameGlobals::RetAIData().RetNumArtificialPlayers() > 0);
    CHECK_EQ(app::CGameGlobals::RetGameCameraData().RetTable(script::CGameCameraData::kStrategicPos).size(),
             size_t{12});
    CHECK(app::CGameGlobals::RetWordList().RetNumWords() > 1000);
    // ChallengeLevels.lua: 12 challenges (ids 0..11), then showdowns and
    // dominations; every level names a map and orders its medal thresholds.
    {
        const game::CChallengeData& challenges = app::CGameGlobals::RetChallengeData().RetData();
        int perType[3] = {};
        for (int i = 0; i < challenges.RetNumLevels(); ++i) {
            const game::SChallengeLevel& lv = challenges.RetLevel(i);
            CHECK(lv.iType >= 0 && lv.iType <= 2);
            if (lv.iType < 0 || lv.iType > 2) continue;
            ++perType[lv.iType];
            CHECK(!lv.sLevelName.empty());
            const bool lowerIsBetter = lv.iType == static_cast<int>(game::EChallengeType::Showdown);
            // Showdown: bronze is 0 (finishing is enough), then fewer attacks.
            CHECK(lowerIsBetter ? lv.aiThresholds[1] >= lv.aiThresholds[2]
                                : lv.aiThresholds[0] <= lv.aiThresholds[2]);
            for (const game::SChallengeTerritory& t : lv.aTerritories) {
                int owner = -1, troops = -1;
                CHECK(challenges.RetTerritoryDetails(static_cast<game::EChallengeType>(lv.iType), lv.iId,
                                                     lv.sLevelName, t.sName, owner, troops));
                CHECK(owner >= 0 && owner < 4 && troops > 0);
            }
        }
        CHECK_EQ(perType[0], 12);
        CHECK(perType[1] > 0 && perType[2] > 0);
        std::printf("ChallengeLevels.lua: %d challenge, %d showdown, %d domination levels\n", perType[0],
                    perType[1], perType[2]);
    }

    CHECK(app::CGameGlobals::RetGameText().size() > 0);
    CHECK(app::CGameGlobals::RetUISoundBank() != nullptr);
    CHECK(app::CGameGlobals::RetMusicManager() != nullptr);
    // Every territory a challenge or showdown overrides exists on its map.
    {
        const game::CChallengeData& challenges = app::CGameGlobals::RetChallengeData().RetData();
        CHECK(challenges.RetChallengeMinWordScore() > 10);
        for (int i = 0; i < challenges.RetNumLevels(); ++i) {
            const game::SChallengeLevel& lv = challenges.RetLevel(i);
            if (lv.iType == static_cast<int>(game::EChallengeType::Domination)) continue;
            std::string map = lv.sLevelName.substr(0, lv.sLevelName.find('.'));
            CHECK(app::CGameGlobals::LoadLevel(map));
            const engine::data::Level* level = app::CGameGlobals::RetLevel();
            CHECK(level != nullptr);
            if (!level) continue;
            game::SLevelData data = game::LevelDataFromLevel(*level);
            int matched = 0;
            for (const game::STerritoryInfo& t : data.aTerritories) {
                int owner = -1, troops = -1;
                if (challenges.RetTerritoryDetails(static_cast<game::EChallengeType>(lv.iType), lv.iId,
                                                   lv.sLevelName, t.sName, owner, troops))
                    ++matched;
            }
            CHECK_EQ(matched, static_cast<int>(lv.aTerritories.size()));
            game::ApplyChallengeTerritories(data, challenges, static_cast<game::EChallengeType>(lv.iType), lv.iId,
                                            lv.sLevelName);
            CHECK(data.iNumPlayers >= 2);
        }
    }
    // A level builds the game map (no renderer when headless).
    CHECK(app::CGameGlobals::LoadLevel("Q1_Forest_2Player"));
    CHECK(app::CGameGlobals::RetGame() != nullptr);
    CHECK_EQ(app::CGameGlobals::RetGame()->RetMap().RetNumTerritories(), 10);
    // The UI bank plays the game's cues.
    const int cue = app::CGameGlobals::PlaySound("Select");
    CHECK(cue >= 0);
    CHECK(app::CGameGlobals::RetUISoundBank()->RetIsPlaying(cue));
    // Ceremony_LevelAssemble (ceremonies.lua) reveals every territory and drops
    // in the starting troops through Game.AddTerritory / Game.AddLittlePerson.
    CHECK(app::CGameGlobals::LoadLevel("Q0_Paradise_4Player", true));
    game::CGame* g = app::CGameGlobals::RetGame();
    CHECK_EQ(g->RetMap().RetNumTroops(0), 0);
    XBJam::CLuaManager* lua = script::RetEngineLuaManager();
    CHECK(lua != nullptr);
    const int thread = app::CGameGlobals::StartScriptThread("Ceremony_LevelAssemble");
    CHECK(thread >= 0);
    for (int step = 0; step < 2000 && lua->RetIsThreadRunning(thread); ++step) lua->Update(0.1f);
    CHECK(!lua->RetIsThreadRunning(thread));
    CHECK_EQ(app::CGameGlobals::RetGameHost().RetNumTerritoriesAdded(), g->RetMap().RetNumTerritories());
    int troops = 0, starting = 0;
    for (int i = 0; i < g->RetMap().RetNumTerritories(); ++i) {
        troops += g->RetMap().RetTerritory(i).RetNumTroops();
        starting += g->RetMap().RetTerritory(i).RetStartingTroops();
    }
    CHECK(troops > 0);
    CHECK_EQ(troops, starting);
    for (int frame = 0; frame < 5; ++frame) {
        CGlobals::RetSystem()->Update();
        CGlobals::Update(1.0f / 60);
    }
    CGlobals::Shutdown();
    app::CGameGlobals::Uninstall();
}

// The rebuilt front end (DECOMP-26) on the imported scene files: the main
// menu comes up after loading, and Local Game -> Quick Match starts a local
// match on the level for the chosen players.
TEST(FrontEndStartsALocalGame) {
    const char* assets = std::getenv("SQUABBLE_ASSETS");
    if (!assets || !*assets) {
        std::puts("SKIP FrontEndStartsALocalGame: SQUABBLE_ASSETS not set");
        return;
    }
    app::SStartupOptions options;
    options.headless = true;
    options.audioDevice = false;
    app::CGameGlobals::Install(options);
    CHECK(CGlobals::Init());
    ui::CFrontEnd* frontEnd = app::CFrontEndHost::RetFrontEnd();
    CHECK(frontEnd != nullptr);
    if (!frontEnd) return;
    auto frames = [](int n) {
        for (int i = 0; i < n; ++i) {
            CGlobals::RetSystem()->Update();
            CGlobals::Update(1.0f / 60);
        }
    };
    auto current = [&] {
        ui::CXuiScene* scene = app::CFrontEndHost::RetFrontEnd()->RetCurrentScene();
        return std::string(scene ? scene->RetClassName() : "");
    };
    frames(60);
    CHECK_EQ(current(), std::string("CMainMenuScene"));
    // The scene file came from UI/MainMenuScene.json.
    CHECK(frontEnd->RetSceneFile(frontEnd->RetCurrentScene())->root != nullptr);
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_A));
    frames(60);
    CHECK_EQ(current(), std::string("CMatchTypeScene"));
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_A));  // Quick match
    frames(60);
    CHECK_EQ(current(), std::string("CGameReadyScene"));
    // 0x821a6420: a new player meets one opponent, and X always finds another match.
    const ui::SFrontEndState& state = frontEnd->State();
    CHECK_EQ(state.numPlayers, 2);
    for (int i = 0; i < 20; ++i) {
        const std::string level = state.levelName;
        const int opponent = state.playerSlots[1];
        CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_X));
        frames(90);  // the old match slides out before the new one is picked (0x82156638)
        CHECK(state.levelName != level || state.playerSlots[1] != opponent);
        CHECK(state.playerSlots[1] >= 0 && state.playerSlots[1] <= 8);
        CHECK_EQ(state.playerSlots[2], 13);
    }
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_A));
    frames(60);
    CHECK_EQ(current(), std::string("CGamePlayScene"));
    CHECK(app::CGameGlobals::RetGame() != nullptr);
    CHECK(app::CGameGlobals::RetLevel() != nullptr);
    // docs/DIFFERENCES.md, automatic-order: no word quarrel before the first turn.
    CHECK(!app::CMatchHost::RetSetup().fixedOrder);
    CHECK(!app::CMatchHost::RetSetup().timer);  // 0x82155560: Quick Play has no clock
    CGlobals::Shutdown();
    app::CGameGlobals::Uninstall();
}

// DECOMP-66: a challenge level through ChallengeModeScene, and a free play
// map through MapSelectScene.
TEST(FrontEndStartsChallengeAndChosenMap) {
    const char* assets = std::getenv("SQUABBLE_ASSETS");
    if (!assets || !*assets) {
        std::puts("SKIP FrontEndStartsChallengeAndChosenMap: SQUABBLE_ASSETS not set");
        return;
    }
    app::SStartupOptions options;
    options.headless = true;
    options.audioDevice = false;
    app::CGameGlobals::Install(options);
    CHECK(CGlobals::Init());
    ui::CFrontEnd* frontEnd = app::CFrontEndHost::RetFrontEnd();
    CHECK(frontEnd != nullptr);
    if (!frontEnd) return;
    auto frames = [](int n) {
        for (int i = 0; i < n; ++i) {
            CGlobals::RetSystem()->Update();
            CGlobals::Update(1.0f / 60);
        }
    };
    auto current = [&] {
        ui::CXuiScene* scene = app::CFrontEndHost::RetFrontEnd()->RetCurrentScene();
        return std::string(scene ? scene->RetClassName() : "");
    };
    auto key = [&](std::uint16_t vk, int n = 30) {
        app::CFrontEndHost::InjectKey(vk);
        frames(n);
    };
    frames(60);
    CHECK(frontEnd->NavigateFirst("ChallengeModeScene.xur"));
    frames(60);
    key(XBJam::VK_PAD_A);
    key(XBJam::VK_PAD_A, 60);  // Rampages 1
    CHECK_EQ(current(), std::string("CGamePlayScene"));
    game::CGame* g = app::CGameGlobals::RetGame();
    CHECK(g != nullptr && g->RetIsChallengeLevel());
    if (g) CHECK_EQ(g->RetChallengeLevelId(), 0);
    const ui::SFrontEndState& s = frontEnd->State();
    CHECK_EQ(s.playerSlots[0], 10);
    CHECK(!s.levelName.empty());
    const game::CChallengeData& data = app::CGameGlobals::RetChallengeData().RetData();
    CHECK_EQ(s.levelName, app::CFrontEndHost::LevelFromFile(data.RetLevelName(game::EChallengeType::Challenge, 0)));
    CHECK_EQ(s.playerSlots[1], data.RetArtificialPlayer(game::EChallengeType::Challenge, 0, 0));

    // Free play: map Jungle for two players.
    CHECK(frontEnd->NavigateFirst("SinglePlayerScene.xur"));
    frames(60);
    key(XBJam::VK_PAD_A, 60);  // 2 players
    CHECK_EQ(current(), std::string("COpponentSelectScene"));
    key(XBJam::VK_PAD_DPAD_RIGHT);
    key(XBJam::VK_PAD_A, 60);  // the Moron
    CHECK_EQ(current(), std::string("CMapSelectScene"));
    key(XBJam::VK_PAD_DPAD_RIGHT);
    key(XBJam::VK_PAD_DPAD_RIGHT);
    key(XBJam::VK_PAD_A, 60);  // Jungle
    CHECK_EQ(current(), std::string("CGameReadyScene"));
    key(XBJam::VK_PAD_A, 60);
    CHECK_EQ(current(), std::string("CGamePlayScene"));
    CHECK_EQ(frontEnd->State().levelName, std::string("Q2_Jungle_2Player"));
    CHECK_EQ(frontEnd->State().playerSlots[1], 0);
    g = app::CGameGlobals::RetGame();
    CHECK(g != nullptr && !g->RetIsChallengeLevel());
    CGlobals::Shutdown();
    app::CGameGlobals::Uninstall();
}
