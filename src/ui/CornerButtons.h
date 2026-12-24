#pragma once
// KEEP(corner-buttons): the match's buttons for mouse, keyboard and touch, in place of the pad's
// prompts: the main one on the lower right, the others on the left, where thumbs are.
#include <array>
#include <memory>
#include <vector>

#include "ui/ButtonPill.h"
#include "ui/HudModel.h"
#include "ui/PointerHit.h"

namespace ui {

class IFrontEndServices;

struct SCornerButton {
    pointer::EPrompt action = pointer::EPrompt::None;
    SRect rect;
    EPillLook look = EPillLook::Other;
    const char* words = "";  // a GameText key; none on pause and on the two that move troops
};

// Those the model shows; none for a pad. The drawing and the hit test share them.
std::vector<SCornerButton> RetCornerButtons(const SHudModel& model);

// How far right the picture of a quarrel belongs for the buttons on the left to leave the word free; `shift`
// is how far it is now.
float RetShiftForWord(const SHudModel& model, float shift);

class CCornerButtons {
public:
    CCornerButtons(IFrontEndServices& services, XBJam::CRenderManager* renderManager, XBJam::CRenderTree* tree);
    ~CCornerButtons();
    void Sync(const SHudModel& model, float dt);

private:
    IFrontEndServices& mServices;
    XBJam::CRenderManager* mpRM;
    std::vector<std::unique_ptr<CButtonPill>> mPills;
    XBJam::CSprite* mpPause = nullptr;
    std::array<XBJam::CSprite*, 2> mArrows{};  // on the buttons that move troops: up, down
    float mfPulse = 0.0f;
};

}  // namespace ui
