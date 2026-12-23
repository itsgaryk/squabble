#pragma once
// The players' badges: the ring, portrait, name and spoils meter of each player, which move about
// in the ceremonies (Game.StartAvatarAction 0x821875d8) and with the states of the match and the
// quarrel (0x82176550).
#include "game/Game.h"
#include "ui/HudModel.h"

namespace app::match {

// Where a badge goes, by the original's numbers.
namespace badge {
constexpr int kCircling = 4;       // round the middle, in the ceremony of the order of play
constexpr int kLanding = 5, kLandingQuick = 6;  // from there to the corner
constexpr int kTurnStart = 7;      // the player on this machine has the turn: up in the middle
constexpr int kFighterTopLeft = 8, kFighterLocal = 9, kFighterOther = 10;
constexpr int kLeaveSideways = 0xb;
constexpr int kLeave = 0xd;        // off the player's own side
constexpr int kLeaveLeft = 0xe;
constexpr int kHome = 0xf;         // the corner of the order of play
constexpr int kReview = 0x10;      // and the next three: beside the rows of the match review
constexpr int kWinner = 0x14;      // large in the middle, with a star glow
constexpr int kGlowGrows = 0x15;
constexpr int kLocalLost = 0x16;   // large in the middle
constexpr int kStay = 0x17;
constexpr int kOnlooker = 0x18;    // in from the left to the bottom corner
constexpr int kFaceOffLeft = 0x19, kFaceOffRight = 0x1a;
constexpr int kSuddenDeathRow = 0x1b;  // and the next three: down the left side
constexpr int kPlacing = 0x1f;     // and the next three: down the middle
constexpr int kAfterReview = 0x23;  // and the next three: a row under the menu for another match
constexpr int kGameWinner = 0x27;
constexpr int kWinnerHome = 0x28;
constexpr int kWipedOut = 0x29;
}  // namespace badge

void SetBadge(int owner, int state);
void SetAllBadges(int state);
void SetBadgeName(int owner, bool visible);
// 0x82174d38: the badge flares up in the player's colour again and again for two seconds.
void FlareBadge(int owner);
// The stars behind a badge turn for the giant killer (0x821d55d0).
void SpinBadgeGlow(int owner);
// 0x82176120: a beaten player's badge turns grey.
void GreyBadge(int owner);
// The badges' part of a change of the match's state (CGame::EnterState and ExitCurrentState).
void MoveBadgesForState(game::EGameState prev, game::EGameState next);
void ForgetBadges();  // the match and its effects are gone

void UpdateAvatars(float dt);
// What shines behind the badges, which the online pause menu hides with them.
void ShowBadgeLights(bool shown);
void BuildAvatarHud(ui::SHudModel& m);

}  // namespace app::match
