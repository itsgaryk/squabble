// The pop-up that says an achievement has been earned: at the top of the screen, over whatever
// is there. The console drew its own (KEEP(offline-achievements), Achievements.h).
#pragma once

namespace app {

// Every frame, from CFrontEndHost::Update. Shows those of CPlayerProfile::RetAchievements that
// have just been earned, one after the other.
void UpdateAchievementPopup(float dt);
void DestroyAchievementPopup();

}  // namespace app
