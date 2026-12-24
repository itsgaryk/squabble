#include "ui/QuarrelHud.h"

#include <algorithm>
#include <string>

#include "render/BitmapText.h"
#include "render/Sprite.h"
#include "render/Viewport.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace {

constexpr int kBackupDepth = 0x33;             // at 0x821d85d8
constexpr float kBackupScale = 0.5f;           // 0x82002528
constexpr float kBackupGrowth = 0.25f;         // 0x82006d38
constexpr float kBackupFade = 4.0f;            // 0x820084e4

// The scores (EnterState, state 12): where each part stands and the size that it settles at.
constexpr int kScoreDepth = 0x33;
constexpr float kScoreX[kNumScoreParts] = {975.0f, 1010.0f, 1040.0f, 1080.0f, 1110.0f, 1160.0f};  // 0x82011b00, 0x82011b04, 0x82008b54, 0x820085bc, 0x82006f78, 0x82011b08
constexpr float kScoreSettledScale = 0.3f;     // 0x82002530
constexpr float kTroopSettledScale = 0.6f;     // 0x82006d3c
constexpr int kTroopFrame = 7;                 // Textures/HUD: one troop for each unit type, 0x821e1f04

// The strips behind the words (EnterState, state 5): one pixel of Textures/HUD each.
constexpr int kStripFrames[] = {0x31, 0x2e, 0x32, 0x2f};  // red, blue, yellow, green: at 0x821de688
constexpr int kNoOwnerStripFrame = 0x30;
constexpr int kStripDepth = 0x72;
constexpr float kStripWidth = 1280.0f, kStripHeight = 60.0f;  // 0x82003ae0, 0x82008cb0
constexpr float kStripAlpha = 0.25f;                          // 0x82006d38

// The corners after a bad word (state 7): Textures/General, a quarter of the screen each.
constexpr int kCornerFrame = 0x2a;
constexpr int kCornerDepth = 0x23;
constexpr float kCornerScale = 2.0f;

}  // namespace

CQuarrelHud::CQuarrelHud(CHudCanvas& canvas) {
    for (const quarrel_prompts::SPrompt& p : quarrel_prompts::kPrompts)
        mQuarrelPrompts.push_back(canvas.MakeText(p.key, quarrel_prompts::kAwayX, p.y, p.scale, 4, kPromptDepth));
    XBJam::CTexture* hudTexture = canvas.LoadTexture("Textures/HUD.xbjampack");
    for (SScore& score : mScores) {
        for (int i = 0; i < kNumScoreParts; ++i)
            if (i != kScoreTroop)
                score.texts[i] = canvas.MakeText("", kScoreX[i], 0.0f, kScoreSettledScale, 5, kScoreDepth);
        score.troop = canvas.MakeSprite(hudTexture, kTroopFrame, kScoreDepth);
    }
    for (XBJam::CSprite*& strip : mStrips) {
        strip = canvas.MakeSprite(hudTexture, kNoOwnerStripFrame, kStripDepth);
        if (!strip) continue;
        strip->SetColour(XBJam::Colour{1, 1, 1, kStripAlpha});
    }
    XBJam::CTexture* general = canvas.LoadTexture("Textures/General.xbjampack");
    for (size_t i = 0; i < mCorners.size(); ++i) {
        mCorners[i] = canvas.MakeSprite(general, kCornerFrame, kCornerDepth);
        if (mCorners[i]) CHudCanvas::SetAnchor(mCorners[i], 0);
    }
    mpBackup = canvas.MakeText("GameOption_PlayPowerups", quarrel_prompts::kBackupX, quarrel_prompts::kBackupY,
                               kBackupScale, 5, kBackupDepth);
}

