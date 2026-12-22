#pragma once
// The badge of a cup or challenge level that Game.StartLevelCermony and EndLevelCermony bring in
// from above: a CAvatar with the level's picture in it (0x821a25d8), or the opponent of a
// showdown (0x821a25c0), in the colour of the medal.

namespace app::match {

// The medal that the profile holds for the level of this match, an EMedal.
int RetBestMedal();

void UpdateLevelPanel(float dt);
void ForgetLevelPanel();

}  // namespace app::match
