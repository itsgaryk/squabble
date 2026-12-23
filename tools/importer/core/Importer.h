#pragma once
// Import driver: runs every registered converter over a source package and
// writes manifest.json describing the result.
#include <filesystem>
#include <string>
#include <vector>

#include "core/Converter.h"
#include "core/SourceFileSystem.h"

namespace squabble::importer {

constexpr int kManifestFormat = 1;
constexpr const char* kManifestName = "manifest.json";

// Changes whenever the importer's sources do (a hash of them, made by CMake), so
// that assets made by an older importer can be told apart. In manifest.json.
std::string ImporterId();

struct ImportOptions {
    bool verbose = false;
    // Only convert package paths matching one of these globs (all when empty).
    std::vector<std::string> only;
    // Called often, sometimes from another thread but never from two at once.
    ProgressFunction progress;
    // Fail when the sound can't be converted (no ffmpeg) instead of warning.
    bool requireAudio = false;
};

struct ImportReport {
    std::size_t converted = 0;   // files a converter handled successfully
    std::size_t failed = 0;      // files whose converter returned false
    std::vector<std::string> unhandled;  // package files no converter claimed
    std::vector<std::string> warnings;
    std::vector<std::string> errors;
    bool cancelled = false;
    bool ok() const { return !cancelled && failed == 0 && errors.empty(); }
};

ImportReport RunImport(const SourceFileSystem& source, const std::filesystem::path& outRoot,
                       const ImportOptions& options = {});

}  // namespace squabble::importer
