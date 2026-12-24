#include "ui/CornerButtons.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "render/RenderManager.h"
#include "render/Sprite.h"
#include "render/Texture.h"
#include "render/Viewport.h"
#include "ui/FrontEndServices.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace {

using pointer::EPrompt;

// 86 of the 720 lines are 47 points on a phone 390 points high; 44 is the least that is comfortable.
constexpr float kLeft = 16.0f, kLeftEnd = 246.0f;
constexpr float kRight = 1014.0f, kRightEnd = 1264.0f;
constexpr SRect kMapLeft{kLeft, 512.0f, kLeftEnd, 602.0f};      // over the info bar
constexpr SRect kMapRight{kRight, 512.0f, kRightEnd, 602.0f};
constexpr SRect kTroopsUp{1091.0f, 274.0f, 1187.0f, 370.0f};    // over Confirm, under the badge
constexpr SRect kTroopsDown{1091.0f, 384.0f, 1187.0f, 480.0f};
constexpr SRect kSubmit{kRight, 372.0f, kRightEnd, 468.0f};     // over the letters
constexpr float kColumnY = 358.0f, kColumnStep = 94.0f, kColumnHeight = 86.0f;
// A quarrel of all the players has the words on the left and in the middle, and somebody who watches a quarrel
// of two others has the letters there and a badge above.
constexpr float kRightColumnY = 332.0f;
constexpr SRect kRightSubmit{kRight, 614.0f, kRightEnd, 704.0f};
constexpr SRect kBackup{480.0f, 48.0f, 800.0f, 132.0f};
constexpr SRect kPause{8.0f, 8.0f, 68.0f, 68.0f};
constexpr int kPauseFrame = 0x95;       // Textures/General
constexpr float kPauseScale = 0.6f;
constexpr size_t kMostPills = 5;

constexpr float kFirstCardX = 296.0f;  // the middle of the first card, clear of the column on the left

constexpr float kPulseSpeed = 6.0f, kPulseSize = 0.06f, kHoverSize = 1.04f;

// A white arrow that points up, in a square as large as its round button.
constexpr int kArrowSize = 128;
XBJam::CTexture* RetArrowTexture(XBJam::CTextureManager& textures) {
    if (XBJam::CTexture* made = textures.FindTexture("Squabble/Arrow")) return made;
    std::vector<std::uint8_t> pixels(static_cast<size_t>(kArrowSize * kArrowSize * 4), 255);
    constexpr int kFine = 4;  // samples a side, for smooth edges
    for (int y = 0; y < kArrowSize; ++y) {
        for (int x = 0; x < kArrowSize; ++x) {
            int inside = 0;
            for (int s = 0; s < kFine * kFine; ++s) {
                const float px = std::fabs((static_cast<float>(x) + (static_cast<float>(s % kFine) + 0.5f) / kFine) / kArrowSize - 0.5f);
                const float py = (static_cast<float>(y) + (static_cast<float>(s / kFine) + 0.5f) / kFine) / kArrowSize;
                const bool head = py >= 0.22f && py <= 0.50f && px <= (py - 0.22f) * 0.95f;
                const bool shaft = py > 0.50f && py <= 0.76f && px <= 0.10f;
                if (head || shaft) ++inside;
            }
            pixels[static_cast<size_t>((y * kArrowSize + x) * 4 + 3)] = static_cast<std::uint8_t>(inside * 255 / (kFine * kFine));
        }
    }
    XBJam::CTexture* texture = textures.CreateTextureFromMemory("Squabble/Arrow", kArrowSize, kArrowSize, pixels.data());
    XBJam::STextureImage whole;
    whole.width = whole.height = kArrowSize;
    whole.u1 = whole.v1 = 1.0f;
    texture->mImages = {whole};
    return texture;
}

}  // namespace

namespace {

std::vector<SCornerButton> RetButtonsOnScreen(const SHudModel& m) {
    std::vector<SCornerButton> out;
    if (!m.visible || m.controls == XBJam::EInputKind::Pad) return out;
    if (m.promptPause) out.push_back({EPrompt::Pause, kPause});
    if (!m.quarrel) {
        if (m.promptTransfer) {
            if (m.promptDeselect)
                out.push_back({EPrompt::TransferCancel, kMapLeft, EPillLook::Other, "Squabble_Button_Cancel"});
            if (m.promptSelect)
                out.push_back({EPrompt::TransferConfirm, kMapRight, EPillLook::Main, "Squabble_Button_Confirm"});
            if (m.transferArrows && m.transferUp) out.push_back({EPrompt::TransferUp, kTroopsUp});
            if (m.transferArrows && m.transferDown) out.push_back({EPrompt::TransferDown, kTroopsDown});
            return out;
        }
        if (m.promptDeselect)
            out.push_back({EPrompt::Deselect, kMapLeft, EPillLook::Other, "Squabble_Button_Deselect"});
        if (m.promptEndTurn)
            out.push_back({EPrompt::EndTurn, kMapRight, EPillLook::Main, "Squabble_Button_EndTurn"});
        return out;
    }
    if (m.promptBackup) out.push_back({EPrompt::Backup, kBackup, EPillLook::Main, "GameOption_PlayPowerups"});
    if (!m.quarrelPrompts || (m.watching && m.playPalTalks)) return out;
    const bool right = m.promptsLow || m.watching;
    // From the bottom up, the ones used most nearest to the thumb.
    float y = right ? kRightColumnY + 2.0f * kColumnStep : kColumnY;
    const auto column = [&](EPrompt action, const char* words) {
        const float x0 = right ? kRight : kLeft, x1 = right ? kRightEnd : kLeftEnd;
        out.push_back({action, {x0, y, x1, y + kColumnHeight}, EPillLook::Other, words});
        y -= kColumnStep;
    };
    column(EPrompt::Backspace, "Squabble_Button_Backspace");
    if (m.promptJumble) column(EPrompt::Jumble, "Squabble_Button_Shuffle");
    column(EPrompt::ClearWord, "Squabble_Button_Clear");
    if (m.promptConcede)
        column(EPrompt::Concede, m.concedeAsked ? "Squabble_Button_Sure" : "Squabble_Button_Concede");
    if (m.promptSubmit)
        out.push_back({EPrompt::SubmitWord, right ? kRightSubmit : kSubmit, EPillLook::Main,
                       "Squabble_Button_Submit"});
    return out;
}

}  // namespace

