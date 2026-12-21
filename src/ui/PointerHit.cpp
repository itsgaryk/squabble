#include "ui/PointerHit.h"

#include <algorithm>
#include <cmath>

#include "render/Viewport.h"

namespace ui::pointer {

namespace {

constexpr float kPromptLeft = 0.0f;
constexpr float kPromptRight = hud::kPromptRight;  // left-aligned prompt text
constexpr float kPromptHalfHeight = hud::kPromptHalfHeight;

bool InPromptRow(float x, float y, float rowY) {
    return x >= kPromptLeft && x <= kPromptRight && std::fabs(y - rowY) <= kPromptHalfHeight;
}

}  // namespace

bool WindowToLogical(float nx, float ny, int windowWidth, int windowHeight, float& x, float& y) {
    const float w = static_cast<float>(std::max(windowWidth, 1)), h = static_cast<float>(std::max(windowHeight, 1));
    float boxW = w, boxH = w / XBJam::kLogicalAspect;
    if (boxH > h) {
        boxH = h;
        boxW = h * XBJam::kLogicalAspect;
    }
    const float left = 0.5f * (w - boxW), top = 0.5f * (h - boxH);
    x = (nx * w - left) / boxW * XBJam::kLogicalWidth;
    y = (ny * h - top) / boxH * XBJam::kLogicalHeight;
    return x >= 0.0f && x <= XBJam::kLogicalWidth && y >= 0.0f && y <= XBJam::kLogicalHeight;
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
        const float n = static_cast<float>(row.letters.size());
        if (n <= 0.0f || std::fabs(y - row.y) > kCardHalfHeight) continue;
        const float x0 = 640.0f - kCardSpacing * (n - 1.0f) * 0.5f;
        const int i = static_cast<int>(std::lround((x - x0) / kCardSpacing));
        if (i < 0 || i >= static_cast<int>(row.letters.size())) continue;
        if (std::fabs(x - (x0 + kCardSpacing * static_cast<float>(i))) <= kCardHalfWidth) return {static_cast<int>(r), i};
    }
    return {};
}

EPrompt HitPrompt(const SHudModel& m, float x, float y) {
    if (!m.visible) return EPrompt::None;
    if (m.quarrel) {
        if (!m.quarrelPrompts) return EPrompt::None;
        static const EPrompt kOrder[] = {EPrompt::SelectLetter, EPrompt::Backspace, EPrompt::ClearWord,
                                         EPrompt::Jumble, EPrompt::SubmitWord, EPrompt::Concede};
        float rowY = hud::kQuarrelPromptY;  // CMatchHud: first prompt y, 30 apart
        for (EPrompt p : kOrder) {
            if (InPromptRow(x, y, rowY)) return p;
            rowY += hud::kQuarrelPromptStep;
        }
        if (m.promptBackup && InPromptRow(x, y, hud::kBackupPromptY)) return EPrompt::Backup;
        return EPrompt::None;
    }
    if (m.promptTransfer) {
        if (InPromptRow(x, y, 350.0f)) return EPrompt::TransferConfirm;
        if (InPromptRow(x, y, 385.0f)) return EPrompt::TransferCancel;
        return EPrompt::None;
    }
    if (m.promptEndTurn && m.promptEndTurnCentre && std::fabs(x - 640.0f) <= 160.0f && std::fabs(y - 360.0f) <= 30.0f)
        return EPrompt::EndTurn;
    if (m.promptSelect && InPromptRow(x, y, 315.0f)) return EPrompt::Select;
    if (m.promptDeselect && InPromptRow(x, y, 350.0f)) return EPrompt::Deselect;
    if (m.promptEndTurn && !m.promptEndTurnCentre && InPromptRow(x, y, 385.0f)) return EPrompt::EndTurn;
    return EPrompt::None;
}

}  // namespace ui::pointer
