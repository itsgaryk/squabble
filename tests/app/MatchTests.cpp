// In-game screens (DECOMP-67/59): the selector helpers without data, and
// whole matches through the HUD on the imported assets ($SQUABBLE_ASSETS;
// skipped without them, no game data is in this repository).
#include "support/Check.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <queue>
#include <string>

#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchHost.h"
#include "engine/Globals.h"
#include "engine/System.h"
#include "engine/Timer.h"
#include "game/Game.h"
#include "game/WordList.h"
#include "input/FrontEndInput.h"
#include "ui/FrontEnd.h"
#include "ui/Scene.h"

namespace {

bool HaveAssets(const char* test) {
    const char* assets = std::getenv("SQUABBLE_ASSETS");
    if (assets && *assets) return true;
    std::printf("SKIP %s: SQUABBLE_ASSETS not set\n", test);
    return false;
}

// The scripts wait on the engine clock, so it has to advance with the frames: on the real
// clock these tests outrun every Ceremony_* and wait for its time-out instead.
double gClock = 0.0;

void Frames(int n) {
    for (int i = 0; i < n; ++i) {
        gClock += 1.0 / 60;
        CGlobals::RetSystem()->Update();
        CGlobals::Update(1.0f / 60);
    }
}

std::string CurrentScene() {
    ui::CXuiScene* scene = app::CFrontEndHost::RetFrontEnd()->RetCurrentScene();
    return scene ? scene->RetClassName() : "";
}

bool Boot() {
    XBJam::CTimer::SetClock([] { return gClock; });
    app::SStartupOptions options;
    options.headless = true;
    options.audioDevice = false;
    app::CGameGlobals::Install(options);
    return CGlobals::Init() && app::CFrontEndHost::RetFrontEnd() != nullptr;
}

void Shutdown() {
    app::CMatchHost::SetAutoplay(false);
    app::CMatchHost::SetPacing(1.0f);
    CGlobals::Shutdown();
    app::CGameGlobals::Uninstall();
    XBJam::CTimer::SetClock(nullptr);
}

// Runs frames until pred() or the frame budget is spent.
template <class F>
bool RunUntil(F pred, int maxFrames) {
    for (int i = 0; i < maxFrames; ++i) {
        if (pred()) return true;
        Frames(1);
    }
    return pred();
}

// The d-pad presses that take the selector from `from` to `to`, searched
// over the same direction rule the HUD uses.
std::vector<XBJam::EInputButton> PathTo(const std::vector<ui::SHudTerritory>& t, int from, int to) {
    static const struct { int dx, dy; XBJam::EInputButton b; } kDirs[] = {
        {-1, 0, XBJam::INPUT_BUTTON_DPAD_LEFT}, {1, 0, XBJam::INPUT_BUTTON_DPAD_RIGHT},
        {0, -1, XBJam::INPUT_BUTTON_DPAD_UP},   {0, 1, XBJam::INPUT_BUTTON_DPAD_DOWN}};
    std::map<int, std::pair<int, XBJam::EInputButton>> prev;
    std::queue<int> q;
    q.push(from);
    prev[from] = {-1, XBJam::INPUT_BUTTON_A};
    while (!q.empty()) {
        const int at = q.front();
        q.pop();
        if (at == to) break;
        for (const auto& d : kDirs) {
            const int next = app::match::NextTerritoryInDirection(t, at, static_cast<float>(d.dx),
                                                                  static_cast<float>(d.dy));
            if (next < 0 || prev.count(next)) continue;
            prev[next] = {at, d.b};
            q.push(next);
        }
    }
    std::vector<XBJam::EInputButton> path;
    if (!prev.count(to)) return path;
    for (int at = to; at != from; at = prev[at].first) path.insert(path.begin(), prev[at].second);
    return path;
}

}  // namespace

TEST(SelectorMovesByScreenDirection) {
    std::vector<ui::SHudTerritory> t(4);
    t[0].x = 100; t[0].y = 100;
    t[1].x = 300; t[1].y = 110;   // right of 0
    t[2].x = 100; t[2].y = 300;   // below 0
    t[3].x = 600; t[3].y = 100;   // further right
    CHECK_EQ(app::match::NextTerritoryInDirection(t, 0, 1, 0), 1);
    CHECK_EQ(app::match::NextTerritoryInDirection(t, 0, 0, 1), 2);
    CHECK_EQ(app::match::NextTerritoryInDirection(t, 0, -1, 0), -1);
    CHECK_EQ(app::match::NextTerritoryInDirection(t, 1, 1, 0), 3);
    t[1].visible = false;
    CHECK_EQ(app::match::NextTerritoryInDirection(t, 0, 1, 0), 3);
}

