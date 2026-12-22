#pragma once
// The local player's turn on the map (CPlayerHuman): the selector, choosing a squad
// and a target, transfers, ending the turn, and autoplay through the same input.
#include <vector>

#include "app/MatchInput.h"
#include "ui/HudModel.h"

namespace app::match {

void ResetSelection();
void HandleSelect(SInput& in, const std::vector<ui::SHudTerritory>& screen, float dt);

}  // namespace app::match
