#pragma once
// The in-match HUD: what the original draws in its game 2D tree
// (0x821f35d8) while a match runs, outside the XUI scenes.
//
//  * CGame::CGame (0x8218bbe8) creates the button prompts as bitmap texts
//    (scale 0.35 at depth 40, left-centre aligned, created off screen at
//    x = -350): GameOption_Transfer (y 315), GameOption_Map_Select,
//    GameOption_Map_Deselect (y 350), GameOption_Map_EndTurn (y 385) and
//    GameOption_SuddenDeath (y 390, scale 0.25). The update at 0x8218daa8
//    shows them only on the local player's turn; the End Turn prompt moves
//    to the screen centre (640, 360) and pulses when nothing is left to do.
//    It also creates the darkening sheet (General frame 177, 1280x720,
//    depth 34) that Game.DarkenTo fades.
//  * CQuarrel draws the rack of letter cards (Textures/Cards.xbjampack)
//    and its prompts GameOption_Quarrel_* (0x821d86f4..0x821d8a34).
//  * CTimer (Reset 0x821c4538): 30.99 s, slides in to (656, 97) from
//    (656, -208) over 0.45 s; cues Timer_Countdown, Timer_Warning,
//    Timer_Panic.
//
// The HUD is a view: the app fills an SHudModel each frame and Sync makes
// the render objects match it. Without a render manager (headless) the
// model is kept and nothing is created.
//
// Squabble differences: territory markers (owner dot with the troop count,
// selection rings from Textures/HUD.xbjampack) stand in for the original's
// 3D territory highlight and free-moving cursor arrow; positions of the
// prompts after their slide-in are not recovered yet (x = 50 is used).
//
// Each part has its own file: MapHud, TerritoryFlags, QuarrelHud, CardRows, HudTimer,
// AvatarHud. This class creates them in drawing order and keeps what is left: the
// darkening sheet, the play pal's tip and the centre text.
#include <memory>

#include "ui/AvatarHud.h"
#include "ui/CardRows.h"
#include "ui/HudCanvas.h"
#include "ui/HudModel.h"
#include "ui/HudTimer.h"
#include "ui/MapHud.h"
#include "ui/QuarrelHud.h"
#include "ui/TerritoryFlags.h"

namespace ui {

class IFrontEndServices;

class CMatchHud {
public:
    CMatchHud(IFrontEndServices& services, XBJam::CRenderManager* renderManager);
    ~CMatchHud();
    CMatchHud(const CMatchHud&) = delete;
    CMatchHud& operator=(const CMatchHud&) = delete;

    void Sync(const SHudModel& model, float dt);
    void Hide();
    const SHudModel& RetModel() const { return mModel; }

private:
    // The render objects; null when headless.
    struct SParts {
        SParts(IFrontEndServices& services, XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree);
        CHudCanvas canvas;
        XBJam::CSprite* pDarken;
        CMapHud map;
        CTerritoryFlags flags;
        CQuarrelHud quarrel;
        CHudTimer timer;
        CCardRows cards;
        CAvatarHud avatars;
        XBJam::CBitmapText* pPlayPal;
        XBJam::CBitmapText* pCentre;
    };

    XBJam::CRenderManager* mpRM;
    XBJam::CRenderTree* mpTree = nullptr;
    std::unique_ptr<SParts> mpParts;
    SHudModel mModel;
    float mfTime = 0.0f;
};

}  // namespace ui