TEST(TransferLimits) {
    // CMap::TransferTroop: 2+ troops in the source, 7 or fewer in the target.
    CHECK_EQ(app::match::MaxTransfer(1, 3), 0);
    CHECK_EQ(app::match::MaxTransfer(5, 3), 4);
    CHECK_EQ(app::match::MaxTransfer(8, 6), 2);
    CHECK_EQ(app::match::MaxTransfer(8, 8), 0);
}

// A seeded 2-player match played to the end: the local player's turns and
// words go through the HUD input (autoplay presses the buttons and types the
// words), the computer plays the other side, ceremonies run, the game ends
// with a winner and PlayAgainScene comes up; "Yes" starts the match again.
TEST(SeededMatchPlaysToCompletion) {
    if (!HaveAssets("SeededMatchPlaysToCompletion")) return;
    CHECK(Boot());
    app::CMatchHost::SetAutoplay(true);
    app::CMatchHost::SetPacing(0.25f);
    app::SMatchSetup setup;
    setup.level = "Q1_Forest_2Player";
    setup.numPlayers = 2;
    setup.seed = 12345;
    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
    CHECK(app::CMatchHost::Start(setup));
    const int before = app::CMatchHost::RetMatchesFinished();
    int localQuarrels = 0, localMoves = 0;
    bool wasQuarrel = false;
    const bool finished = RunUntil(
        [&] {
            const ui::SHudModel& hud = app::CMatchHost::RetHud();
            if (hud.quarrel && !wasQuarrel) ++localQuarrels;
            wasQuarrel = hud.quarrel;
            if (hud.promptSelect) ++localMoves;
            return app::CMatchHost::RetMatchesFinished() > before;
        },
        60 * 60 * 60);  // an hour of game time at most
    CHECK(finished);
    game::CGame* g = app::CMatchHost::RetGame();
    CHECK(g != nullptr);
    if (!g) return Shutdown();
    std::printf("match over after %d rounds, %d quarrels (%d with the local player), winner %d\n", g->RetRound(),
                g->RetNumQuarrels(), localQuarrels, g->RetGameWinner());
    CHECK(g->RetGameWinner() != game::kNoOwner);
    CHECK(localQuarrels > 0);
    CHECK(localMoves > 0);
    CHECK_EQ(g->RetMap().RetNumTerritories(g->RetGameWinner()), g->RetMap().RetNumTerritories());
    CHECK(RunUntil([] { return CurrentScene() == "CPlayAgainScene"; }, 600));
    CHECK(app::CMatchHost::RetPhase() == app::EMatchPhase::PlayAgain);
    // PlayAgainScene "Yes" (button 0, focused): the same match again.
    Frames(60);
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_A));
    CHECK(RunUntil([] { return app::CMatchHost::RetPhase() == app::EMatchPhase::Assembling ||
                               app::CMatchHost::RetPhase() == app::EMatchPhase::Playing; },
                   600));
    CHECK_EQ(CurrentScene(), std::string("CGamePlayScene"));
    Shutdown();
}

