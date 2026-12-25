#pragma once
// The state of the running match that the src/app match files share. Private to them:
// everything else goes through CMatchHost.
//
//   MatchHost       the CGame state machine pump, start and stop
//   MatchTurn       the local player's turn on the map
//   OnlineMatch     what the referee of an online match decides instead
//   MatchInput      pad, keyboard and mouse
//   MatchConfirm    the box that asks before End Turn and Concede
//   MatchCeremony   the Ceremony_* scripts between states
//   MatchMap        territories on screen, raised tiles, selector arrow
//   MatchAvatars    the players' badges: where they go
//   BadgeExtras     and their meters, texts and trails
//   MatchChests     the spoils that fly to a badge
//   LevelPanel      the badge of a cup or challenge level
//   QuarrelScreen   the quarrel's states, word entry and result
//   QuarrelCeremony info bar, deaths and badges
//
// Which piece of the remaining decomp work owns each file is listed in quarrel-game
// docs/decomp-status.md. Keep new state in the file that uses it.
#include <array>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "app/MatchHost.h"
#include "app/QuarrelScreen.h"
#include "audio/GameSounds.h"
#include "game/ArtificialController.h"
#include "game/ArtificialTurn.h"
#include "game/PlayerHuman.h"
#include "input/GameInput.h"
#include "online/Feed.h"
#include "ui/CeremonyHud.h"
#include "ui/MatchHud.h"

namespace app::match {

struct SHost {
    bool active = false;
    EMatchPhase phase = EMatchPhase::None;
    SMatchSetup setup;
    std::unique_ptr<game::CArtificialController> ai;
    std::unique_ptr<game::CArtificialController> autoAi;  // plays the local owner in autoplay
    std::unique_ptr<game::IGameController> controller;
    std::unique_ptr<ui::CMatchHud> hud;
    int cameraKey = -1;  // FollowSelection: last camera shot asked for
    float focusHeight = 0.0f;  // of the territory the camera last looked at (camera +0x1d8)
    bool focused = false;
    std::unique_ptr<ui::CCeremonyHud> fx;  // quarrel ceremony presentation (DECOMP-88)
    std::vector<std::string> ceremonyQueue;  // ceremonies waiting for the running one
    ui::SHudModel model;
    ui::EConfirm confirm = ui::EConfirm::None;  // read it with RetConfirm (MatchConfirm.h)
    bool autoplay = false;
    float pacing = 1.0f;
    int matchesFinished = 0;

    int ceremonyThread = -1;
    float ceremonyWait = 0.0f;
    int tutorialThread = -1;  // Tutorial_Script
    float delay = 0.0f;
    int badgesToLand = 0;    // after the battle for the order of play
    float nextLanding = 0.0f;
    std::array<int, 4> lastOrder = {-1, -1, -1, -1};  // 0x827e4208: the match before
    float clock = 0.0f;      // match time since the last CGame::Update
    bool pausedLastFrame = false;  // 0x8284b6b4
    int inputHold = 0;       // frames to ignore input after a menu closes
    bool playAgainOpened = false;
    float playAgainTime = 0.0f;  // since then

    // Local player's turn.
    game::CPlayerHuman human;
    int cursor = -1;  // CMap +0x2c: the computer players move the same selector
    bool cursorByMouse = false;
    int source = -1;
    int target = -1;
    int troopsMoved = 0;  // by the transfer in progress (+0x25c less the squad's troops)
    int reselect = -1;    // the squad to select next, clicked while choosing a target
    std::optional<game::SPlayerMove> pendingMove;  // the current player's decision for CGame
    audio::CTimerSounds turnTimer;     // +0x2b0: the time left for the next move
    float autoDelay = 0.0f;
    game::SPlayerMove autoMove;
    // A computer player's turn: its move is chosen first, shown, then carried out.
    game::CArtificialTurn aiTurn;
    std::optional<game::SPlayerMove> aiMove;
    std::deque<int> aiLooks;  // squads the selector still visits before aiMove
    bool aiMoveWaits = false;  // aiMove is decided and comes after the visits
    // The move CGame took (map +0x34 / +0x30) and its sides' owners.
    int moveFrom = -1, moveTo = -1;
    int moveAttacker = -1, moveDefender = -1;

    // An online match (OnlineMatch.h); null in a local one.
    std::shared_ptr<online::CFeed> feed;
    std::optional<game::SPlayerMove> askedMove;  // the local player's, with the referee
    float askedPause = 0.0f;                     // how long the answer may still take
    float waited = 0.0f;                         // for somebody without a connection
    bool pausedOnline = false;                   // the pause has its menu
    bool clockTold = false;                      // the referee has started the clock for this move
    bool turnTimeUp = false;                     // ... whose turn is over as soon as the map is free
    std::vector<game::SSuddenDeathEntry> lastWords;

    SQuarrelUi quarrel;
    SLastQuarrel last;
    bool countPrisoners = false;  // the people of a quarrel the local player fought are about to move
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
