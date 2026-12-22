#include "ui/QuarrelHud.h"

#include <string>

#include "render/BitmapText.h"
#include "ui/HudCanvas.h"

namespace ui {

// ESTIMATE: the scales and the places of the message and status lines (CQuarrel 0x821dda78).
CQuarrelHud::CQuarrelHud(CHudCanvas& canvas) {
    static const char* const kQuarrelKeys[] = {
        "GameOption_Quarrel_SelectLetter", "GameOption_Quarrel_Backspace", "GameOption_Quarrel_ClearWord",
        "GameOption_Quarrel_JumbleLetters", "GameOption_Quarrel_SubmitWord", "GameOption_Quarrel_Concede"};
    float y = hud::kQuarrelPromptY;
    for (const char* key : kQuarrelKeys) {
        mQuarrelPrompts.push_back(canvas.MakeText(key, hud::kPromptX, y, 0.3f, 4, kPromptDepth));
        y += 30.0f;
    }
    mpMessage = canvas.MakeText("", 640.0f, 300.0f, 0.5f, 5, kPromptDepth);
    mpStatus = canvas.MakeText("", 640.0f, 200.0f, 0.4f, 5, kPromptDepth);
    mpBackup = canvas.MakeText("GameOption_PlayPowerups", hud::kPromptX, hud::kBackupPromptY, 0.3f, 4, kPromptDepth);
}

void CQuarrelHud::Sync(const SHudModel& m) {
    const bool on = m.visible && m.quarrel;
    for (XBJam::CBitmapText* t : mQuarrelPrompts) CHudCanvas::Show(t, on && m.quarrelPrompts);
    CHudCanvas::Show(mpBackup, on && m.quarrelPrompts && m.promptBackup);
    CHudCanvas::SetText(mpMessage, on ? m.message : std::string());
    CHudCanvas::SetText(mpStatus, on ? m.status : std::string());
}

}  // namespace ui
