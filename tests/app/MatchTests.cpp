// In-game screens (DECOMP-67/59): the selector helpers without data, and
// whole matches through the HUD on the imported assets ($SQUABBLE_ASSETS;
// skipped without them, no game data is in this repository).
#include "AppTestHelpers.h"
#include "support/Check.h"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <queue>
#include <string>

#include "audio/GameSounds.h"
#include "app/FrontEndHost.h"
#include "app/GameGlobals.h"
#include "app/MatchConfirm.h"
#include "app/MatchHost.h"
#include "app/MatchMap.h"
#include "app/MatchState.h"
#include "app/MatchTurn.h"
#include "app/PlayerProfile.h"
#include "app/QuarrelCeremony.h"
#include "app/QuarrelScreen.h"
#include "engine/Globals.h"
#include "engine/System.h"
#include "engine/Timer.h"
#include "game/Game.h"
#include "game/WordList.h"
#include "input/FrontEndInput.h"
#include "input/InputKind.h"
#include "ui/ConfirmBox.h"
#include "ui/CornerButtons.h"
#include "ui/FrontEnd.h"
#include "ui/Scene.h"

namespace {

using namespace apptest;

// The d-pad presses that take the selector from `from` to `to`, searched
// over the same direction rule the HUD uses.
std::vector<XBJam::EInputButton> PathTo(const std::vector<game::STerritorySpot>& t, int from, int to) {
    static const struct { int dx, dy; XBJam::EInputButton b; } kDirs[] = {
        {-1, 0, XBJam::INPUT_BUTTON_DPAD_LEFT}, {1, 0, XBJam::INPUT_BUTTON_DPAD_RIGHT},
        {0, 1, XBJam::INPUT_BUTTON_DPAD_UP},    {0, -1, XBJam::INPUT_BUTTON_DPAD_DOWN}};
    std::map<int, std::pair<int, XBJam::EInputButton>> prev;
    std::queue<int> q;
    q.push(from);
    prev[from] = {-1, XBJam::INPUT_BUTTON_A};
    while (!q.empty()) {
        const int at = q.front();
        q.pop();
        if (at == to) break;
        for (const auto& d : kDirs) {
            const int next = game::NextTerritory(t, at, static_cast<float>(d.dx), static_cast<float>(d.dy));
            if (prev.count(next)) continue;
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
    // PlayAgainScene "Yes" (button 0, above the focused "No"): the same match again.
    Frames(60);
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_DPAD_UP));
    Frames(10);
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_A));
    CHECK(RunUntil([] { return app::CMatchHost::RetPhase() == app::EMatchPhase::Playing; }, 600));
    CHECK_EQ(CurrentScene(), std::string("CGamePlayScene"));
    Shutdown();
}

