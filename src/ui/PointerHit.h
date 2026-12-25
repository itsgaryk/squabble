#pragma once
// KEEP(mouse): mouse hit testing for the in-match HUD (the original is
// pad only). Pure geometry on the HUD model, all in the 1280x720 logical
// screen, so it is testable without a renderer or a window.
#include <vector>

#include "ui/HudModel.h"

namespace ui::pointer {

// Window point (0..1 from the top-left, as CPointerInput reports) -> logical
// 1280x720 coordinates through the 16:9 letterbox of a window of the given
// size. False when the point is in the bars (the coordinates are still set).
bool WindowToLogical(float nx, float ny, int windowWidth, int windowHeight, float& x, float& y);

// The visible territory marker nearest to the point within radius, or -1.
int HitTerritory(const std::vector<SHudTerritory>& territories, float x, float y, float radius = 45.0f);

// Cards are laid out as MatchHud draws them (centred row, hud::kCardSpacing apart).
using hud::kCardSpacing;
using hud::kCardHalfWidth;
using hud::kCardHalfHeight;

struct SCardHit {
    int row = -1;   // index into SHudModel::rows
    int card = -1;  // card (letter) within that row
    bool operator==(const SCardHit&) const = default;
};
SCardHit HitCard(const std::vector<SHudCardRow>& rows, float x, float y);

enum class EPrompt {
    None,
    // map
    Select, Deselect, EndTurn, TransferConfirm, TransferCancel,
    // quarrel (GameOption_Quarrel_*)
    SelectLetter, Backspace, ClearWord, Jumble, SubmitWord, Concede, Backup,
    // only without a pad
    Pause, TransferUp, TransferDown,
    // the box that asks first
    ConfirmYes, ConfirmNo,
};
// The on-screen prompt under the point, for the prompts the model shows.
EPrompt HitPrompt(const SHudModel& model, float x, float y);

}  // namespace ui::pointer
