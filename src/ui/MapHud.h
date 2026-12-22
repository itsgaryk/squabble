#pragma once
// The map part of the HUD: the button prompts CGame::CGame (0x8218bbe8) creates, the
// selection rings, the transfer count and the banner that says whose turn it is.
#include <map>

#include "render/RenderMath.h"
#include "ui/HudModel.h"

namespace XBJam {
class CBitmapText;
class CSprite;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

class CMapHud {
public:
    explicit CMapHud(CHudCanvas& canvas);
    // `time` is the HUD's running time, for the pulses.
    void Sync(const SHudModel& m, float time, float dt);

private:
    void SlidePrompt(XBJam::CBitmapText* t, float y, bool visible, float dt);

    CHudCanvas& mCanvas;
    std::map<XBJam::CBitmapText*, float> mSlide;
    int mCursorTerritory = -1;
    float mCursorHopT = 1.0f;
    XBJam::Vec2 mCursorFrom{0, 0}, mCursorPos{0, 0};
    XBJam::CSprite* mpCursor = nullptr;
    XBJam::CSprite* mpSource = nullptr;
    XBJam::CSprite* mpTarget = nullptr;
    XBJam::CBitmapText* mpSelect = nullptr;
    XBJam::CBitmapText* mpDeselect = nullptr;
    XBJam::CBitmapText* mpEndTurn = nullptr;
    XBJam::CBitmapText* mpTransfer = nullptr;
    XBJam::CBitmapText* mpTransferConfirm = nullptr;
    XBJam::CBitmapText* mpTransferCancel = nullptr;
    XBJam::CBitmapText* mpSuddenDeath = nullptr;
    XBJam::CBitmapText* mpBanner = nullptr;
    XBJam::CBitmapText* mpTransferCount = nullptr;
};

}  // namespace ui
