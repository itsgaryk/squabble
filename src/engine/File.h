#pragma once
// XBJam::CFile (CFile::Load at 0x822064c8): whole-file
// resource loading.
//
// The original builds "game:\media\" + name, turns '/' into '\' (0x822063d8),
// opens the file with CreateFile, reads it into a new buffer (or a buffer the
// caller supplies) and optionally reads asynchronously. Every data file the
// game opens goes through here or through XUI's "file://game:/..." URLs.
//
// Squabble resolves the same names against the imported asset folder
// (platform::AssetRoot(), which mirrors game:\media\ because the importer
// drops the leading "media/"). Lookups are case-insensitive like the Xbox file
// system, so "Models/Textures/Transparency.txt" finds
// "models/textures/transparency.txt".
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace XBJam {

class CFile {
public:
    // 0x822064c8. Returns false and logs "Failed to open file '%s'" when the
    // file is missing or unreadable.
    bool Load(std::string_view name);
    void Unload();

    const std::uint8_t* RetData() const { return mData.data(); }
    std::size_t RetSize() const { return mData.size(); }
    const std::vector<std::uint8_t>& RetBuffer() const { return mData; }
    bool RetLoaded() const { return mLoaded; }

    // Strips "game:\media\" / "game:\" / "file://game:/" prefixes and turns
    // backslashes into '/'.
    static std::string NormaliseName(std::string_view name);
    // Asset folder used by Resolve; defaults to platform::AssetRoot().
    static void SetAssetRoot(std::filesystem::path root);
    static std::filesystem::path AssetRoot();
    // Full path of an asset; matches each component case-insensitively when
    // the exact spelling does not exist. Returns the exact join if nothing
    // matches.
    static std::filesystem::path Resolve(std::string_view name);
    static bool Exists(std::string_view name);
    // Convenience: whole file, empty on failure.
    static std::vector<std::uint8_t> ReadAll(std::string_view name, bool* ok = nullptr);

private:
    std::vector<std::uint8_t> mData;
    bool mLoaded = false;
};

} // namespace XBJam
