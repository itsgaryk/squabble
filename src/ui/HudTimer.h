#pragma once
// The quarrel's clock. CTimer (Reset 0x821c4538): 30.99 s, slides in to (656, 97) from
// (656, -208) over 0.45 s; cues Timer_Countdown, Timer_Warning, Timer_Panic.
#include "ui/HudModel.h"

namespace XBJam {
class CBitmapText;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

class CHudTimer {
public:
    explicit CHudTimer(CHudCanvas& canvas);
    void Sync(const SHudModel& m);

private:
    XBJam::CBitmapText* mpTimer = nullptr;
};

}  // namespace ui
