#pragma once
// The players' avatar rings during the ceremonies (Game.StartAvatarAction 0x821875d8).
#include "ui/HudModel.h"

namespace app::match {

void UpdateAvatars(float dt);
void BuildAvatarHud(ui::SHudModel& m);

}  // namespace app::match
