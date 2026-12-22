#pragma once
// What a player's badge has besides its place (CAvatar): the spoils meter and the backup troops,
// the texts beside it, the copies and sparkles that a flying badge leaves behind, and the calls
// for its place in the order of play. app/MatchAvatars moves the badge and runs these.
#include "render/RenderMath.h"
#include "ui/HudModel.h"

namespace app::match {

// Where the badge is and how it goes.
struct SBadgeMotion {
    XBJam::Vec2 position{0, 0};
    float scale = 1.0f;
    bool trail = false;     // it leaves copies behind
    bool sparkles = false;
    bool white = false;     // the sparkles, in the ceremony of the order of play
    bool quiet = false;     // no word about a backup troop earned: the winner of the game is shown
};

void UpdateBadgeExtras(int owner, const SBadgeMotion& motion, float dt);
void FillBadgeExtras(int owner, ui::SHudAvatar& avatar);
void ForgetBadgeExtras();

// 0x82174908: the picture and the number of the backup troops.
void ShowBadgePowerups(int owner, bool visible);
// 0x82177e78: a backup troop was called in the quarrel.
void CallBadgePowerup(int owner);
// The badge moves on: the text beside it goes.
void HideBadgeText(int owner);

// 0x821736b0 and 0x821779a0: the badge has landed in its corner, and its place is called.
void CallOrder(int slot);
// The badge arrived in its row of the final placing; `place` 0 is the winner's.
void CallPlacing(int place);

// ---- the spoils that come in coins (app/MatchChests) ----
// The meter leaves out this many of the spoils that the player gets next.
void OweSpoils(int owner, int coins);
void AddCoin(int owner);         // 0x82173878: one arrived
void SettleSpoils(int owner);    // no more will come
bool RetMetersMoving();          // 0x82173928, of anyone
XBJam::Vec2 RetCoinTarget(int owner);  // 0x821735b8

}  // namespace app::match
