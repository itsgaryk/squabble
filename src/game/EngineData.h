#pragma once
// Bridges from the imported asset formats (src/engine/data, written by
// squabble-import) to the game-logic types.
#include <string>

#include "engine/data/Dictionary.h"
#include "engine/data/LevelData.h"
#include "game/Map.h"
#include "game/WordList.h"

namespace game {

// Fills a CWordList from Text/WordList.dict and Text/MaxWordList.dict.
void LoadWordList(CWordList& wordList, const engine::data::Dictionary& words,
                  const engine::data::Dictionary& maxWords);

// The territories of an imported level (Levels/<name>.json), in file order.
SLevelData LevelDataFromLevel(const engine::data::Level& level);

}  // namespace game
