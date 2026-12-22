#pragma once
// What the quarrel's ceremonies show over the screen: the result bubbles, the winner
// banner, the points popup and the bottom info bar with the word definitions. Draws
// through ui::CCeremonyHud.
#include <vector>

#include "ui/HudModel.h"

namespace app::match {

// Every frame, paused or not: takes the effects the Quarrel.* script calls queued.
void UpdateCeremonyFx(const std::vector<ui::SHudTerritory>& screen, float dt);
// The local onlooker's points and comment, once the quarrel is resolved.
void PopNonQuarrelingPoints();

void UpdateLightRays();  // every frame of a match
void ForgetLightRays();

}  // namespace app::match
