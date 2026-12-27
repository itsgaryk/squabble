#pragma once
// KEEP(version): the game's version and its date, on the main menu (cmake/Version.cmake).
#include <string>
#include <string_view>

namespace app {

extern const std::string_view kVersion;      // "1.252", or empty in a build that doesn't know it
extern const std::string_view kVersionDate;  // "2026-12-27"

// "Version 1.252 - 27 Dec 2026". Empty without a version.
std::string RetVersionLine(std::string_view version, std::string_view date, bool german);

}  // namespace app
