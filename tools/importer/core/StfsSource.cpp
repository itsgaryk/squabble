// STFS (LIVE/PIRS/CON) package reader. Implemented in a follow-up change.
#include "core/SourceFileSystem.h"

namespace squabble::importer {

std::unique_ptr<SourceFileSystem> OpenStfsFile(const std::filesystem::path& path,
                                               std::string& error) {
    error = path.string() + ": STFS packages are not supported yet; extract the package first";
    return nullptr;
}

std::unique_ptr<SourceFileSystem> OpenStfsMemory(Bytes, std::string& error) {
    error = "STFS packages are not supported yet";
    return nullptr;
}

}  // namespace squabble::importer
