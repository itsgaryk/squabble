#pragma once
// The map part of the HUD: the five button prompts CGame::CGame (0x8218bbe8) creates and
// 0x8218daa8 moves, the white arrows for choosing a target and for a transfer, and the banner
// that says whose turn it is.
#include <array>
#include <string>
#include <vector>

#include "ui/HudModel.h"
#include "ui/SlidingPrompt.h"

namespace XBJam {
class CBitmapText;
class CSprite;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

class CMapHud {
public:
    explicit CMapHud(CHudCanvas& canvas);
    void Sync(const SHudModel& m, float dt);

private:
    struct SPrompt {
        XBJam::CBitmapText* text;
        CSlidingPrompt motion;
    };

    void SyncPrompts(const SHudModel& m, bool map, float dt);
    void SyncEndTurn(const SHudModel& m, float dt);
    void SyncTargetArrows(const SHudModel& m, bool map, float dt);    // 0x82189050
    void SyncTransferArrows(const SHudModel& m, bool map, float dt);  // 0x821892b0

    CHudCanvas& mCanvas;
    SPrompt mTransfer, mSelect, mDeselect, mEndTurn, mSuddenDeath;  // +0x34, 0x44 bytes each
    std::string mSelectText, mConfirmText, mDeselectText, mCancelText;
    bool mbTransferText = false;
    bool mbCentred = false;
    bool mbPulseLarge = true;    // +0x194
    float mfPulseTime = 0.2f;    // +0x198
    XBJam::CBitmapText* mpReinforce;                  // +0x190
    XBJam::CBitmapText* mpBanner;
    std::array<XBJam::CSprite*, 16> mapTargetArrows;  // +0x320
    float mfTargetTime = 0.0f;                        // +0x364
    XBJam::CSprite* mpTransferUp;                     // +0x314
    XBJam::CSprite* mpTransferDown;                   // +0x318
    float mfTransferTime = 0.0f;                      // +0x31c
};

}  // namespace ui
