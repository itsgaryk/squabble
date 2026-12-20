#include "engine/File.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <optional>

#include "engine/Debug.h"
#include "platform/Platform.h"

namespace XBJam {
namespace fs = std::filesystem;

namespace {
std::optional<fs::path> g_assetRoot;

bool StartsWithNoCase(std::string_view s, std::string_view prefix) {
    if (s.size() < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(s[i])) !=
            std::tolower(static_cast<unsigned char>(prefix[i])))
            return false;
    return true;
}

bool EqualNoCase(std::string_view a, std::string_view b) {
    return a.size() == b.size() && StartsWithNoCase(a, b);
}
} // namespace

std::string CFile::NormaliseName(std::string_view name) {
    std::string s(name);
    std::replace(s.begin(), s.end(), '\\', '/');
    for (std::string_view prefix : {"file://game:/", "game:/media/", "game:/"}) {
        if (StartsWithNoCase(s, prefix)) {
            s.erase(0, prefix.size());
            break;
        }
    }
    if (StartsWithNoCase(s, "media/")) s.erase(0, 6);
    while (!s.empty() && s.front() == '/') s.erase(0, 1);
    return s;
}

void CFile::SetAssetRoot(fs::path root) { g_assetRoot = std::move(root); }

fs::path CFile::AssetRoot() {
    if (g_assetRoot) return *g_assetRoot;
    return fs::path(platform::AssetRoot());
}

fs::path CFile::Resolve(std::string_view name) {
    const fs::path root = AssetRoot();
    const fs::path relative(NormaliseName(name));
    fs::path exact = root / relative;
    std::error_code ec;
    if (fs::exists(exact, ec)) return exact;

    fs::path current = root;
    for (const fs::path& part : relative) {
        fs::path next = current / part;
        if (!fs::exists(next, ec)) {
            bool found = false;
            for (fs::directory_iterator it(current, ec), end; !ec && it != end; it.increment(ec)) {
                if (EqualNoCase(it->path().filename().string(), part.string())) {
                    next = it->path();
                    found = true;
                    break;
                }
            }
            if (!found) return exact;
        }
        current = next;
    }
    return current;
}

bool CFile::Exists(std::string_view name) {
    std::error_code ec;
    return fs::is_regular_file(Resolve(name), ec);
}

// 0x822064c8 CFile::Load
bool CFile::Load(std::string_view name) {
    Unload();
    Debug_SetChannel("CFile::Load");
    Debug_Printf("Load %.*s", static_cast<int>(name.size()), name.data());
    const fs::path path = Resolve(name);
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        Debug_SetChannel("CFile");
        Debug_Printf("Failed to open file '%s'", path.string().c_str());
        return false;
    }
    in.seekg(0, std::ios::end);
    const std::streamoff size = in.tellg();
    in.seekg(0, std::ios::beg);
    mData.resize(size > 0 ? static_cast<size_t>(size) : 0);
    if (!mData.empty() && !in.read(reinterpret_cast<char*>(mData.data()), size)) {
        Debug_SetChannel("CFile");
        Debug_Printf("Failed to read file '%s'", path.string().c_str());
        mData.clear();
        return false;
    }
    mLoaded = true;
    return true;
}

void CFile::Unload() {
    mData.clear();
    mData.shrink_to_fit();
    mLoaded = false;
}

std::vector<std::uint8_t> CFile::ReadAll(std::string_view name, bool* ok) {
    CFile file;
    bool loaded = file.Load(name);
    if (ok) *ok = loaded;
    return loaded ? std::move(file.mData) : std::vector<std::uint8_t>{};
}

} // namespace XBJam
