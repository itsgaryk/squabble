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
//  * States wait for their ceremony scripts (0x8218ccf0) the way the
//    original polled RetIsThreadRunning.
//  * Quarrels with the local player in them open the quarrel screen
//    (CQuarrel's state machine, reported through
//    script::CQuarrelHost::EnterQuarrelState for the tutorial latch).
//  * Start opens PauseScene. The front-end flags (ui::SFrontEndState: quit
//    0x821395c8, restart 0x82139608, quit to menu 0x82139628, new match
//    0x8284b6e0) are applied each frame. PlayAgainScene opens at the end.
//
// The selecting states, their transfers and the move clock are in MatchTurn; the
// ceremony each state starts is in MatchCeremony.
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "engine/Managers.h"
#include "game/AIData.h"
#include "game/Game.h"
#include "game/MapCursor.h"
#include "ui/HudModel.h"

namespace online {
class CFeed;
}

namespace app {

struct SMatchSetup {
    std::string level = "Q1_Forest_2Player";  // Levels/<level>.json
    int numPlayers = 2;
    int localOwner = 0;                       // -1: computer players only
    // Persona (AIData list index, game::kPersona*) of each computer owner.
    std::array<int, 4> personas = {game::kPersonaGood, game::kPersonaBad, game::kPersonaImpulsive,
                                   game::kPersonaGood};
    bool timer = true;          // 0x8284b5c1: moves and quarrels against the clock (TimerSelectScene)
    bool ceremonies = true;     // run the Ceremony_* scripts between states
    bool fixedOrder = false;    // owners play in seat order (tests); else CGame decides, as in the original
    bool battleForOrder = false;  // game::SGameOptions
    bool tutorial = false;      // match type 8: Tutorial_Script leads the match (0x821a2ff0)
    std::uint32_t seed = 0;     // 0: keep the shared generator's state
    // An online match (StartOnline): its referee has settled these.
    std::array<bool, 4> people = {};      // who else is a person
    std::array<std::string, 4> names;     // the people's
    std::vector<int> positions, order;    // empty: drawn
    std::uint32_t looks = 0;              // CGameGlobals::SetNextLooks
};

enum class EMatchPhase { None, Playing, PlayAgain, Over };

class CMatchHost {
public:
    // Loads the level and starts the match (the GameConnectScene ->
    // LoadingScene -> GamePlayScene path of the console).
    static bool Start(const SMatchSetup& setup);
    // An online match, which `feed` brings. Its first event has to be there.
    static bool StartOnline(std::shared_ptr<online::CFeed> feed);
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
    static int RetTransferSize();   // Game.RetTransferSize (0x8218ab98)
    static std::string RetPlayerName(int owner);
    static int RetPersona(int owner);  // AIData list index; -1 for a human
    static const ui::SHudModel& RetHud();
    static std::string RetInfoTitle();  // the line on the info bar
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

private:
    static bool StartMatch(const SMatchSetup& setup);
};

namespace match {
// Where the territories stand and where the current player's selector may stop now.
std::vector<game::STerritorySpot> RetSelectorSpots();
}  // namespace match

}  // namespace app
