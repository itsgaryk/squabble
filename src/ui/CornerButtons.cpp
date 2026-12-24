#include "ui/CornerButtons.h"

#include <algorithm>
#include <cmath>

#include "render/RenderManager.h"
#include "render/Sprite.h"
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

}  // namespace

namespace {

std::vector<SCornerButton> RetButtonsOnScreen(const SHudModel& m) {
    std::vector<SCornerButton> out;
    if (!m.visible || m.controls == XBJam::EInputKind::Pad) return out;
    if (m.promptPause) out.push_back({EPrompt::Pause, kPause});
    if (!m.quarrel) {
        if (m.promptTransfer) {
            if (m.promptDeselect)
                out.push_back({EPrompt::TransferCancel, kMapLeft, EPillLook::Other, "Squabble_Button_Cancel", "Squabble_Key_Esc"});
            if (m.promptSelect)
                out.push_back({EPrompt::TransferConfirm, kMapRight, EPillLook::Main, "Squabble_Button_Confirm", "Squabble_Key_Enter"});
            return out;
        }
        if (m.promptDeselect)
            out.push_back({EPrompt::Deselect, kMapLeft, EPillLook::Other, "Squabble_Button_Deselect", "Squabble_Key_Esc"});
        if (m.promptEndTurn)
            out.push_back({EPrompt::EndTurn, kMapRight, EPillLook::Main, "Squabble_Button_EndTurn", "Squabble_Key_E"});
        return out;
    }
    if (m.promptBackup) out.push_back({EPrompt::Backup, kBackup, EPillLook::Main, "GameOption_PlayPowerups", "Squabble_Key_Tab"});
    if (!m.quarrelPrompts || (m.watching && m.playPalTalks)) return out;
    const bool right = m.promptsLow || m.watching;
    // From the bottom up, the ones used most nearest to the thumb.
    float y = right ? kRightColumnY + 2.0f * kColumnStep : kColumnY;
    const auto column = [&](EPrompt action, const char* words, const char* key) {
        const float x0 = right ? kRight : kLeft, x1 = right ? kRightEnd : kLeftEnd;
        out.push_back({action, {x0, y, x1, y + kColumnHeight}, EPillLook::Other, words, key});
        y -= kColumnStep;
    };
    column(EPrompt::Backspace, "Squabble_Button_Backspace", "Squabble_Key_Backspace");
    if (m.promptJumble) column(EPrompt::Jumble, "Squabble_Button_Shuffle", "Squabble_Key_Tab");
    column(EPrompt::ClearWord, "Squabble_Button_Clear", "Squabble_Key_Delete");
    if (m.promptConcede)
        column(EPrompt::Concede, m.concedeAsked ? "Squabble_Button_Sure" : "Squabble_Button_Concede", "");
    if (m.promptSubmit)
        out.push_back({EPrompt::SubmitWord, right ? kRightSubmit : kSubmit, EPillLook::Main,
                       "Squabble_Button_Submit", "Squabble_Key_Enter"});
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
}

CCornerButtons::~CCornerButtons() {
    mPills.clear();
    if (mpPause) mpRM->DestroySprite(mpPause);
}

void CCornerButtons::Sync(const SHudModel& m, float dt) {
    if (!mpRM) return;
    mfPulse = m.promptEndTurnCentre ? mfPulse + dt * kPulseSpeed : 0.0f;
    size_t used = 0;
    bool pause = false;
    const bool keys = m.controls == XBJam::EInputKind::Computer;
    const auto text = [&](const char* key) { return WithoutPadButtons(mServices.RetGameText(key)); };
    for (const SCornerButton& b : RetCornerButtons(m)) {
        float size = keys && b.rect.Contains(m.pointerX, m.pointerY) ? kHoverSize : 1.0f;
        if (b.action == EPrompt::EndTurn && m.promptEndTurnCentre) size += kPulseSize * std::fabs(std::sin(mfPulse));
        if (b.action == EPrompt::Pause) {
            pause = true;
            mpPause->SetPosition(XBJam::Vec2{(b.rect.x0 + b.rect.x1) * 0.5f, (b.rect.y0 + b.rect.y1) * 0.5f});
            mpPause->SetScale(XBJam::Vec2{kPauseScale * size, kPauseScale * size});
        } else if (used < mPills.size()) {
            mPills[used++]->Show(b.rect, b.look, text(b.words), keys ? text(b.key) : std::string(), size);
        }
    }
    for (; used < mPills.size(); ++used) mPills[used]->Hide();
    mpPause->SetVisible(pause);
}

}  // namespace ui
