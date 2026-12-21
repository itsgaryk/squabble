#pragma once
// A running match: drives game::CGame (CGame::Update 0x82193608 /
// EnterState 0x8218e4a8) one state at a time each frame, the way the
// original's CGame::Update ran inside CGlobals::Update, and puts the HUD and
// the quarrel screen in front of the local player.
//
//  * The local player's decisions come from the pads through the game input
//    gate (XBJam::CGameInput 0x8284aa58), as CPlayerHuman read them: select a
//    squad, pick a target, attack or transfer troops, end the turn. The
//    computer opponents are game::CArtificialController.
//  * States wait for their ceremony scripts (Ceremony_StartTurn,
//    Ceremony_StartYourTurn, Ceremony_EndTurn, the quarrel result
//    ceremonies) the way the original polled RetIsThreadRunning.
//  * Quarrels with the local player in them open the quarrel screen
//    (CQuarrel's state machine, reported through
//    script::CQuarrelHost::EnterQuarrelState for the tutorial latch).
//  * Start opens PauseScene. The front-end flags (ui::SFrontEndState: quit
//    0x821395c8, restart 0x82139608, quit to menu 0x82139628, new match
//    0x8284b6e0) are applied each frame. PlayAgainScene opens at the end.
//
// Squabble differences, all marked in the code: the selector jumps between
// territories with the d-pad or left stick instead of the original's
// free-moving arrow, and transfers pick their size with the d-pad before
// Y confirms (the original moved troops one at a time with the right stick).
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "engine/Managers.h"
#include "game/AIData.h"
#include "game/Game.h"
#include "ui/MatchHud.h"

namespace app {

struct SMatchSetup {
    std::string level = "Q1_Forest_2Player";  // Levels/<level>.json
    int numPlayers = 2;
    int localOwner = 0;                       // -1: computer players only
    // Persona (AIData list index, game::kPersona*) of each computer owner.
    std::array<int, 4> personas = {game::kPersonaGood, game::kPersonaBad, game::kPersonaImpulsive,
                                   game::kPersonaGood};
    bool timer = true;          // quarrels against the clock (TimerSelectScene)
    bool assemble = true;       // start with Ceremony_LevelAssemble
    bool ceremonies = true;     // run the Ceremony_* scripts between states
    bool skipWhoGoesFirst = false;
    bool shuffleOrder = false;  // decide the order of play automatically (Quick Play: no word quarrel)
    std::uint32_t seed = 0;     // 0: keep the shared generator's state
};

enum class EMatchPhase { None, Assembling, Playing, PlayAgain, Over };

class CMatchHost {
public:
    // Loads the level and starts the match (the GameConnectScene ->
    // LoadingScene -> GamePlayScene path of the console).
    static bool Start(const SMatchSetup& setup);
    static void Stop();
    // Stop and release the HUD (CGlobals shutdown, before the renderer goes).
    static void Shutdown();
    // Every frame (CGlobals::Update, after the entities).
    static void Update(float dt);

    static bool RetActive();
    static EMatchPhase RetPhase();
    static const SMatchSetup& RetSetup();
    static game::CGame* RetGame();
    static int RetLocalOwner();
    static int RetTransferSize();   // Game.RetTransferSize (0x821bb738)
    static std::string RetPlayerName(int owner);
    static const ui::SHudModel& RetHud();
    // Matches finished since start-up (tests).
    static int RetMatchesFinished();

    // Scripted input (tests, --press): a pad button press as if pad 0 had
    // pressed it this frame, and letters as typed on a keyboard.
    static void InjectButton(XBJam::EInputButton button);
    static void InjectText(std::string_view letters);
    // Mouse (squabble addition), logical 1280x720 coordinates; click = left button.
    static void PushPointer(float x, float y, bool moved, bool click);
    // Let the computer play the local player's turns and words through the
    // same input path (end-to-end tests, attract mode).
    static void SetAutoplay(bool autoplay);
    // Speeds the match up: every wait (ceremonies excepted) is scaled.
    static void SetPacing(float scale);
};

// Pure helpers (tested without a match).
namespace match {
// The territory the selector moves to from `from` in screen direction
// (dx, dy): the nearest visible one within 60 degrees of the direction,
// else -1.
int NextTerritoryInDirection(const std::vector<ui::SHudTerritory>& territories, int from, float dx, float dy);
// Troops a transfer from iFrom to iTo may move (CMap::TransferTroop needs
// 2+ troops in the source and 7 or fewer in the target).
int MaxTransfer(int fromTroops, int toTroops);
}  // namespace match

}  // namespace app
