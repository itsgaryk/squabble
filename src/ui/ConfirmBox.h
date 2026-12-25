#pragma once
// KEEP(confirm-box): the box in the middle of the match that asks before a turn ends or a quarrel is given
// up. The match goes on behind it, and so does its clock.
#include <array>
#include <memory>
#include <string>

#include "ui/ButtonPill.h"
#include "ui/HudModel.h"

namespace XBJam {
class CBitmapText;
class CRenderManager;
class CRenderTree;
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class IFrontEndServices;

// Its two buttons. The drawing and the hit test share them.
namespace confirm_box {
inline constexpr SRect kNo{364.0f, 368.0f, 624.0f, 458.0f};
inline constexpr SRect kYes{656.0f, 368.0f, 916.0f, 458.0f};
}  // namespace confirm_box

class CConfirmBox {
public:
    CConfirmBox(IFrontEndServices& services, XBJam::CRenderManager* renderManager);
    ~CConfirmBox();
    CConfirmBox(const CConfirmBox&) = delete;
    CConfirmBox& operator=(const CConfirmBox&) = delete;
    void Sync(const SHudModel& model);

private:
    XBJam::CTexture* RetPanelTexture();

    IFrontEndServices& mServices;
    XBJam::CRenderManager* mpRM;
    XBJam::CRenderTree* mpTree = nullptr;  // its own, over everything else in the match
    XBJam::CSprite* mpSheet = nullptr;
    XBJam::CSprite* mpPanel = nullptr;
    XBJam::CBitmapText* mpQuestion = nullptr;
    std::unique_ptr<CButtonPill> mpNo, mpYes;
    EConfirm meShown = EConfirm::None;
};

}  // namespace ui
