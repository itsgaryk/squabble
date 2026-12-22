#pragma once
// When a match gives one of the play pal's once-only tips (script::CPlayPalTips::Once).
#include <string>

namespace app::match {

// Told once a profile that LT and RT together concede. Until then they don't.
bool RetConcedeKnown();
// The player on this machine has not decided anything for a while: called in the selecting
// states, which start the wait again as they are entered.
void ResetIdleTip();
void UpdateIdleTip(float dt);
// The game leaves a quarrel.
void TipAfterQuarrel();
// The letters of a quarrel can be picked, or can be again.
void TipForWord();
// The tutorial names its word again when nothing has been handed in for a while.
void UpdateWordTip(float dt);
// The tutorial tells how to take a letter back once a wrong one was picked.
void TipForLetter(const std::string& word);

}  // namespace app::match
