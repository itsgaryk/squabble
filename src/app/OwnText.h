#pragma once
// The few texts squabble shows that the original's game text does not have.
#include <string>

#include "engine/data/StringTable.h"

namespace app {

// Adds them to `table`, in German or in English.
void AddOwnText(engine::data::StringTable& table, bool german);

// The key of what the play pal says instead of `key` when buttons are on the screen, or `key` itself.
std::string PressTextKey(const engine::data::StringTable& table, const std::string& key);

}  // namespace app
