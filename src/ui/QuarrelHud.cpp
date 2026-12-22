#include "ui/QuarrelHud.h"

#include <algorithm>
#include <string>

#include "render/BitmapText.h"
#include "render/Sprite.h"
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
    for (size_t i = 0; i < mQuarrelPrompts.size(); ++i) {
        const quarrel_prompts::SPrompt& prompt = quarrel_prompts::kPrompts[i];
        CHudCanvas::Show(mQuarrelPrompts[i], on && quarrel_prompts::RetShown(prompt, m));
        if (mQuarrelPrompts[i])
            mQuarrelPrompts[i]->SetPosition(XBJam::Vec2{m.promptX, quarrel_prompts::RetY(prompt, m)});
    }
    // 0x821da7f0: the offer shrinks and, at the end, fades as its time runs out.
    CHudCanvas::Show(mpBackup, on && m.promptBackup);
    if (mpBackup) {
        const float scale = kBackupScale + kBackupGrowth * m.backupLeft;
        mpBackup->SetScale(XBJam::Vec2{scale, scale});
        mpBackup->SetOpacity(std::clamp(kBackupFade * m.backupLeft, 0.0f, 1.0f));
    }
    for (size_t i = 0; i < mScores.size(); ++i)
        SyncScore(mScores[i], on && i < m.scoreRows.size() ? &m.scoreRows[i] : nullptr);
}

}  // namespace ui