// Quitting from the pause menu: the level's loops stop, and only the menu music is left.
TEST(QuittingAMatchStopsTheStageSounds) {
    if (!HaveAssets("QuittingAMatchStopsTheStageSounds")) return;
    CHECK(Boot());
    app::SMatchSetup setup;
    setup.level = "Q1_Forest_2Player";
    setup.numPlayers = 2;
    setup.seed = 99;
    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
    CHECK(app::CMatchHost::Start(setup));
    Frames(120);
    CHECK(audio::CGameSounds::IsPlaying(audio::ESound::PlayAmbience03));
    CHECK(audio::CGameSounds::IsPlaying(audio::ESound::PlayAmbienceNatural03));
    app::CFrontEndHost::RetFrontEnd()->State().quitGameRequested = true;  // ConfirmScene's "Yes"
    Frames(180);
    CHECK_EQ(CurrentScene(), std::string("CMainMenuScene"));
    CHECK(!audio::CGameSounds::IsPlaying(audio::ESound::PlayAmbience03));
    CHECK(!audio::CGameSounds::IsPlaying(audio::ESound::PlayAmbienceNatural03));
    CHECK(audio::CGameSounds::IsPlaying(audio::ESound::ProductAmbience));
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
    setup.fixedOrder = true;  // the local player goes first
    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
    CHECK(app::CMatchHost::Start(setup));
    CHECK(RunUntil([] { return app::CMatchHost::RetHud().promptSelect; }, 60 * 120));
    CHECK_EQ(app::CMatchHost::RetInfoTitle(), std::string("Your turn!"));
    CHECK(app::CMatchHost::RetPlayerName(1).rfind("The", 0) != 0);  // a name, not its key in the game text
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
        const std::vector<XBJam::EInputButton> path = PathTo(app::match::RetSelectorSpots(), hud.cursor, territory);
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
    CHECK_EQ(app::CMatchHost::RetHud().arrowsFrom, from);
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
        // docs/DIFFERENCES.md, corner-buttons: its button, in the lower right corner.
        const ui::SHudModel& hud = app::CMatchHost::RetHud();
        CHECK(ui::pointer::HitPrompt(hud, 1140, 557) == ui::pointer::EPrompt::EndTurn);
        app::CMatchHost::PushPointer(1140, 557, true, true);
        Frames(2);
        // confirm-box: it asks first.
        CHECK(hud.confirm == ui::EConfirm::EndTurn);
        CHECK_EQ(g->RetCurrentPlayer(), 0);
        CHECK(ui::pointer::HitPrompt(hud, 1140, 557) == ui::pointer::EPrompt::None);
        app::CMatchHost::PushPointer(780, 410, true, true);
        CHECK(RunUntil([&] { return g->RetCurrentPlayer() == 1; }, 60 * 30));
    }
    Shutdown();
}

