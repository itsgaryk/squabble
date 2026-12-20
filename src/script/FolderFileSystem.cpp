#include "script/ScriptServices.h"

#include <cctype>
#include <fstream>
#include <sstream>
#include <system_error>

namespace script {
namespace {

bool EqualsNoCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

// Resolves each path component, preferring an exact match and falling back to
// a case-insensitive directory scan.
std::optional<std::filesystem::path> Resolve(const std::filesystem::path& root, std::string_view relative) {
    std::filesystem::path current = root;
    std::string part;
    auto step = [&](const std::string& name) -> bool {
        if (name.empty() || name == ".") return true;
        std::error_code ec;
        std::filesystem::path exact = current / name;
        if (std::filesystem::exists(exact, ec)) {
            current = exact;
            return true;
        }
        for (const auto& entry : std::filesystem::directory_iterator(current, ec)) {
            if (EqualsNoCase(entry.path().filename().string(), name)) {
                current = entry.path();
                return true;
            }
        }
        return false;
    };
    for (char c : relative) {
        if (c == '/' || c == '\\') {
            if (!step(part)) return std::nullopt;
            part.clear();
        } else {
            part += c;
        }
    }
    if (!step(part)) return std::nullopt;
    return current;
}

}  // namespace

FolderFileSystem::FolderFileSystem(std::filesystem::path root) : mRoot(std::move(root)) {}

std::optional<std::string> FolderFileSystem::ReadFile(std::string_view path) {
    auto resolved = Resolve(mRoot, path);
    if (!resolved) return std::nullopt;
    std::ifstream in(*resolved, std::ios::binary);
    if (!in) return std::nullopt;
    std::ostringstream data;
    data << in.rdbuf();
    return data.str();
}

}  // namespace script
