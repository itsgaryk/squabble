#pragma once
// The few texts squabble shows that the original's game text does not have.
#include "engine/data/StringTable.h"

namespace app {

// Adds them to `table`, in German or in English.
void AddOwnText(engine::data::StringTable& table, bool german);

}  // namespace app
