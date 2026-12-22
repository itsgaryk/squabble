#pragma once
// The troop flags stand in the 3D world (CLevelView, 0x821ef970). This HUD part draws nothing
// any more; it stays until the match HUD (ui/MatchHud.h) stops calling it.
#include "ui/HudModel.h"

namespace ui {

class CHudCanvas;

class CTerritoryFlags {
public:
    explicit CTerritoryFlags(CHudCanvas&) {}
    void Sync(const SHudModel&, float /*time*/) {}
};

}  // namespace ui