// DECOMP-89: the tutorial from MatchTypeScene, followed the way its script asks to the end of the
// match: the marked territories, two troops across, a word in every quarrel.
TEST(TutorialPlaysFromTheMenus) {
    if (!HaveAssets("TutorialPlaysFromTheMenus")) return;
    CHECK(Boot());
    ui::CFrontEnd* frontEnd = app::CFrontEndHost::RetFrontEnd();
    CHECK(frontEnd->NavigateFirst("MatchTypeScene.xur"));
    Frames(60);
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_DPAD_DOWN));
    Frames(30);
    CHECK(app::CFrontEndHost::InjectKey(XBJam::VK_PAD_A));
    CHECK(RunUntil([] { return app::CMatchHost::RetActive(); }, 120));
    if (!app::CMatchHost::RetActive()) return Shutdown();
    const app::SMatchSetup& setup = app::CMatchHost::RetSetup();
    CHECK(setup.tutorial);
    CHECK(!setup.timer);
    CHECK_EQ(setup.level, std::string("Q0_Paradise_3Player"));
    CHECK_EQ(setup.numPlayers, 3);
    game::CGame* g = app::CMatchHost::RetGame();
    // One person fewer than the level says on each territory (4, 5 or 6 there).
    int fewest = 8, most = 0;
    for (int i = 0; i < g->RetMap().RetNumTerritories(); ++i) {
        fewest = std::min(fewest, g->RetMap().RetTerritory(i).RetStartingTroops());
        most = std::max(most, g->RetMap().RetTerritory(i).RetStartingTroops());
    }
    CHECK(fewest == 3 && most == 5);
    script::CGameHost& host = app::CGameGlobals::RetGameHost();
    const int before = app::CMatchHost::RetMatchesFinished();
    int marked = 0, transfers = 0;
    int backups = 0;
    bool refused = false;  // the wrong word
    game::EGameState last = game::EGameState::NoState;
    size_t mostPortraits = 0;  // the ceremonies bring in every player's
    const bool finished = RunUntil(
        [&] {
            const game::EGameState state = g->RetState();
            if (state == game::EGameState::Transfer && last != state) ++transfers;
            last = state;
            // A press every half second, like a player.
            if (static_cast<long>(gClock * 60.0 + 0.5) % 30 != 0) return app::CMatchHost::RetMatchesFinished() > before;
            const ui::SHudModel& hud = app::CMatchHost::RetHud();
            size_t portraits = 0;
            for (const ui::SHudAvatar& avatar : hud.avatars) portraits += avatar.visible;
            mostPortraits = std::max(mostPortraits, portraits);
            const script::SPlayPal& pal = host.RetPlayPal();
            if (pal.tip) {
                app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_A);
            } else if (hud.quarrel) {
                if (hud.promptBackup) {
                    app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_X);
                    ++backups;
                }
                else if (hud.quarrelPrompts && hud.rows.size() > 1 && !hud.rows[1].letters.empty()) {
                    // It takes no other word than its own.
                    const bool press = hud.promptSubmit || !refused;
                    app::CMatchHost::InjectButton(press ? XBJam::INPUT_BUTTON_Y : XBJam::INPUT_BUTTON_B);
                    refused = refused || !hud.promptSubmit;
                } else if (hud.quarrelPrompts && !hud.rows.empty()) {
                    const std::string word(g->RetTutorialWord(0));
                    app::CMatchHost::InjectText(refused ? word : word.substr(0, 1));
                }
            } else if (!g->RetTutorialSuspended() && hud.promptTransfer) {
                const bool moved = app::CMatchHost::RetTransferSize() == 2;
                CHECK_EQ(hud.promptSelect, moved);  // only two may go
                CHECK(!hud.promptDeselect);
                const auto out = app::match::TransferUpIsOut() ? XBJam::INPUT_BUTTON_DPAD_UP : XBJam::INPUT_BUTTON_DPAD_DOWN;
                app::CMatchHost::InjectButton(moved ? XBJam::INPUT_BUTTON_Y : out);
            } else if (!g->RetTutorialSuspended() && hud.promptEndTurn) {
                const bool asked = hud.confirm == ui::EConfirm::EndTurn;
                app::CMatchHost::InjectButton(asked ? XBJam::INPUT_BUTTON_A : XBJam::INPUT_BUTTON_Y);
            } else if (!g->RetTutorialSuspended()) {
                for (int i = 0; i < static_cast<int>(hud.territories.size()); ++i)
                    if (hud.territories[i].flashing) {
                        const ui::SHudTerritory& t = hud.territories[i];
                        app::CMatchHost::PushPointer(t.x, t.y, true, true);
                        ++marked;
                    }
            }
            return app::CMatchHost::RetMatchesFinished() > before;
        },
        60 * 60 * 10);
    std::printf("tutorial: %d transfers, %d quarrels, state %s after %.0f s\n", transfers, g->RetNumQuarrels(),
                game::RetGameStateName(g->RetState()), gClock);
    CHECK_EQ(mostPortraits, 3u);
    CHECK(finished);
    CHECK_EQ(transfers, 2);
    CHECK(marked > 0);
    CHECK(refused);
    CHECK_EQ(backups, 1);  // quarrel 7 asks for one
    CHECK_EQ(g->RetGameWinner(), 0);
    Shutdown();
}