// The local player's turn by hand: move the selector with the d-pad, select a
// squad, pick an enemy target, play the quarrel by typing a word from the
// rack and submitting it; then pause with Start and resume.
TEST(LocalTurnThroughTheHud) {
    if (!HaveAssets("LocalTurnThroughTheHud")) return;
    CHECK(Boot());
    app::CMatchHost::SetPacing(0.25f);
    app::SMatchSetup setup;
    setup.level = "Q1_Forest_2Player";
    setup.numPlayers = 2;
    setup.seed = 99;
    setup.skipWhoGoesFirst = true;  // the local player goes first
    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
    CHECK(app::CMatchHost::Start(setup));
    CHECK(RunUntil([] { return app::CMatchHost::RetHud().promptSelect; }, 60 * 120));
    game::CGame* g = app::CMatchHost::RetGame();
    CHECK(g != nullptr);
    if (!g) return Shutdown();
    CHECK(g->RetState() == game::EGameState::SelectingTerritory);
    CHECK_EQ(g->RetCurrentPlayer(), 0);

    // Pause: Start opens PauseScene; Resume (B) closes it.
    app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_START);
    CHECK(RunUntil([] { return CurrentScene() == "CPauseScene"; }, 120));
    Frames(2);
    CHECK(!app::CMatchHost::RetHud().visible);
    Frames(60);
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_B));
    CHECK(RunUntil([] { return CurrentScene() == "CGamePlayScene"; }, 300));
    Frames(5);

    // An attack: own squad with 2+ troops next to an enemy territory.
    const game::CMap& map = g->RetMap();
    int from = -1, to = -1;
    for (int i = 0; i < map.RetNumTerritories() && from < 0; ++i)
        for (int j = 0; j < map.RetNumTerritories(); ++j)
            if (map.IsSelectable(i, 0) && g->CanAttack(i, j)) {
                from = i;
                to = j;
                break;
            }
    CHECK(from >= 0);
    if (from < 0) return Shutdown();
    auto moveTo = [&](int territory) {
        const ui::SHudModel& hud = app::CMatchHost::RetHud();
        const std::vector<XBJam::EInputButton> path = PathTo(hud.territories, hud.cursor, territory);
        for (XBJam::EInputButton b : path) {
            app::CMatchHost::InjectButton(b);
            Frames(2);
        }
        return app::CMatchHost::RetHud().cursor == territory;
    };
    // docs/DIFFERENCES.md, mouse: pointing at a territory moves the selector there.
    const ui::SHudTerritory spot = app::CMatchHost::RetHud().territories[from];
    app::CMatchHost::PushPointer(spot.x, spot.y, true, false);
    Frames(2);
    CHECK_EQ(app::CMatchHost::RetHud().cursor, from);
    app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_A);
    Frames(2);
    CHECK_EQ(app::CMatchHost::RetHud().source, from);
    CHECK(app::CMatchHost::RetHud().promptDeselect);
    CHECK(moveTo(to));
    const int defender = map.RetTerritory(to).RetOwnership();
    const int troops = map.RetTerritory(from).RetNumTroops();
    app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_A);
    // The quarrel screen: rack, then type a word that fits our troops.
    CHECK(RunUntil([] { return app::CMatchHost::RetHud().quarrel && app::CMatchHost::RetHud().quarrelPrompts; },
                   60 * 20));
    const std::string rack = app::CMatchHost::RetHud().rows.at(0).letters;
    CHECK_EQ(rack.size(), size_t{8});
    std::vector<std::string> words = app::CGameGlobals::RetWordList().RetWordsFromLetters(3.0f, rack, troops);
    CHECK(!words.empty());
    std::string word = words.empty() ? std::string() : words.back();
    std::printf("rack %s, playing %s with %d troops against owner %d\n", rack.c_str(), word.c_str(), troops,
                defender);
    app::CMatchHost::InjectText(word);
    Frames(2);
    CHECK_EQ(app::CMatchHost::RetHud().rows.at(1).letters, word);
    app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_Y);
    // The result is applied and the local player selects again (or the
    // turn ends).
    CHECK(RunUntil([&] { return g->RetNumQuarrels() == 1 && !app::CMatchHost::RetHud().quarrel &&
                                (g->RetState() == game::EGameState::SelectingTerritory ||
                                 g->RetState() == game::EGameState::EndTurn ||
                                 g->RetState() == game::EGameState::StartTurn); },
                   60 * 60));
    const game::SQuarrelResult& r = g->RetLastQuarrel();
    CHECK_EQ(r.iAttackerScore, game::CWordList::RetScoreForWord(word));
    if (r.eWinner == game::EQuarrelWinner::Attacker) CHECK_EQ(map.RetTerritory(to).RetOwnership(), 0);
    else CHECK_EQ(map.RetTerritory(to).RetOwnership(), defender);
    // End the turn with Y: the computer plays.
    if (g->RetState() == game::EGameState::SelectingTerritory && g->RetCurrentPlayer() == 0) {
        CHECK(RunUntil([] { return app::CMatchHost::RetHud().promptEndTurn; }, 60 * 30));
        app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_Y);
        CHECK(RunUntil([&] { return g->RetCurrentPlayer() == 1; }, 60 * 30));
    }
    Shutdown();
}