void CQuarrelHud::SyncScore(const SScore& score, const SHudScoreRow* row) {
    const auto scaleOf = [&](int part, float settled) { return part == row->shown - 1 ? row->scale : settled; };
    const std::string values[kNumScoreParts] = {row ? std::to_string(row->score) : "", "x", "",
                                                row ? std::to_string(row->multiplier) : "", "=",
                                                row ? std::to_string(row->total) : ""};
    for (int i = 0; i < kNumScoreParts; ++i) {
        const bool shown = row && i < row->shown;
        CHudCanvas::SetText(score.texts[i], shown ? values[i] : std::string());
        if (!shown || !score.texts[i]) continue;
        const float scale = scaleOf(i, kScoreSettledScale);
        score.texts[i]->SetPosition(XBJam::Vec2{kScoreX[i], row->y});
        score.texts[i]->SetScale(XBJam::Vec2{scale, scale});
    }
    const bool troopShown = row && row->shown > kScoreTroop;
    CHudCanvas::Show(score.troop, troopShown);
    if (!troopShown || !score.troop) return;
    const float scale = scaleOf(kScoreTroop, kTroopSettledScale);
    score.troop->SetFrame(kTroopFrame + std::clamp(row->skin, 0, 7));
    score.troop->SetPosition(XBJam::Vec2{kScoreX[kScoreTroop], row->y});
    score.troop->SetScale(XBJam::Vec2{scale, scale});
}

void CQuarrelHud::Sync(const SHudModel& m) {
    const bool on = m.visible && m.quarrel;
    const bool pad = m.controls == XBJam::EInputKind::Pad;  // KEEP(corner-buttons)
    for (size_t i = 0; i < mQuarrelPrompts.size(); ++i) {
        const quarrel_prompts::SPrompt& prompt = quarrel_prompts::kPrompts[i];
        CHudCanvas::Show(mQuarrelPrompts[i], on && pad && quarrel_prompts::RetShown(prompt, m));
        if (mQuarrelPrompts[i])
            mQuarrelPrompts[i]->SetPosition(XBJam::Vec2{m.promptX, quarrel_prompts::RetY(prompt, m)});
    }
    // 0x821da7f0: the offer shrinks and, at the end, fades as its time runs out.
    CHudCanvas::Show(mpBackup, on && pad && m.promptBackup);
    if (mpBackup) {
        const float scale = kBackupScale + kBackupGrowth * m.backupLeft;
        mpBackup->SetScale(XBJam::Vec2{scale, scale});
        mpBackup->SetOpacity(std::clamp(kBackupFade * m.backupLeft, 0.0f, 1.0f));
    }
    for (size_t i = 0; i < mStrips.size(); ++i) {
        const bool shown = on && i < m.strips.size();
        CHudCanvas::Show(mStrips[i], shown);
        if (!shown || !mStrips[i]) continue;
        const int owner = m.strips[i].owner;
        mStrips[i]->SetFrame(owner >= 0 && owner < 4 ? kStripFrames[owner] : kNoOwnerStripFrame);
        const float margin = XBJam::RetViewMargin();
        mStrips[i]->SetScale(XBJam::Vec2{kStripWidth + 2.0f * margin, kStripHeight});
        mStrips[i]->SetPosition(XBJam::Vec2{m.stripX - 2.0f * margin * (640.0f - m.stripX) / kStripWidth, m.strips[i].y});
    }
    for (size_t i = 0; i < mCorners.size(); ++i) {
        CHudCanvas::Show(mCorners[i], on && m.corners > 0.0f);
        if (!mCorners[i]) continue;
        const bool right = i % 2 == 1, bottom = i >= 2;
        const float margin = XBJam::RetViewMargin(), wide = kCornerScale * static_cast<float>(XBJam::RetViewWidth()) / 1280.0f;
        mCorners[i]->SetPosition(XBJam::Vec2{right ? 1280.0f + margin : -margin, bottom ? 720.0f : 0.0f});
        mCorners[i]->SetScale(XBJam::Vec2{right ? -wide : wide, bottom ? -kCornerScale : kCornerScale});
        mCorners[i]->SetColour(XBJam::Colour{1, 1, 1, m.corners});
    }
    for (size_t i = 0; i < mScores.size(); ++i)
        SyncScore(mScores[i], on && i < m.scoreRows.size() ? &m.scoreRows[i] : nullptr);
}

}  // namespace ui
