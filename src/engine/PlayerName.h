#pragma once
// The name the player chose, in the Settings menu or in the launcher. The
// console showed the Xbox gamertag; squabble keeps a name of its own in the
// profile's second save slot, which the original leaves unused.
#include <cstddef>
#include <string>
#include <string_view>

namespace XBJam {

class CTitleStorage;

constexpr std::size_t kMaxPlayerName = 15;  // characters, as in a gamertag

// The character as the game's fonts can show it in a name: itself, a stand-in
// (an unaccented letter, a plain quote), or 0 when there is none.
char32_t PlayerNameChar(char32_t c);

// Adds a character if the font has it and there is room. No space goes first or after another.
bool AppendToPlayerName(std::u32string& name, char32_t c);

std::u32string PlayerNameFromUtf8(std::string_view utf8);
std::string PlayerNameToUtf8(std::u32string_view name);
// The name as it is saved: only what AppendToPlayerName takes, with no space at the end.
std::string CleanPlayerName(std::string_view utf8);

// Empty when no name was chosen.
std::string LoadPlayerName(const CTitleStorage& storage);
bool SavePlayerName(const CTitleStorage& storage, std::string_view utf8);

} // namespace XBJam
