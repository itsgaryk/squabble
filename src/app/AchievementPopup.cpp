#include "app/AchievementPopup.h"

#include <memory>
#include <string>

#include "app/Achievements.h"
#include "app/GameGlobals.h"
#include "app/PlayerProfile.h"
#include "app/Popup.h"
#include "engine/Debug.h"

namespace app {
namespace {

std::unique_ptr<CPopup> gPopup;

}  // namespace

void UpdateAchievementPopup(float dt) {
    if (gPopup && !gPopup->Update(dt)) gPopup.reset();
    XBJam::CRenderManager* rm = CGameGlobals::RetRenderManager();
    if (gPopup || !rm || !CGameGlobals::RetMenuFont()) return;
    const int id = CPlayerProfile::RetAchievements().TakeUnlocked();
    if (id == 0) return;
    const ui::SAchievement achievement = CPlayerProfile::RetAchievements().RetInfo(static_cast<EAchievement>(id));
    gPopup = std::make_unique<CPopup>(*rm, CGameGlobals::RetGameText().get("Achievement_Unlocked"), achievement.name,
                                      achievement.picture);
    XBJam::Debug_SetChannel("Achievements");
    XBJam::Debug_Printf("Earned achievement %d", id);
    // One of the original's twelve cues for this, which nothing in it plays.
    CGameGlobals::PlaySound(std::string("Achievement_Unlocked_") + (id < 10 ? "0" : "") + std::to_string(id));
}

void DestroyAchievementPopup() { gPopup.reset(); }

}  // namespace app
