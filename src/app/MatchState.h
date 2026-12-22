#pragma once
// The state of the running match that the src/app match files share. Private to them:
// everything else goes through CMatchHost.
//
//   MatchHost       the CGame state machine pump, start and stop
//   MatchTurn       the local player's turn on the map
//   MatchInput      pad, keyboard and mouse
//   MatchCeremony   the Ceremony_* scripts between states
//   MatchMap        territories on screen, raised tiles, selector arrow
//   MatchAvatars    the avatar rings
//   QuarrelScreen   the quarrel's states, word entry and result
//   QuarrelCeremony result bubbles, banner and info bar
//
// Which piece of the remaining decomp work owns each file is listed in quarrel-game
// docs/decomp-status.md. Keep new state in the file that uses it.
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/MatchHost.h"
#include "app/QuarrelScreen.h"
#include "game/ArtificialController.h"
#include "game/ArtificialTurn.h"
#include "game/PlayerHuman.h"
#include "input/GameInput.h"
#include "ui/CeremonyHud.h"
#include "ui/MatchHud.h"

namespace app::match {

enum class ESelect { Source, Target, Transfer };

struct SHost {
    bool active = false;
    EMatchPhase phase = EMatchPhase::None;
    SMatchSetup setup;
    std::unique_ptr<game::CArtificialController> ai;
    std::unique_ptr<game::CArtificialController> autoAi;  // plays the local owner in autoplay
    std::unique_ptr<game::IGameController> controller;
    std::unique_ptr<ui::CMatchHud> hud;
    int cameraKey = -1;  // FollowSelection: last camera shot asked for
    std::unique_ptr<ui::CCeremonyHud> fx;  // quarrel ceremony presentation (DECOMP-88)
    std::vector<std::string> ceremonyQueue;  // ceremonies waiting for the running one
    ui::SHudModel model;
    bool autoplay = false;
    float pacing = 1.0f;
    int matchesFinished = 0;

    int assembleThread = -1;
    int ceremonyThread = -1;
    std::string orderText;  // the who-goes-first result while its ceremony runs
    float ceremonyWait = 0.0f;
    float delay = 0.0f;
    float clock = 0.0f;      // match time since the last CGame::Update
    bool pausedLastFrame = false;
    int inputHold = 0;       // frames to ignore input after a menu closes
    bool playAgainOpened = false;

    // Local player's turn.
    ESelect select = ESelect::Source;
    game::CPlayerHuman human;
    int cursor = -1;  // CMap +0x2c: the computer players move the same selector
    bool cursorByMouse = false;
    int source = -1;
    int target = -1;
    int transferCount = 1;
    std::optional<game::SPlayerMove> pendingMove;
    float autoDelay = 0.0f;
    game::SPlayerMove autoMove;
    // A computer player's turn: its move is chosen first, shown, then carried out.
    game::CArtificialTurn aiTurn;
    std::optional<game::SPlayerMove> aiMove;
    // The move CGame took (map +0x34 / +0x30) and its sides' owners.
    int moveFrom = -1, moveTo = -1;
    int moveAttacker = -1, moveDefender = -1;

    SQuarrelUi quarrel;
    SLastQuarrel last;
    std::vector<XBJam::EInputButton> injected;
    std::string injectedText;
    // Mouse state from CFrontEndHost (PushPointer).
    bool pointerMoved = false, pointerClicked = false;
    float pointerX = 0.0f, pointerY = 0.0f;
};

SHost& H();
game::CGame* Game();
bool IsLocal(int owner);

}  // namespace app::match
