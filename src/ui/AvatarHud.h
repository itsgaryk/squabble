#pragma once
// The players' badges (CAvatar, created by 0x82178980): a disc in the player's colour, the
// player's unit portrait in place of the Xbox avatar (DECOMP-110), a ring, the spoils meter
// round it (DECOMP-142), the name above and the backup troops below. app/MatchAvatars moves
// them.
#include <array>
#include <string>
#include <vector>

#include "ui/HudModel.h"

namespace XBJam {
class CBitmapText;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

// The images that make up a unit type's portrait (ELittleSkin index, Alien .. Valkyrie).
struct SPortrait {
    std::string texture, head, face;
};
SPortrait RetPortrait(int skin);

// The part of the meter's ring that is left out, in radians clockwise from its top, when it is
// `full` (0..1). A gap at the bottom always stays, behind the backup troops.
struct SMeterGap {
    float from, to;
};
SMeterGap RetMeterGap(float full);

class CAvatarHud {
public:
    explicit CAvatarHud(CHudCanvas& canvas);
    void Sync(const SHudModel& m);

private:
    // One picture of a badge: the badge itself, or a copy it leaves behind as it flies.
    struct SPicture {
        XBJam::CRenderTree* group = nullptr;
        XBJam::CSprite* disc = nullptr;   // +0xa8
        XBJam::CSprite* head = nullptr;   // +0xbc: the skin's blank head with its normal face
        XBJam::CSprite* face = nullptr;
        XBJam::CSprite* ring = nullptr;   // +0xd0
        XBJam::CSprite* shine = nullptr;  // +0xe4
        XBJam::CBitmapText* name = nullptr;  // +0x14c
        int skin = -1;
    };
    struct SBadge {
        std::array<SPicture, 5> pictures;  // +0x94
        XBJam::CSprite* meter = nullptr;   // +0x178
        XBJam::CRenderTree* powerup = nullptr;  // +0x17c
        XBJam::CSprite* back = nullptr;    // +0x180
        XBJam::CSprite* unit = nullptr;    // +0x184
        XBJam::CSprite* used = nullptr;    // +0x188
        XBJam::CSprite* burst = nullptr;   // +0x18c
        XBJam::CBitmapText* number = nullptr;  // +0x190
    };
    void MakePicture(SPicture& p, int copy);
    void SyncPicture(SPicture& p, const SHudAvatar& a, float alpha);
    void SyncPowerup(SBadge& b, const SHudAvatar& a);

    CHudCanvas& mCanvas;
    XBJam::CTexture* mpGeneral;
    XBJam::CTexture* mpHud;
    std::array<SBadge, 4> mBadges;
};

}  // namespace ui