namespace {

using app::match::EOnlookerCall;
using app::match::SInput;
using app::match::SQuarrelUi;
using game::EQuarrelState;

// A quarrel on its own: the match host is not updated, so the test drives every frame of it.
// The local player is owner 0.
bool StartQuarrel(int players, const std::function<bool(int attacker, int defender)>& wanted, bool outnumbered = false) {
    app::SMatchSetup setup;
    setup.level = players == 2 ? "Q1_Forest_2Player" : "Q0_Paradise_4Player";
    setup.numPlayers = players;
    setup.seed = 99;
    setup.ceremonies = false;
    setup.fixedOrder = true;
    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
    if (!app::CMatchHost::Start(setup)) return false;
    const game::CGame* g = app::CMatchHost::RetGame();
    if (!RunUntil([g] { return g->RetState() == game::EGameState::SelectingTerritory; }, 120)) return false;
    app::match::SHost& h = app::match::H();
    const game::CMap& map = app::CMatchHost::RetGame()->RetMap();
    for (int from = 0; from < map.RetNumTerritories(); ++from)
        for (int to = 0; to < map.RetNumTerritories(); ++to) {
            const int attacker = map.RetTerritory(from).RetOwnership(), defender = map.RetTerritory(to).RetOwnership();
            if (attacker < 0 || defender < 0 || !wanted(attacker, defender)) continue;
            if (map.RetSelectionType(from, to) != game::ESelectionType::Attack) continue;
            if (outnumbered && map.RetTerritory(to).RetNumTroops() >= map.RetTerritory(from).RetNumTroops()) continue;
            h.moveFrom = from;
            h.moveTo = to;
            h.moveAttacker = attacker;
            h.moveDefender = defender;
            app::match::BeginQuarrel(false, false);
            return true;
        }
    return false;
}

SQuarrelUi& Quarrel() { return app::match::H().quarrel; }

// Seconds until the quarrel is in `state`, or -1 after a minute.
float RunQuarrelTo(EQuarrelState state) {
    SInput none;
    for (int frame = 0; frame < 60 * 60; ++frame) {
        if (Quarrel().state == state) return static_cast<float>(frame) / 60.0f;
        app::match::UpdateQuarrel(none, 1.0f / 60);
    }
    return -1.0f;
}

void Type(const std::string& word) {
    SInput in;
    in.typed = word;
    in.a = in.enter = true;  // the Enter key is the pad's A as well
    app::match::UpdateQuarrel(in, 1.0f / 60);
}

// Two letters of the rack that are no word.
std::string NoWord() {
    const std::string& rack = Quarrel().rack;
    for (char a : rack)
        for (char b : rack) {
            const std::string word{a, b};
            if (a != b && !app::CGameGlobals::RetWordList().IsValidWord(word)) return word;
        }
    return "";
}

}  // namespace

// A computer that is outnumbered and has backup troops calls one before the letters are dealt.
TEST(ComputerCallsItsBackupTroop) {
    if (!HaveAssets("ComputerCallsItsBackupTroop")) return;
    CHECK(Boot());
    CHECK(StartQuarrel(2, [](int attacker, int defender) {
        if (attacker != 0) return false;
        app::CMatchHost::RetGame()->RetMap().RetPlayerData().AddSpoilsOfWar(defender, 250);  // with more than four it always does
        return true;
    }, true));
    const game::CMap& map = app::CMatchHost::RetGame()->RetMap();
    const int defender = map.RetTerritory(app::match::H().moveTo).RetOwnership();
    const int before = map.RetTerritory(app::match::H().moveTo).RetNumTroops();
    const int left = map.RetPlayerData().RetPowerups(defender);
    CHECK(before < game::kMaxTroops);
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    CHECK_EQ(map.RetTerritory(app::match::H().moveTo).RetNumTroops(), before + 1);
    CHECK(map.RetPlayerData().RetPowerupUsed(defender));
    CHECK_EQ(map.RetPlayerData().RetPowerups(defender), left - 1);
    Shutdown();
}

// Three bad words: the letters lock for 1 and then 2 seconds, and the third one concedes.
TEST(QuarrelThirdBadWordConcedes) {
    if (!HaveAssets("QuarrelThirdBadWordConcedes")) return;
    CHECK(Boot());
    CHECK(StartQuarrel(2, [](int attacker, int) { return attacker == 0; }));
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    const std::string bad = NoWord();
    for (float locked : {1.0f, 2.0f}) {
        Type(locked == 1.0f ? bad : "");  // the letters stay for another try
        CHECK(Quarrel().state == EQuarrelState::BadWordEntered);
        CHECK_EQ(Quarrel().entry.RetWord(), bad);
        CHECK(std::fabs(RunQuarrelTo(EQuarrelState::Selecting) - locked) < 0.05f);
    }
    CHECK(!Quarrel().submitted);
    Type("");
    CHECK(Quarrel().surrendered);
    CHECK(RunQuarrelTo(EQuarrelState::ShowWinner) >= 0.0f);
    CHECK(Quarrel().result.eWinner == game::EQuarrelWinner::Defender);
    // Nobody fights over a surrender: straight back to the map.
    CHECK(RunQuarrelTo(EQuarrelState::ZoomOutTransfer) >= 0.0f);
    Shutdown();
}

