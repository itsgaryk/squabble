#pragma once
// Read-only view of the player's copy of Quarrel, whatever form it came in:
// the STFS package file, a zip holding that package (or the extracted files),
// or an already-extracted folder. Converters only ever see this interface.
//
// Paths are relative to the package root and use '/' (for example
// "media/Levels/Q0_Paradise_2Player.txt"). Lookups are case-insensitive, like
// the Xbox 360 file system the game was written for.
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace squabble::importer {

using Bytes = std::vector<std::uint8_t>;

// Told how much of a long step is done (0..1). Returning false cancels it.
using ProgressFunction = std::function<bool(double)>;

// What we know about the source package. Fields are empty when unknown.
struct PackageInfo {
    std::string kind;         // "stfs", "zip", "folder"
    std::string location;     // path given on the command line
    std::string titleId;      // e.g. "584111EA"
    std::string version;      // project version from ArcadeInfo.xml, e.g. "1.0.49.0"
    std::string executableVersion;  // default.xex execution-info version, e.g. "0.0.0.3"
    std::string displayName;  // e.g. "Quarrel"
};

class SourceFileSystem {
public:
    virtual ~SourceFileSystem() = default;

    // Every regular file in the package, sorted.
    const std::vector<std::string>& files() const { return files_; }

    // Exact package spelling of `path` (case-insensitive match), or nullopt.
    std::optional<std::string> resolve(std::string_view path) const;
    bool exists(std::string_view path) const { return resolve(path).has_value(); }

    // Whole file contents, or nullopt if missing/unreadable.
    std::optional<Bytes> read(std::string_view path) const;
    std::optional<std::string> readText(std::string_view path) const;

    // Size of a file in bytes without reading it; 0 if missing or unknown.
    std::uint64_t size(std::string_view path) const;

    // Checks the package against the checksums it carries. True if all is well
    // or the format has none; otherwise sets `error`. A cancelled check returns
    // false and leaves `error` empty.
    virtual bool verify(const ProgressFunction& progress, std::string& error) const;

    const PackageInfo& info() const { return info_; }
    void setInfo(PackageInfo info) { info_ = std::move(info); }

protected:
    // Backends call this once with every file path (any order) after opening.
    void setFiles(std::vector<std::string> files);
    // `path` is always an exact entry of files().
    virtual std::optional<Bytes> readExact(const std::string& path) const = 0;
    virtual std::uint64_t sizeExact(const std::string&) const { return 0; }

private:
    PackageInfo info_;
    std::vector<std::string> files_;
    std::unordered_map<std::string, std::size_t> lowerIndex_;
};

// Opens `path`, detecting whether it is a folder, an STFS package (LIVE/PIRS/CON
// magic) or a zip. A zip holding exactly one STFS package opens that package;
// otherwise the zip contents are used as a folder. On failure returns nullptr
// and sets `error`.
std::unique_ptr<SourceFileSystem> OpenSource(const std::filesystem::path& path,
                                             std::string& error);

// Backends, exposed for tests and for nested containers.
std::unique_ptr<SourceFileSystem> OpenFolder(const std::filesystem::path& path,
                                             std::string& error);
std::unique_ptr<SourceFileSystem> OpenStfsFile(const std::filesystem::path& path,
                                               std::string& error);
std::unique_ptr<SourceFileSystem> OpenStfsMemory(Bytes data, std::string& error);
std::unique_ptr<SourceFileSystem> OpenZip(const std::filesystem::path& path, std::string& error);

// Reads title id and executable version from a XEX2 header (default.xex).
// Returns false if `xex` is not a XEX2 image or lacks execution info.
bool ReadXexInfo(const Bytes& xex, PackageInfo& info);
// Fills titleId, versions and display name from the package's default.xex and
// ArcadeInfo.xml, where present. Keeps fields that are already set.
void FillPackageInfo(const SourceFileSystem& fs, PackageInfo& info);

std::string ToLower(std::string_view s);

}  // namespace squabble::importer
