#include "ui/MapHud.h"

#include <cmath>
#include <string>

#include "render/BitmapText.h"
#include "render/Sprite.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace {

using hud::kPromptX;
constexpr float kAwayX = CSlidingPrompt::kAwayX;
constexpr float kPromptScale = 0.35f;     // 0x82003f9c
constexpr float kSmallScale = 0.25f;      // 0x820094a4
constexpr float kTransferScale = 0.23f;   // 0x820091bc

// The prompt to end the turn, once nothing else is left to do.
constexpr float kCentreX = 640.0f;        // 0x8200252c
constexpr float kCentreY = 360.0f;        // 0x82006f04
constexpr float kPulseTime = 0.2f;        // 0x820094ac
constexpr float kPulseLarge = 0.75f;      // 0x82009454
constexpr float kPulseSmall = 0.5f;       // 0x82002528
constexpr float kReinforceY = 460.0f;     // 0x820074ac
constexpr int kReinforceDepth = 0x33;

// The arrows use the original's own value of pi, 22/7.
constexpr float kPi = 3.142857f;          // 0x82009320
constexpr float kUpright = 1.5714285f;    // 0x827e40a8: the pictures point up
constexpr int kTargetArrow = 0x3e, kTransferArrow = 0x3f;  // Textures/HUD.xbjampack
constexpr float kTargetDistance = 150.0f; // 0x827e40ac
constexpr float kTargetSwing = 50.0f;     // 0x827e40b0
constexpr float kTargetTime = 0.4f;       // 0x827e40b4
constexpr float kTransferDistance = 150.0f;  // 0x82006f5c
constexpr float kTransferSwing = 100.0f;  // 0x82006f7c
constexpr float kTransferAngle = -0.78571427f, kTransferAngleMiddle = 0.39285713f;  // 0x8200b408, 0x8200b404
constexpr float kTransferTime = 0.5f;     // 0x82002528

constexpr int kLeft = 4, kCentre = 5;     // XUI anchors

}  // namespace

// 0x8218bbe8, the part of CGame::CGame that makes the prompts and the arrows.
CMapHud::CMapHud(CHudCanvas& canvas)
    : mCanvas(canvas),
      mTransfer{canvas.MakeText("GameOption_Transfer", kAwayX, 315.0f, kPromptScale, kLeft, kPromptDepth),
                CSlidingPrompt({kAwayX, 315.0f}, kPromptScale)},
      mSelect{canvas.MakeText("GameOption_Map_Select", kAwayX, 315.0f, kPromptScale, kLeft, kPromptDepth),
              CSlidingPrompt({kAwayX, 315.0f}, kPromptScale)},
      mDeselect{canvas.MakeText("GameOption_Map_Deselect", kAwayX, 350.0f, kSmallScale, kLeft, kPromptDepth),
                CSlidingPrompt({kAwayX, 350.0f}, kSmallScale)},
      mEndTurn{canvas.MakeText("GameOption_Map_EndTurn", kAwayX, 385.0f, kSmallScale, kLeft, kPromptDepth),
               CSlidingPrompt({kAwayX, 385.0f}, kSmallScale)},
      mSuddenDeath{canvas.MakeText("GameOption_SuddenDeath", kAwayX, 390.0f, kSmallScale, kLeft, kPromptDepth),
                   CSlidingPrompt({kAwayX, 390.0f}, kSmallScale)},
      mSelectText(canvas.RetText("GameOption_Map_Select")),
      mConfirmText(canvas.RetText("GameOption_Transfer_Confirm")),
      mDeselectText(canvas.RetText("GameOption_Map_Deselect")),
      mCancelText(canvas.RetText("GameOption_Transfer_Cancel")),
      mpReinforce(canvas.MakeText("GameText_Reinforce", kCentreX, kReinforceY, kPulseLarge, kCentre, kReinforceDepth)),
      // squabble's own line: CInfoBar's text (0x821aab10) without the bar.
      mpBanner(canvas.MakeText("", 640.0f, 40.0f, 0.4f, kCentre, kPromptDepth)) {
    XBJam::CTexture* texture = canvas.LoadTexture("Textures/HUD.xbjampack");
    mpTransferUp = canvas.MakeSprite(texture, kTransferArrow, kPromptDepth);
    mpTransferDown = canvas.MakeSprite(texture, kTransferArrow, kPromptDepth);
    if (mpTransferDown) mpTransferDown->SetRotation(kPi);
    for (XBJam::CSprite*& arrow : mapTargetArrows) arrow = canvas.MakeSprite(texture, kTargetArrow, kPromptDepth);
}

void CMapHud::Sync(const SHudModel& m, float dt) {
    const bool map = m.visible && !m.quarrel;
    SyncPrompts(m, map, dt);
    SyncTargetArrows(m, map && !m.transferArrows, dt);
    SyncTransferArrows(m, map && m.transferArrows, dt);
    CHudCanvas::SetText(mpBanner, m.visible ? m.banner : std::string());
}

