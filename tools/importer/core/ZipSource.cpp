// Zip reader. Implemented in a follow-up change.
#include "core/SourceFileSystem.h"

namespace squabble::importer {

std::unique_ptr<SourceFileSystem> OpenZip(const std::filesystem::path& path, std::string& error) {
    error = path.string() + ": zip input is not supported yet; extract it first";
    return nullptr;
}

}  // namespace squabble::importer
