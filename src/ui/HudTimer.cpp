#include "ui/HudTimer.h"

#include <string>

#include "ui/HudCanvas.h"

namespace ui {

CHudTimer::CHudTimer(CHudCanvas& canvas) {
    // CTimer 0x821c4538: (656, 97) once it has slid in. ESTIMATE: the scale and the missing slide.
    mpTimer = canvas.MakeText("", 656.0f, 97.0f, 0.6f, 5, kPromptDepth);
}

void CHudTimer::Sync(const SHudModel& m) {
    const bool on = m.visible;  // in a quarrel, or the clock of a timed turn on the map
    if (on && m.timer >= 0.0f) {
        CHudCanvas::SetText(mpTimer, std::to_string(static_cast<int>(m.timer)));
    } else {
        CHudCanvas::SetText(mpTimer, std::string());
    }
}

}  // namespace ui