std::vector<SCornerButton> RetCornerButtons(const SHudModel& m) {
    std::vector<SCornerButton> out = RetButtonsOnScreen(m);
    // KEEP(wide-screen): they stay at the edges of a wider view.
    for (SCornerButton& b : out) {
        if (b.rect.x0 >= kRight) b.rect = b.rect.Moved(XBJam::RetButtonMargin());
        else if (b.rect.x1 <= kLeftEnd) b.rect = b.rect.Moved(-XBJam::RetButtonMargin());
    }
    return out;
}

float RetShiftForWord(const SHudModel& m, float shift) {
    if (m.controls == XBJam::EInputKind::Pad || !m.quarrel || m.cardTargets.empty())
        return 0.0f;
    return std::max(kFirstCardX - XBJam::RetButtonMargin() - (m.cardTargets.front().x - shift), 0.0f);
}

CCornerButtons::CCornerButtons(IFrontEndServices& services, XBJam::CRenderManager* rm, XBJam::CRenderTree* tree)
    : mServices(services), mpRM(rm) {
    if (!mpRM) return;
    while (mPills.size() < kMostPills + 1)
        mPills.push_back(std::make_unique<CButtonPill>(mpRM, tree, mServices.RetMenuFont(), mServices.RetBlackFont(), kPromptDepth));
    mpPause = mpRM->CreateSprite(tree, mpRM->TextureManager().LoadTexture("Textures/General.xbjampack"), kPauseFrame);
    mpPause->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
    mpPause->SetDepth(kPromptDepth);
    mpPause->SetVisible(false);
    for (XBJam::CSprite*& arrow : mArrows) {
        arrow = mpRM->CreateSprite(tree, RetArrowTexture(mpRM->TextureManager()), 0);
        arrow->SetAnchor(XBJam::Vec2{0.5f, 0.5f});
        arrow->SetDepth(kPromptDepth - 1);
        arrow->SetVisible(false);
    }
}

CCornerButtons::~CCornerButtons() {
    mPills.clear();
    if (mpPause) mpRM->DestroySprite(mpPause);
    for (XBJam::CSprite* arrow : mArrows)
        if (arrow) mpRM->DestroySprite(arrow);
}

void CCornerButtons::Sync(const SHudModel& m, float dt) {
    if (!mpRM) return;
    mfPulse = m.promptEndTurnCentre ? mfPulse + dt * kPulseSpeed : 0.0f;
    size_t used = 0;
    bool pause = false;
    std::array<bool, 2> arrows{};
    const bool mouse = m.controls == XBJam::EInputKind::Computer;
    const auto text = [&](const char* key) { return WithoutPadButtons(mServices.RetGameText(key)); };
    for (const SCornerButton& b : RetCornerButtons(m)) {
        float size = mouse && b.rect.Contains(m.pointerX, m.pointerY) ? kHoverSize : 1.0f;
        if (b.action == EPrompt::EndTurn && m.promptEndTurnCentre) size += kPulseSize * std::fabs(std::sin(mfPulse));
        if (b.action == EPrompt::Pause) {
            pause = true;
            mpPause->SetPosition(XBJam::Vec2{(b.rect.x0 + b.rect.x1) * 0.5f, (b.rect.y0 + b.rect.y1) * 0.5f});
            mpPause->SetScale(XBJam::Vec2{kPauseScale * size, kPauseScale * size});
        } else if (used < mPills.size()) {
            const bool down = b.action == EPrompt::TransferDown, arrow = down || b.action == EPrompt::TransferUp;
            mPills[used++]->Show(b.rect, b.look, arrow ? std::string() : text(b.words), size);
            if (!arrow) continue;
            arrows[down] = true;
            const float scale = (b.rect.y1 - b.rect.y0) * size / kArrowSize;
            mArrows[down]->SetPosition(XBJam::Vec2{(b.rect.x0 + b.rect.x1) * 0.5f, (b.rect.y0 + b.rect.y1) * 0.5f});
            mArrows[down]->SetScale(XBJam::Vec2{scale, down ? -scale : scale});
        }
    }
    for (; used < mPills.size(); ++used) mPills[used]->Hide();
    mpPause->SetVisible(pause);
    for (size_t i = 0; i < arrows.size(); ++i) mArrows[i]->SetVisible(arrows[i]);
}

}  // namespace ui
