#include "core/SourceFileSystem.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace squabble::importer {

std::string ToLower(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

void SourceFileSystem::setFiles(std::vector<std::string> files) {
    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    files_ = std::move(files);
    lowerIndex_.clear();
    for (std::size_t i = 0; i < files_.size(); ++i) lowerIndex_.emplace(ToLower(files_[i]), i);
}

std::optional<std::string> SourceFileSystem::resolve(std::string_view path) const {
    std::string key = ToLower(path);
    std::replace(key.begin(), key.end(), '\\', '/');
    while (!key.empty() && key.front() == '/') key.erase(0, 1);
    auto it = lowerIndex_.find(key);
    if (it == lowerIndex_.end()) return std::nullopt;
    return files_[it->second];
}

std::optional<Bytes> SourceFileSystem::read(std::string_view path) const {
    auto exact = resolve(path);
    if (!exact) return std::nullopt;
    return readExact(*exact);
}

std::optional<std::string> SourceFileSystem::readText(std::string_view path) const {
    auto bytes = read(path);
    if (!bytes) return std::nullopt;
    return std::string(bytes->begin(), bytes->end());
}

std::uint64_t SourceFileSystem::size(std::string_view path) const {
    auto exact = resolve(path);
    return exact ? sizeExact(*exact) : 0;
}

bool SourceFileSystem::verify(const ProgressFunction&, std::string&) const { return true; }

// ---------------------------------------------------------------- folder

namespace {

class FolderSource final : public SourceFileSystem {
public:
    explicit FolderSource(std::filesystem::path root) : root_(std::move(root)) {}

    bool scan(std::string& error) {
        std::error_code ec;
        std::vector<std::string> files;
        for (auto it = std::filesystem::recursive_directory_iterator(root_, ec);
             !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            files.push_back(std::filesystem::relative(it->path(), root_, ec).generic_string());
        }
        if (ec) {
            error = "cannot scan folder " + root_.string() + ": " + ec.message();
            return false;
        }
        setFiles(std::move(files));
        return true;
    }

protected:
    std::optional<Bytes> readExact(const std::string& path) const override {
        std::ifstream f(root_ / std::filesystem::path(path), std::ios::binary);
        if (!f) return std::nullopt;
        f.seekg(0, std::ios::end);
        auto size = f.tellg();
        if (size < 0) return std::nullopt;
        f.seekg(0);
        Bytes data(static_cast<std::size_t>(size));
        f.read(reinterpret_cast<char*>(data.data()), size);
        if (!f) return std::nullopt;
        return data;
    }
    std::uint64_t sizeExact(const std::string& path) const override {
        std::error_code ec;
        auto n = std::filesystem::file_size(root_ / std::filesystem::path(path), ec);
        return ec ? 0 : static_cast<std::uint64_t>(n);
    }

private:
    std::filesystem::path root_;
};

std::uint32_t Be32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3];
}

}  // namespace

std::unique_ptr<SourceFileSystem> OpenFolder(const std::filesystem::path& path,
                                             std::string& error) {
    auto fs = std::make_unique<FolderSource>(path);
    if (!fs->scan(error)) return nullptr;
    PackageInfo info;
    info.kind = "folder";
    info.location = path.string();
    FillPackageInfo(*fs, info);
    fs->setInfo(std::move(info));
    return fs;
}

// ---------------------------------------------------------------- XEX

namespace {

// Value of attribute `name` in `text`, or empty. Good enough for ArcadeInfo.xml.
std::string FindAttribute(const std::string& text, const std::string& name) {
    std::string key = name + "=\"";
    std::size_t at = text.find(key);
    if (at == std::string::npos) return {};
    at += key.size();
    std::size_t end = text.find('"', at);
    return end == std::string::npos ? std::string() : text.substr(at, end - at);
}

}  // namespace

void FillPackageInfo(const SourceFileSystem& fs, PackageInfo& info) {
    if (auto xex = fs.read("default.xex")) {
        PackageInfo x;
        if (ReadXexInfo(*xex, x)) {
            if (info.titleId.empty()) info.titleId = x.titleId;
            if (info.executableVersion.empty()) info.executableVersion = x.executableVersion;
        }
    }
    // ArcadeInfo.xml is UTF-16LE; its characters are ASCII, so drop the zero bytes.
    if (auto arcade = fs.read("ArcadeInfo.xml")) {
        std::string text;
        for (std::uint8_t b : *arcade)
            if (b != 0 && b < 0x80) text.push_back(static_cast<char>(b));
        if (info.version.empty()) info.version = FindAttribute(text, "projectVersion");
        std::size_t title = text.find("<TitleInfo");
        if (info.displayName.empty() && title != std::string::npos)
            info.displayName = FindAttribute(text.substr(title), "Name");
    }
}

bool ReadXexInfo(const Bytes& xex, PackageInfo& info) {
    // XEX2 header: magic, module flags, PE data offset, reserved, security info
    // offset, optional header count, then {key, value} pairs. Key 0x00040006 is
    // the execution info: media id, version, base version, title id, ...
    if (xex.size() < 0x18 || std::memcmp(xex.data(), "XEX2", 4) != 0) return false;
    std::uint32_t count = Be32(&xex[0x14]);
    for (std::uint32_t i = 0; i < count; ++i) {
        std::size_t at = 0x18 + std::size_t(i) * 8;
        if (at + 8 > xex.size()) return false;
        std::uint32_t key = Be32(&xex[at]);
        std::uint32_t value = Be32(&xex[at + 4]);
        if (key != 0x00040006) continue;
        if (std::size_t(value) + 16 > xex.size()) return false;
        std::uint32_t version = Be32(&xex[value + 4]);
        std::uint32_t titleId = Be32(&xex[value + 12]);
        char buf[32];
        // Version bits: major 4, minor 4, build 16, qfe 8.
        std::snprintf(buf, sizeof buf, "%u.%u.%u.%u", version >> 28, (version >> 24) & 0xF,
                      (version >> 8) & 0xFFFF, version & 0xFF);
        info.executableVersion = buf;
        std::snprintf(buf, sizeof buf, "%08X", titleId);
        info.titleId = buf;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- detection

std::unique_ptr<SourceFileSystem> OpenSource(const std::filesystem::path& path,
                                             std::string& error) {
    std::error_code ec;
    if (std::filesystem::is_directory(path, ec)) return OpenFolder(path, error);
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        error = "cannot open " + path.string();
        return nullptr;
    }
    char magic[4] = {};
    f.read(magic, 4);
    if (f.gcount() != 4) {
        error = path.string() + ": file too small";
        return nullptr;
    }
    f.close();
    if (!std::memcmp(magic, "LIVE", 4) || !std::memcmp(magic, "PIRS", 4) ||
        !std::memcmp(magic, "CON ", 4))
        return OpenStfsFile(path, error);
    if (!std::memcmp(magic, "PK\x03\x04", 4) || !std::memcmp(magic, "PK\x05\x06", 4))
        return OpenZip(path, error);
    error = path.string() + ": not a folder, STFS package or zip";
    return nullptr;
}

}  // namespace squabble::importer
