// Boots the game headless on the imported assets ($SQUABBLE_ASSETS) through
// the original start-up and checks what the scripts and loaders produced.
// Skips when no assets are set: no game data is in this repository.
#include "support/Check.h"

#include <cstdio>
#include <cstdlib>

#include "app/GameGlobals.h"
#include "engine/Globals.h"
#include "game/Game.h"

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
    for (int frame = 0; frame < 5; ++frame) {
        CGlobals::RetSystem()->Update();
        CGlobals::Update(1.0f / 60);
    }
    CGlobals::Shutdown();
    app::CGameGlobals::Uninstall();
}
