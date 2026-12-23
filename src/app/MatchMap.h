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
// How far the two flags of a quarrel stand from the squads' join points `first` (the squad the
// camera sees from behind its back) and `second`: beside the rows, at the same end of both.
XBJam::Vec3 QuarrelFlagOffset(XBJam::Vec3 first, XBJam::Vec3 second);
void UpdateMapPresentation(float dt);
// The player tried to pick a territory that cannot be: it shakes (0x821bb3c0).
void RefuseTerritory(int territory);

}  // namespace app::match
