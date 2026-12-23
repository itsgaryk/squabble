#pragma once
// Everything the launcher does with the player's game file and the imported
// assets, without any window: check the file, import it, and tell whether an
// assets folder is ready to play.
#include <filesystem>
#include <memory>
#include <string>

#include "core/SourceFileSystem.h"

namespace squabble::importer {

constexpr const char* kQuarrelTitleId = "584111EA";

// Opens the game file, zipped or not, and checks that it is Quarrel, complete
// and undamaged. On failure returns nullptr with a sentence for the player in
// `error`, which stays empty when `progress` cancelled the check.
std::unique_ptr<SourceFileSystem> OpenGame(const std::filesystem::path& path, const ProgressFunction& progress,
                                           std::string& error);

enum class AssetState {
    Missing,   // nothing imported there
    Outdated,  // imported by another version of the importer
    Damaged,   // files missing or cut short, or the import had errors
    Ready,
};
// Compares the folder with its manifest. `detail` says what is wrong with a damaged one.
AssetState CheckAssets(const std::filesystem::path& folder, std::string* detail = nullptr);

// Imports `source` into `folder`. It works in "<folder>.new" and swaps the two
// only when everything is converted and checked, so a failed or cancelled import
// leaves what was there. On failure `error` is as for OpenGame.
bool InstallAssets(const SourceFileSystem& source, const std::filesystem::path& folder,
                   const ProgressFunction& progress, std::string& error);

}  // namespace squabble::importer