// 0x821bcea0: the flags stand beside the rows, never in front of them, and both at the same end.
TEST(QuarrelFlagsStandBesideTheRows) {
    using app::match::QuarrelFlagOffset;
    const auto is = [](XBJam::Vec3 v, float x, float z) { return v.x == x && v.y == 0.0f && v.z == z; };
    CHECK(is(QuarrelFlagOffset({0, 0, 5}, {1, 0, 2}), -6.0f, 0.0f));
    CHECK(is(QuarrelFlagOffset({1, 0, 2}, {0, 0, 5}), 6.0f, 0.0f));
    CHECK(is(QuarrelFlagOffset({5, 0, 0}, {2, 0, 1}), 0.0f, 6.0f));
    CHECK(is(QuarrelFlagOffset({2, 0, 1}, {5, 0, 0}), 0.0f, -6.0f));
}

// Enter submits the word as it is, with troops and letters to spare and the cursor on one of them.
TEST(EnterAddsNoLetter) {
    if (!HaveAssets("EnterAddsNoLetter")) return;
    CHECK(Boot());
    CHECK(StartQuarrel(2, [](int attacker, int) { return attacker == 0; }));
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    SQuarrelUi& q = Quarrel();
    q.rack = "tacsoner";
    q.entry.Reset(q.rack, game::kMaxTroops);
    q.entry.SetCursor(7);
    Type("cat");
    CHECK(q.submitted);
    CHECK_EQ(q.sides[0].word, std::string("cat"));
    Shutdown();
}

// The original takes every word of its list, also those marked as offensive.
TEST(WordsMarkedOffensiveCount) {
    if (!HaveAssets("WordsMarkedOffensiveCount")) return;
    CHECK(Boot());
    CHECK(StartQuarrel(2, [](int attacker, int) { return attacker == 0; }));
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    SQuarrelUi& q = Quarrel();
    q.rack = "rbutseon";
    q.entry.Reset(q.rack, game::kMaxTroops);
    CHECK(app::CGameGlobals::RetWordList().IsOffensive("rube"));
    Type("rube");
    CHECK(q.submitted);
    CHECK_EQ(q.sides[0].word, std::string("rube"));
    Shutdown();
}

// The info bar names the words that the letters make, also for the tutorial's sorted letters.
TEST(AnagramLineNamesTheWords) {
    if (!HaveAssets("AnagramLineNamesTheWords")) return;
    CHECK(Boot());
    CHECK_EQ(app::match::RetAnagramLine("aemnpsty"), std::string("The anagram was PAYMENTS."));
    CHECK_EQ(app::match::RetAnagramLine("stragint"), std::string("The anagrams were RATTINGS and STARTING."));
    CHECK_EQ(app::match::RetAnagramLine("adeegnrs"), std::string("The anagrams were DERANGES, GRANDEES and GRENADES."));
    Shutdown();
}

// Holding B takes out a letter, half a second later the next, and then twenty a second.
TEST(HoldingBClearsTheWord) {
    if (!HaveAssets("HoldingBClearsTheWord")) return;
    CHECK(Boot());
    CHECK(StartQuarrel(2, [](int attacker, int) { return attacker == 0; }));
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    SInput in;
    in.typed = Quarrel().rack.substr(0, 3);
    app::match::UpdateQuarrel(in, 1.0f / 60);
    const size_t typed = Quarrel().entry.RetWord().size();
    CHECK(typed >= 2);
    in = {};
    in.b = in.deleteHeld = true;
    app::match::UpdateQuarrel(in, 1.0f / 60);
    in.b = false;
    CHECK_EQ(Quarrel().entry.RetWord().size(), typed - 1);
    for (int i = 0; i < 27; ++i) app::match::UpdateQuarrel(in, 1.0f / 60);
    CHECK_EQ(Quarrel().entry.RetWord().size(), typed - 1);
    for (int i = 0; i < 5; ++i) app::match::UpdateQuarrel(in, 1.0f / 60);
    CHECK_EQ(Quarrel().entry.RetWord().size(), typed - 2);
    Shutdown();
}

