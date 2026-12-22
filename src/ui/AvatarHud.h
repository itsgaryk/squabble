#pragma once
// The players' avatar rings: the player's unit portrait in place of the Xbox avatar
// (DECOMP-110), the spoils meter behind the ring (DECOMP-142) and the name.
#include <string>
#include <vector>

#include "ui/HudModel.h"

namespace XBJam {
class CBitmapText;
class CSprite;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

// The images that make up a unit type's portrait (ELittleSkin index, Alien .. Valkyrie).
struct SPortrait {
    std::string texture, head, face;
};
SPortrait RetPortrait(int skin);

class CAvatarHud {
public:
    explicit CAvatarHud(CHudCanvas& canvas);
    void Sync(const SHudModel& m);

private:
    CHudCanvas& mCanvas;
    std::vector<XBJam::CSprite*> mAvatarRings;
    std::vector<XBJam::CBitmapText*> mAvatarNames;
    // Unit portrait inside each ring: the skin's blank head with its normal face.
    std::vector<XBJam::CSprite*> mAvatarHeads, mAvatarFaces;
    std::vector<int> mAvatarPortraitSkin;
    // Spoils meter: a wedge behind the ring, as wide as the meter is full.
    std::vector<XBJam::CSprite*> mAvatarMeter;
};

}  // namespace ui
