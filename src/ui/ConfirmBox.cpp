#include "ui/ConfirmBox.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "render/BitmapText.h"
#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/FrontEndServices.h"

namespace ui {

namespace {

constexpr int kTreeDepth = -150;  // under the achievements' pop-up
constexpr int kSheetDepth = 20, kPanelDepth = 19, kTextDepth = 18, kButtonDepth = 17;
constexpr int kSheetFrame = 177;  // Textures/General: a white sheet
constexpr float kSheetAlpha = 0.55f;
constexpr float kCentreX = 640.0f, kCentreY = 353.0f;
constexpr int kWidth = 640, kHeight = 270, kRadius = 36;  // the panel
constexpr float kBorder = 5.0f;
constexpr float kQuestionY = 296.0f, kQuestionScale = 0.62f, kQuestionWidth = 560.0f;
constexpr float kHoverSize = 1.04f;

float Cover(float distance) { return std::clamp(0.5f - distance, 0.0f, 1.0f); }

}  // namespace

CConfirmBox::CConfirmBox(IFrontEndServices& services, XBJam::CRenderManager* rm) : mServices(services), mpRM(rm) {
    if (!mpRM) return;
    mpTree = mpRM->CreateRenderTree();
    mpTree->SetDepth(kTreeDepth);
    mpSheet = mpRM->CreateSprite(mpTree, mpRM->TextureManager().LoadTexture("Textures/General.xbjampack"), kSheetFrame);
    mpSheet->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpSheet->SetPosition(XBJam::Vec2{kCentreX, 0.5f * XBJam::kLogicalHeight});
    mpSheet->SetScale(XBJam::Vec2{float(XBJam::kWidestView), float(XBJam::kLogicalHeight)});
    mpSheet->SetColour(XBJam::Colour{0, 0, 0, kSheetAlpha});
    mpSheet->SetDepth(kSheetDepth);
    mpPanel = mpRM->CreateSprite(mpTree, RetPanelTexture(), 0);
    mpPanel->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpPanel->SetPosition(XBJam::Vec2{kCentreX, kCentreY});
    mpPanel->SetDepth(kPanelDepth);
    mpQuestion = mpRM->CreateBitmapText(mpTree, mServices.RetMenuFont(), std::string());
    mpQuestion->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpQuestion->SetPosition(XBJam::Vec2{kCentreX, kQuestionY});
    mpQuestion->SetDepth(kTextDepth);
    for (std::unique_ptr<CButtonPill>* button : {&mpNo, &mpYes})
        *button = std::make_unique<CButtonPill>(mpRM, mpTree, mServices.RetMenuFont(), mServices.RetBlackFont(), kButtonDepth);
    mpTree->SetVisible(false);
}

CConfirmBox::~CConfirmBox() {
    if (!mpRM) return;
    mpNo.reset();
    mpYes.reset();
    mpRM->DestroySprite(mpSheet);
    mpRM->DestroySprite(mpPanel);
    mpRM->DestroyBitmapText(mpQuestion);
    mpRM->DestroyRenderTree(mpTree);
}

// A dark panel with round corners and the buttons' white border.
XBJam::CTexture* CConfirmBox::RetPanelTexture() {
    XBJam::CTextureManager& textures = mpRM->TextureManager();
    if (XBJam::CTexture* made = textures.FindTexture("Squabble/ConfirmBox")) return made;
    std::vector<std::uint8_t> pixels(static_cast<size_t>(kWidth * kHeight * 4));
    for (int y = 0; y < kHeight; ++y) {
        for (int x = 0; x < kWidth; ++x) {
            // The distance to the edge, negative inside.
            const float dx = std::fabs(static_cast<float>(x) + 0.5f - 0.5f * kWidth) - (0.5f * kWidth - kRadius - 1.0f);
            const float dy = std::fabs(static_cast<float>(y) + 0.5f - 0.5f * kHeight) - (0.5f * kHeight - kRadius - 1.0f);
            const float d = std::hypot(std::max(dx, 0.0f), std::max(dy, 0.0f)) + std::min(std::max(dx, dy), 0.0f) - kRadius;
            const float inside = Cover(d + kBorder);
            const float fill[] = {58.0f, 50.0f, 74.0f};
            std::uint8_t* pixel = &pixels[static_cast<size_t>((y * kWidth + x) * 4)];
            for (size_t i = 0; i < 3; ++i) pixel[i] = static_cast<std::uint8_t>(255.0f + (fill[i] - 255.0f) * inside + 0.5f);
            pixel[3] = static_cast<std::uint8_t>(Cover(d) * 255.0f + 0.5f);
        }
    }
    XBJam::CTexture* texture = textures.CreateTextureFromMemory("Squabble/ConfirmBox", kWidth, kHeight, pixels.data());
    XBJam::STextureImage whole;
    whole.width = kWidth;
    whole.height = kHeight;
    whole.u1 = whole.v1 = 1.0f;
    texture->mImages = {whole};
    return texture;
}

void CConfirmBox::Sync(const SHudModel& m) {
    if (!mpRM) return;
    const EConfirm shown = m.visible ? m.confirm : EConfirm::None;
    mpTree->SetVisible(shown != EConfirm::None);
    if (shown == EConfirm::None) {
        meShown = shown;
        return;
    }
    const bool concede = shown == EConfirm::Concede;
    if (shown != meShown) {
        mpQuestion->SetText(mServices.RetGameText(concede ? "Squabble_Confirm_Concede" : "Squabble_Confirm_EndTurn"));
        const float width = mpQuestion->RetTextSize().x;
        const float scale = width * kQuestionScale > kQuestionWidth ? kQuestionWidth / width : kQuestionScale;
        mpQuestion->SetScale(XBJam::Vec2{scale, scale});
        meShown = shown;
    }
    const bool pad = m.controls == XBJam::EInputKind::Pad, mouse = m.controls == XBJam::EInputKind::Computer;
    const auto show = [&](CButtonPill& button, const SRect& rect, EPillLook look, const char* words, const char* key) {
        const bool hover = mouse && rect.Contains(m.pointerX, m.pointerY);
        button.Show(rect, look, mServices.RetGameText(words), hover ? kHoverSize : 1.0f, pad ? key : "");
    };
    show(*mpNo, confirm_box::kNo, EPillLook::Other, "Squabble_Button_Cancel", "B");
    show(*mpYes, confirm_box::kYes, EPillLook::Main, concede ? "Squabble_Button_Concede" : "Squabble_Button_EndTurn", "A");
}

}  // namespace ui