// docs/DIFFERENCES.md, confirm-box: Concede asks, with a button and with the pad's triggers.
TEST(ConcedeAsksFirst) {
    if (!HaveAssets("ConcedeAsksFirst")) return;
    CHECK(Boot());
    XBJam::SetInputKind(XBJam::EInputKind::Touch);
    app::CPlayerProfile::RetStorage().Set(script::CPlayPalTips::kFirstTipValue + 17, 1);  // the tip about conceding
    CHECK(StartQuarrel(2, [](int attacker, int) { return attacker == 0; }));
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    ui::SHudModel& hud = app::match::H().model;
    const auto update = [&hud](SInput in, int frames = 1) {
        for (int i = 0; i < frames; ++i) {
            hud = {};
            hud.controls = XBJam::EInputKind::Touch;
            hud.visible = true;
            hud.confirm = app::match::RetConfirm();
            app::match::BuildQuarrelHud(hud);
            app::match::UpdateQuarrel(in, 1.0f / 60);
        }
    };
    const auto press = [](const ui::SRect& r) {
        SInput in;
        in.click = true;
        in.px = r.x0 + 9;
        in.py = r.y0 + 9;
        return in;
    };
    update({});
    CHECK(hud.promptConcede);
    ui::SRect concede;
    for (const ui::SCornerButton& b : ui::RetCornerButtons(hud))
        if (b.action == ui::pointer::EPrompt::Concede) concede = b.rect;
    CHECK(concede.x0 > 0);
    update(press(concede));
    CHECK(app::match::RetConfirm() == ui::EConfirm::Concede);
    // Nothing else takes the input, and the clock goes on.
    const float elapsed = Quarrel().elapsed;
    SInput letters;
    letters.typed = Quarrel().rack.substr(0, 2);
    update(letters);
    update(press(concede), 60);
    CHECK(Quarrel().entry.RetWord().empty());
    CHECK(Quarrel().elapsed > elapsed + 0.9f);
    CHECK(app::match::RetConfirm() == ui::EConfirm::Concede);
    update(press(ui::confirm_box::kNo));
    CHECK(app::match::RetConfirm() == ui::EConfirm::None);
    CHECK(!Quarrel().sides[0].answered);
    // The triggers count again only after they were let go.
    SInput triggers;
    triggers.ltHeld = triggers.rtHeld = true;
    update(triggers);
    CHECK(app::match::RetConfirm() == ui::EConfirm::Concede);
    SInput back = triggers;
    back.b = true;
    update(back);
    update(triggers, 30);
    CHECK(app::match::RetConfirm() == ui::EConfirm::None);
    update({});
    update(triggers);
    CHECK(app::match::RetConfirm() == ui::EConfirm::Concede);
    CHECK(!Quarrel().sides[0].answered);
    update(press(ui::confirm_box::kYes));
    CHECK(app::match::RetConfirm() == ui::EConfirm::None);
    CHECK(Quarrel().surrendered);
    CHECK(Quarrel().sides[0].answered);
    XBJam::SetInputKind(XBJam::EInputKind::Computer);
    Shutdown();
}

// docs/DIFFERENCES.md, confirm-box: End Turn asks, and the question goes away with the turn.
TEST(EndTurnAsksFirst) {
    if (!HaveAssets("EndTurnAsksFirst")) return;
    CHECK(Boot());
    app::SMatchSetup setup;
    setup.level = "Q1_Forest_2Player";
    setup.numPlayers = 2;
    setup.timer = true;
    setup.fixedOrder = true;
    setup.seed = 99;
    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
    CHECK(app::CMatchHost::Start(setup));
    game::CGame* g = app::CMatchHost::RetGame();
    const auto asking = [] { return app::CMatchHost::RetHud().confirm == ui::EConfirm::EndTurn; };
    const auto ready = [] { return app::CMatchHost::RetHud().promptEndTurn; };
    CHECK(RunUntil(ready, 60 * 60));
    app::CMatchHost::InjectText("e");
    Frames(2);
    CHECK(asking());
    app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_B);
    Frames(2);
    CHECK(!asking());
    CHECK(g->RetState() == game::EGameState::SelectingTerritory);
    // Nobody answers: the time runs out, and the turn ends.
    app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_Y);
    Frames(2);
    CHECK(asking());
    CHECK(RunUntil([&] { return g->RetState() != game::EGameState::SelectingTerritory; }, 60 * 40));
    Frames(1);
    CHECK(!asking());
    CHECK(RunUntil([&] { return g->RetCurrentPlayer() == 1; }, 60 * 30));
    CHECK(!asking());
    Shutdown();
}

