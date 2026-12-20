#pragma once
// Pure conversion functions behind the data converters, exposed for tests.
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "engine/data/Dictionary.h"
#include "engine/data/LevelData.h"
#include "engine/data/LittlePersonAnimation.h"
#include "engine/data/StringTable.h"

namespace squabble::importer::data {

// media/Levels/*.txt -> Level. Unknown elements/attributes go to `warnings`.
bool ParseLevel(std::string_view text, std::string_view name, engine::data::Level& level,
                std::vector<std::string>& warnings, std::string& error);

// media/LittlePeople/*.txt -> animation.
bool ParseLittlePerson(std::string_view text, std::string_view name,
                       engine::data::LittlePersonAnimation& anim,
                       std::vector<std::string>& warnings, std::string& error);

enum class WordListEncoding { Latin1, Cp850 };

// Word list text (+ optional big-endian float ratings, one per word) -> entries.
bool ParseWordList(std::string_view text, std::span<const std::uint8_t> ratings,
                   WordListEncoding encoding, std::vector<engine::data::Dictionary::Entry>& entries,
                   std::vector<std::string>& warnings, std::string& error);

// GameText (UTF-16LE "Key\tValue" records separated by CRLF) -> table.
bool ParseGameText(std::span<const std::uint8_t> bytes, engine::data::StringTable& table,
                   std::vector<std::string>& warnings, std::string& error);

}  // namespace squabble::importer::data
