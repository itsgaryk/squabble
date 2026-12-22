#pragma once
// The troop count flags that stand on the territories (DECOMP-144): a pole with a small
// white flag. The original draws them as part of CTerritory.
#include <vector>

#include "ui/HudModel.h"

namespace XBJam {
class CBitmapText;
class CSprite;
}  // namespace XBJam

namespace XBJam {
class CTexture;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

class CTerritoryFlags {
public:
    explicit CTerritoryFlags(CHudCanvas& canvas);
    // `time` is the HUD's running time, for the flashing.
    void Sync(const SHudModel& m, float time);

private:
    struct SMarker {
        XBJam::CSprite* pole = nullptr;
        XBJam::CSprite* flag = nullptr;
        XBJam::CBitmapText* count = nullptr;
    };
    CHudCanvas& mCanvas;
    XBJam::CTexture* mpGeneral;
    std::vector<SMarker> mMarkers;
};

}  // namespace ui