// docs/DIFFERENCES.md, escape-key, with the key itself: one press goes back or pauses, never both.
TEST(EscapeGoesBackOrPauses) {
    if (!HaveAssets("EscapeGoesBackOrPauses")) return;
    CHECK(Boot());
    app::SMatchSetup setup;
    setup.level = "Q1_Forest_2Player";
    setup.numPlayers = 2;
    setup.fixedOrder = true;
    setup.seed = 99;
    app::CFrontEndHost::RetFrontEnd()->NavigateFirst("GamePlayScene.xur");
    CHECK(app::CMatchHost::Start(setup));
    game::CGame* g = app::CMatchHost::RetGame();
    const auto send = [](bool down) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = SDL_SCANCODE_ESCAPE;
        e.key.key = SDLK_ESCAPE;
        e.key.down = down;
        SDL_PushEvent(&e);  // false without a queue, but the game has seen it
    };
    // Held for a second, longer than the pause menu takes to open.
    const auto escape = [&] {
        send(true);
        Frames(60);
        send(false);
        Frames(60);
    };
    const auto pauseAndResume = [&] {
        escape();
        CHECK_EQ(CurrentScene(), std::string("CPauseScene"));
        escape();
        CHECK_EQ(CurrentScene(), std::string("CGamePlayScene"));
    };
    CHECK(RunUntil([] { return app::CMatchHost::RetHud().promptEndTurn; }, 60 * 60));
    pauseAndResume();
    CHECK(g->RetState() == game::EGameState::SelectingTerritory);

    app::CMatchHost::InjectText("e");
    Frames(2);
    CHECK(app::CMatchHost::RetHud().confirm == ui::EConfirm::EndTurn);
    escape();
    CHECK(app::CMatchHost::RetHud().confirm == ui::EConfirm::None);
    CHECK_EQ(CurrentScene(), std::string("CGamePlayScene"));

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
    const auto click = [](int territory) {
        const ui::SHudTerritory spot = app::CMatchHost::RetHud().territories[static_cast<size_t>(territory)];
        app::CMatchHost::PushPointer(spot.x, spot.y, true, true);
        Frames(60);
    };
    click(from);
    CHECK(g->RetState() == game::EGameState::SelectingTargetTerritory);
    escape();
    CHECK(g->RetState() == game::EGameState::SelectingTerritory);
    CHECK_EQ(CurrentScene(), std::string("CGamePlayScene"));

    // In a quarrel it pauses, and the letters stay.
    click(from);
    click(to);
    CHECK(RunUntil([] { return app::CMatchHost::RetHud().quarrel && app::CMatchHost::RetHud().quarrelPrompts; },
                   60 * 20));
    // The first quarrel may bring a tip, which takes the presses until it is read.
    Frames(60);
    CHECK(RunUntil([] {
        const bool tip = app::CGameGlobals::RetGameHost().RetPlayPal().tip;
        if (tip) app::CMatchHost::InjectButton(XBJam::INPUT_BUTTON_A);
        return !tip;
    }, 60 * 10));
    app::CMatchHost::InjectText(app::CMatchHost::RetHud().rows.at(0).letters.substr(0, 1));
    Frames(2);
    const std::string letters = app::CMatchHost::RetHud().rows.at(1).letters;
    CHECK(!letters.empty());
    pauseAndResume();
    CHECK_EQ(app::CMatchHost::RetHud().rows.at(1).letters, letters);
    Shutdown();
}

