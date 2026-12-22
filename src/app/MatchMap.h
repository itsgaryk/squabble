#pragma once
// The map in a running match: where each territory is on screen, the raised
// territories of the current player and the selector arrow.
#include <vector>

#include "render/RenderMath.h"
#include "ui/HudModel.h"

namespace app::match {

std::vector<ui::SHudTerritory> TerritoriesOnScreen();
// A territory's home position in the 3D world.
XBJam::Vec3 TerritoryWorld(int index);
// Where `from` meets `to`, on `from`'s side of the border and as high as it is raised now.
XBJam::Vec3 BorderPoint(int from, int to);
void UpdateMapPresentation(float dt);
// The player tried to pick a territory that cannot be: it shakes (0x821bb3c0).
void RefuseTerritory(int territory);

}  // namespace app::match