// 0x82186850 places the prompts, 0x8218daa8 shows and moves them.
void CMapHud::SyncPrompts(const SHudModel& m, bool map, float dt) {
    const bool transfer = m.promptTransfer;
    // Choosing and leaving take on the transfer's words (0x8218e3b8, state 15).
    if (mSelect.text && map && transfer != mbTransferText) {
        mbTransferText = transfer;
        CHudCanvas::SetText(mSelect.text, transfer ? mConfirmText : mSelectText);
        CHudCanvas::SetText(mDeselect.text, transfer ? mCancelText : mDeselectText);
    }
    mTransfer.motion.SetShown(map && transfer);
    mTransfer.motion.SetTarget({kPromptX, hud::kPromptSelectY}, kTransferScale);
    mSelect.motion.SetShown(map && (transfer || m.promptSelect));
    mSelect.motion.SetTarget({kPromptX, transfer ? hud::kPromptDeselectY : hud::kPromptSelectY}, kPromptScale);
    mDeselect.motion.SetShown(map && (transfer || m.promptDeselect));
    mDeselect.motion.SetTarget({kPromptX, transfer ? hud::kPromptCancelY : hud::kPromptDeselectY}, kSmallScale);
    mSuddenDeath.motion.SetShown(map && m.promptSuddenDeath && !transfer);
    mSuddenDeath.motion.SetTarget({kPromptX, hud::kPromptSuddenDeathY}, kSmallScale);
    mEndTurn.motion.SetShown(map && m.promptEndTurn && !transfer);
    SyncEndTurn(m, dt);
    for (SPrompt* prompt : {&mTransfer, &mSelect, &mDeselect, &mEndTurn, &mSuddenDeath}) {
        prompt->motion.Update(dt, m.promptsFast);
        if (!prompt->text) continue;
        prompt->text->SetVisible(map);
        prompt->text->SetPosition(prompt->motion.RetPosition());
        prompt->text->SetScale(XBJam::Vec2{prompt->motion.RetScale(), prompt->motion.RetScale()});
    }
}

// With nothing left to do the prompt moves to the middle and pulses, over a line about the troops
// that come for free.
void CMapHud::SyncEndTurn(const SHudModel& m, float dt) {
    const bool centred = m.promptEndTurn && m.promptEndTurnCentre;
    if (centred) {
        if (mfPulseTime <= 0.0f) {
            mfPulseTime = kPulseTime;
            mbPulseLarge = !mbPulseLarge;
        } else {
            mfPulseTime -= dt;
        }
        mEndTurn.motion.SetTarget({kCentreX, kCentreY}, mbPulseLarge ? kPulseLarge : kPulseSmall);
    } else {
        mEndTurn.motion.SetTarget({kPromptX, hud::kPromptEndTurnY}, kSmallScale);
        if (m.promptEndTurn && mEndTurn.motion.RetPosition().x >= kCentreX)
            mEndTurn.motion.SetPosition({kAwayX, hud::kPromptEndTurnY});
    }
    // It keeps its middle anchor while it leaves.
    if (m.promptEndTurn && centred != mbCentred) {
        mbCentred = centred;
        if (mEndTurn.text) CHudCanvas::SetAnchor(mEndTurn.text, centred ? kCentre : kLeft);
    }
    CHudCanvas::Show(mpReinforce, centred && m.visible && !m.quarrel);
}

// An arrow points from the selected squad to every territory it can go to.
void CMapHud::SyncTargetArrows(const SHudModel& m, bool map, float dt) {
    mfTargetTime += dt;
    if (mfTargetTime > kTargetTime) mfTargetTime -= kTargetTime;
    const float distance = kTargetDistance - kTargetSwing * std::sin(mfTargetTime / kTargetTime * kPi);
    for (size_t i = 0; i < mapTargetArrows.size(); ++i) {
        XBJam::CSprite* arrow = mapTargetArrows[i];
        const bool on = map && m.arrowsFrom >= 0 && i < m.arrowsTo.size();
        CHudCanvas::Show(arrow, on);
        if (!arrow || !on) continue;
        const SHudTerritory &from = m.territories[m.arrowsFrom], &to = m.territories[m.arrowsTo[i]];
        const float angle = std::atan2(to.y - from.y, to.x - from.x);
        arrow->SetRotation(angle + kUpright);
        arrow->SetPosition(XBJam::Vec2{from.x + std::cos(angle) * distance, from.y + std::sin(angle) * distance});
    }
}

// An arrow up on the right and one down on the left, between the two squads.
void CMapHud::SyncTransferArrows(const SHudModel& m, bool map, float dt) {
    const bool on = map && m.arrowsFrom >= 0 && !m.arrowsTo.empty();
    CHudCanvas::Show(mpTransferUp, on && m.transferOut);
    CHudCanvas::Show(mpTransferDown, on && m.transferIn);
    if (!on || !mpTransferUp || !mpTransferDown) return;
    mfTransferTime += dt;
    if (mfTransferTime > kTransferTime) mfTransferTime -= kTransferTime;
    const float turn = std::sin(mfTransferTime * 2.0f * kPi);
    const float dy = std::sin(turn * kTransferAngle + kTransferAngleMiddle) * kTransferSwing;
    const SHudTerritory &from = m.territories[m.arrowsFrom], &to = m.territories[m.arrowsTo.front()];
    const float x = (from.x + to.x) * 0.5f, y = (from.y + to.y) * 0.5f;
    mpTransferUp->SetPosition(XBJam::Vec2{x + kTransferDistance, y - dy});
    mpTransferDown->SetPosition(XBJam::Vec2{x - kTransferDistance, y + dy});
}

}  // namespace ui