// Without a word the clock ends the quarrel after 30.99 seconds; a word on the slots counts.
TEST(QuarrelTimeRunsOut) {
    if (!HaveAssets("QuarrelTimeRunsOut")) return;
    CHECK(Boot());
    CHECK(StartQuarrel(2, [](int, int defender) { return defender == 0; }));
    CHECK_EQ(Quarrel().localSide, 1);
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    const auto words = app::CGameGlobals::RetWordList().RetWordsFromLetters(3.0f, Quarrel().rack, Quarrel().sides[1].troops);
    CHECK(!words.empty());
    SInput in;
    in.typed = words.back();
    app::match::UpdateQuarrel(in, 1.0f / 60);
    // The computer's answer makes the clock run faster, so it is over sooner than that.
    const float time = RunQuarrelTo(EQuarrelState::WaitForAllPlayers);
    CHECK(time > 15.0f && time < 31.0f);
    CHECK_EQ(Quarrel().sides[1].word, words.back());
    CHECK(Quarrel().sides[0].answered);
    Shutdown();
}

// The local player only watches: told to hurry after the first answer, and stopped 1.5 seconds
// after the second one.
TEST(QuarrelOnlookerIsHurried) {
    if (!HaveAssets("QuarrelOnlookerIsHurried")) return;
    CHECK(Boot());
    CHECK(StartQuarrel(4, [](int attacker, int defender) { return attacker != 0 && defender != 0; }));
    CHECK_EQ(Quarrel().onlookerOwner, 0);
    CHECK(RunQuarrelTo(EQuarrelState::Selecting) >= 0.0f);
    SInput none;
    float hurried = -1.0f, stopped = -1.0f;
    while (Quarrel().state == EQuarrelState::Selecting && Quarrel().elapsed < 60.0f) {
        app::match::UpdateQuarrel(none, 1.0f / 60);
        if (hurried < 0.0f && Quarrel().onlookerCall == EOnlookerCall::HurryUp) hurried = Quarrel().elapsed;
        if (stopped < 0.0f && Quarrel().onlookerCall == EOnlookerCall::TimeUp) stopped = Quarrel().elapsed;
    }
    CHECK(hurried >= 10.0f && hurried <= 12.1f);  // the defender answers after 10 to 12 seconds
    CHECK(stopped >= 15.0f && stopped <= 17.1f);  // the attacker after 15 to 17
    CHECK(Quarrel().onlookerDone);
    CHECK(std::fabs(Quarrel().elapsed - (stopped + 1.5f)) < 0.1f);
    CHECK(RunQuarrelTo(EQuarrelState::ShowWinner) >= 0.0f);
    // The review at the end of the match knows both words and who won.
    using E = game::EReviewStat;
    const game::CPlayerData& data = app::CMatchHost::RetGame()->RetMap().RetPlayerData();
    int won = 0;
    for (const auto& side : Quarrel().sides) {
        CHECK_EQ(data.RetBestWord(side.owner), side.word);
        CHECK(data.RetGameReviewStat(E::AverageAnswerTime, side.owner) >= 1000);
        won += data.RetGameReviewStat(E::QuarrelsWon, side.owner);
    }
    CHECK_EQ(won, Quarrel().sides[0].word.empty() || Quarrel().sides[1].word.empty() ? 0 : 1);
    CHECK(RunQuarrelTo(EQuarrelState::ZoomOutTransfer) >= 0.0f || Quarrel().result.bNoWords);
    Shutdown();
}

// CSpeechBubble 0x821ebdf0: a better word makes a bigger bubble, further towards its side.
TEST(SpeechBubbleSizeAndPlaceFollowTheScore) {
    const app::SSpeechLayout none = app::RetSpeechLayout(0, false);
    CHECK(std::fabs(none.scale - 0.3f) < 0.001f);
    CHECK(std::fabs(none.anchor.x - 864.0f) < 0.01f);
    CHECK(std::fabs(none.anchor.y - 423.0f) < 0.01f);
    // Both stop growing at 18 points.
    const app::SSpeechLayout best = app::RetSpeechLayout(25, true);
    CHECK(std::fabs(best.scale - 1.08f) < 0.001f);
    CHECK(std::fabs(best.anchor.x - (522.0f - 172.0f * 0.7f * 1.6666667f)) < 0.01f);
    CHECK(std::fabs(best.anchor.y - (238.0f - 28.0f * 0.7f * 1.6666667f)) < 0.01f);
}
