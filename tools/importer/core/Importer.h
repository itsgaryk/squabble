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

struct ImportOptions {
    bool verbose = false;
    // Only convert package paths matching one of these globs (all when empty).
    std::vector<std::string> only;
};

struct ImportReport {
    std::size_t converted = 0;   // files a converter handled successfully
    std::size_t failed = 0;      // files whose converter returned false
    std::vector<std::string> unhandled;  // package files no converter claimed
    std::vector<std::string> warnings;
    std::vector<std::string> errors;
    bool ok() const { return failed == 0 && errors.empty(); }
};

ImportReport RunImport(const SourceFileSystem& source, const std::filesystem::path& outRoot,
                       const ImportOptions& options = {});

}  // namespace squabble::importer
