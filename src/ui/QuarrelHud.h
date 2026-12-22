#pragma once
// The quarrel screen's texts: the GameOption_Quarrel_* prompts (0x821d86f4..0x821d8a34),
// the Call Backup prompt, the message ("Not Enough Troops!") and the status line.
#include <vector>

#include "ui/HudModel.h"

namespace XBJam {
class CBitmapText;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

class CQuarrelHud {
public:
    explicit CQuarrelHud(CHudCanvas& canvas);
    void Sync(const SHudModel& m);

private:
    std::vector<XBJam::CBitmapText*> mQuarrelPrompts;
    XBJam::CBitmapText* mpBackup = nullptr;
    XBJam::CBitmapText* mpMessage = nullptr;
    XBJam::CBitmapText* mpStatus = nullptr;
};

}  // namespace ui
