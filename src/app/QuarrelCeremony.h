#pragma once
// What the quarrel's ceremonies show over the screen beside the scripts' own texts: the bottom
// info bar with the word definitions (ui::CCeremonyHud), the deaths, and the players' badges.

#include <string>

namespace app::match {

// A word's definition as the info bar lays it out (0x821abca8).
std::string RetDefinitionLine(const std::string& word);

// Every frame, paused or not: takes the effects the Quarrel.* script calls queued.
void UpdateCeremonyFx(float dt);

// The info bar's line about the words that take every letter of the rack; empty if there are none.
std::string RetAnagramLine(const std::string& rack);

void UpdateLightRays();  // every frame of a match
void ForgetLightRays();

}  // namespace app::match
