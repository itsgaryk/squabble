#pragma once
// One frame of the local player's input during a match: pad, keyboard and mouse.
#include <string>

#include "game/PlayerHuman.h"
#include "ui/HudModel.h"

namespace app::match {

struct SInput {
    bool a = false, b = false, x = false, y = false, lb = false, rb = false, start = false;
    bool ltHeld = false, rtHeld = false;
    int dx = 0, dy = 0;
    bool deleteHeld = false;  // B or its keys
    int heldX = 0;            // left or right held
    game::SMapInput map;      // held directions, for the selector on the map
    bool mapPressed = false;  // one of them came from InjectButton
    bool backspace = false, enter = false;
    // KEEP(corner-buttons): the keys that do what the buttons do, besides those of the pad's.
    bool endTurn = false, shuffle = false, clear = false;
    std::string typed;
    ui::EConfirm confirmed = ui::EConfirm::None;  // the box asked, and the answer was yes (MatchConfirm.h)
    // Mouse (squabble addition): logical 1280x720 position, set when the
    // pointer moved (hover) or a left click landed this frame.
    bool hover = false, click = false;
    float px = 0.0f, py = 0.0f;
    bool Any() const {
        return hover || click || a || b || x || y || lb || rb || start || dx || dy || backspace || enter || !typed.empty();
    }
};

// Reads the pads, the keyboard and the mouse, plus the presses CMatchHost was given
// (InjectButton, InjectText, PushPointer).
SInput ReadInput();

}  // namespace app::match
