// Boots the game headless on the imported assets ($SQUABBLE_ASSETS) through
// the original start-up and checks what the scripts and loaders produced.
// Skips when no assets are set: no game data is in this repository.
#include "support/Check.h"

#include <cstdio>
#include <cstdlib>

#include "app/GameGlobals.h"
#include "audio/SoundBank.h"
#include "engine/Globals.h"
#include "game/Game.h"
#include "script/EngineLuaManager.h"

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
    CHECK(app::CGameGlobals::RetGameText().size() > 0);
    CHECK(app::CGameGlobals::RetUISoundBank() != nullptr);
    CHECK(app::CGameGlobals::RetMusicManager() != nullptr);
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
