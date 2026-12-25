#include "ui/PointerHit.h"

#include <algorithm>
#include <cmath>

#include "render/Viewport.h"
#include "ui/ConfirmBox.h"
#include "ui/CornerButtons.h"
#include "ui/QuarrelHud.h"

namespace ui::pointer {

namespace {

constexpr float kPromptLeft = 0.0f;
constexpr float kPromptRight = hud::kPromptRight;  // left-aligned prompt text
constexpr float kPromptHalfHeight = hud::kPromptHalfHeight;
// The mouse is squabble's own (KEEP(mouse)), and so are the sizes of what it can click.
constexpr float kQuarrelPromptWidth = 280.0f;
constexpr float kCentrePromptHalfWidth = 160.0f;
constexpr float kCentrePromptHalfHeight = 30.0f;

constexpr float kButtonMargin = 4.0f;  // half of what is between two of them

bool InPromptRow(float x, float y, float rowY) {
    return x >= kPromptLeft && x <= kPromptRight && std::fabs(y - rowY) <= kPromptHalfHeight;
}

}  // namespace

bool WindowToLogical(float nx, float ny, int windowWidth, int windowHeight, float& x, float& y) {
    const float w = static_cast<float>(std::max(windowWidth, 1)), h = static_cast<float>(std::max(windowHeight, 1));
    const float view = static_cast<float>(XBJam::ComputeViewWidth(windowWidth, windowHeight));
    const float scale = std::max(view / w, XBJam::kLogicalHeight / h);  // logical pixels to one of the window's
    x = (nx - 0.5f) * w * scale + 0.5f * XBJam::kLogicalWidth;
    y = (ny - 0.5f) * h * scale + 0.5f * XBJam::kLogicalHeight;
    return std::fabs(x - 0.5f * XBJam::kLogicalWidth) <= 0.5f * view && y >= 0.0f && y <= XBJam::kLogicalHeight;
}

int HitTerritory(const std::vector<SHudTerritory>& territories, float x, float y, float radius) {
    int best = -1;
    float bestDist = radius * radius;
    for (size_t i = 0; i < territories.size(); ++i) {
        const SHudTerritory& t = territories[i];
        if (!t.visible) continue;
        const float dx = t.x - x, dy = t.y - y;
        const float d = dx * dx + dy * dy;
        if (d <= bestDist) {
            bestDist = d;
            best = static_cast<int>(i);
        }
    }
    return best;
}

SCardHit HitCard(const std::vector<SHudCardRow>& rows, float x, float y) {
    for (size_t r = 0; r < rows.size(); ++r) {
        const SHudCardRow& row = rows[r];
        if (row.held || row.letters.empty() || std::fabs(y - row.y) > kCardHalfHeight * row.scale) continue;
        const int i = static_cast<int>(std::lround((x - RetCardX(row, 0)) / row.spacing));
        if (i < 0 || i >= static_cast<int>(row.letters.size())) continue;
        if (std::fabs(x - RetCardX(row, i)) <= kCardHalfWidth * row.scale) return {static_cast<int>(r), i};
    }
    return {};
}

EPrompt HitPrompt(const SHudModel& m, float x, float y) {
    if (!m.visible) return EPrompt::None;
    if (m.confirm != EConfirm::None) {
        if (confirm_box::kYes.Contains(x, y, kButtonMargin)) return EPrompt::ConfirmYes;
        if (confirm_box::kNo.Contains(x, y, kButtonMargin)) return EPrompt::ConfirmNo;
        return EPrompt::None;
    }
    if (m.controls != XBJam::EInputKind::Pad) {
        for (const SCornerButton& b : RetCornerButtons(m))
            if (b.rect.Contains(x, y, kButtonMargin)) return b.action;
        return EPrompt::None;
    }
    if (m.quarrel) {
        if (m.promptBackup && std::fabs(x - quarrel_prompts::kBackupX) <= kCentrePromptHalfWidth &&
            std::fabs(y - quarrel_prompts::kBackupY) <= kCentrePromptHalfHeight)
            return EPrompt::Backup;
        if (!m.quarrelPrompts) return EPrompt::None;
        for (const quarrel_prompts::SPrompt& prompt : quarrel_prompts::kPrompts)
            if (quarrel_prompts::RetShown(prompt, m) && x >= m.promptX && x <= m.promptX + kQuarrelPromptWidth &&
                std::fabs(y - quarrel_prompts::RetY(prompt, m)) <= kPromptHalfHeight)
                return prompt.action;
        return EPrompt::None;
    }
    if (m.promptTransfer) {
        if (InPromptRow(x, y, hud::kPromptDeselectY)) return EPrompt::TransferConfirm;
        if (InPromptRow(x, y, hud::kPromptCancelY)) return EPrompt::TransferCancel;
        return EPrompt::None;
    }
    if (m.promptEndTurn && m.promptEndTurnCentre && std::fabs(x - 640.0f) <= kCentrePromptHalfWidth &&
        std::fabs(y - 360.0f) <= kCentrePromptHalfHeight)
        return EPrompt::EndTurn;
    if (m.promptSelect && InPromptRow(x, y, hud::kPromptSelectY)) return EPrompt::Select;
    if (m.promptDeselect && InPromptRow(x, y, hud::kPromptDeselectY)) return EPrompt::Deselect;
    if (m.promptEndTurn && !m.promptEndTurnCentre && InPromptRow(x, y, hud::kPromptEndTurnY)) return EPrompt::EndTurn;
    return EPrompt::None;
}

}  // namespace ui::pointer
