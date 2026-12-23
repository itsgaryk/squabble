// Zip input. Two shapes are accepted:
//  * a zip holding the STFS package file (how the game is usually archived, e.g.
//    "584111EA/000D0000/<package>"): the package is inflated into memory and
//    opened with the STFS reader;
//  * a zip of the already-extracted files: used as a folder. A common leading
//    directory (anything above "default.xex" / "media/") is stripped.
// Uses the vendored miniz (MIT, third_party/miniz).
#include <algorithm>
#include <cstring>
#include <mutex>

#include "core/SourceFileSystem.h"
#include "miniz.h"

namespace squabble::importer {

namespace {

class ZipArchive {
public:
    ZipArchive() { std::memset(&zip_, 0, sizeof zip_); }
    ~ZipArchive() {
        if (open_) mz_zip_reader_end(&zip_);
    }
    ZipArchive(const ZipArchive&) = delete;
    ZipArchive& operator=(const ZipArchive&) = delete;

    bool open(const std::filesystem::path& path) {
        // miniz takes a UTF-8 path on Windows, and fopen's elsewhere.
        const std::u8string name = path.u8string();
        open_ = mz_zip_reader_init_file(&zip_, reinterpret_cast<const char*>(name.c_str()), 0);
        return open_;
    }
    mz_zip_archive* get() { return &zip_; }
    std::mutex& mutex() { return mutex_; }

private:
    mz_zip_archive zip_;
    bool open_ = false;
    std::mutex mutex_;
};

struct ZipEntry {
    mz_uint index;
    std::uint64_t size;
    std::string name;
};

bool IsStfsMagic(const std::uint8_t* m) {
    return !std::memcmp(m, "LIVE", 4) || !std::memcmp(m, "PIRS", 4) || !std::memcmp(m, "CON ", 4);
}

// First four bytes of an entry, inflating only as much as needed.
bool ReadMagic(mz_zip_archive* zip, mz_uint index, std::uint8_t out[4]) {
    mz_zip_reader_extract_iter_state* it = mz_zip_reader_extract_iter_new(zip, index, 0);
    if (!it) return false;
    std::size_t got = mz_zip_reader_extract_iter_read(it, out, 4);
    mz_zip_reader_extract_iter_free(it);
    return got == 4;
}

std::optional<Bytes> Extract(mz_zip_archive* zip, mz_uint index, std::uint64_t size) {
    if (size > (std::uint64_t(1) << 32)) return std::nullopt;  // nothing in Quarrel is this big
    Bytes data(static_cast<std::size_t>(size));
    if (size && !mz_zip_reader_extract_to_mem(zip, index, data.data(), data.size(), 0))
        return std::nullopt;
    return data;
}

class ZipFolderSource final : public SourceFileSystem {
public:
    ZipFolderSource(std::unique_ptr<ZipArchive> zip, std::vector<ZipEntry> entries,
                    std::string prefix)
        : zip_(std::move(zip)) {
        std::vector<std::string> files;
        for (ZipEntry& e : entries) {
            if (e.name.compare(0, prefix.size(), prefix) != 0) continue;
            std::string rel = e.name.substr(prefix.size());
            if (rel.empty()) continue;
            files.push_back(rel);
            entries_.emplace(rel, e);
        }
        setFiles(std::move(files));
    }

protected:
    std::optional<Bytes> readExact(const std::string& path) const override {
        auto it = entries_.find(path);
        if (it == entries_.end()) return std::nullopt;
        std::lock_guard<std::mutex> lock(zip_->mutex());
        return Extract(zip_->get(), it->second.index, it->second.size);
    }
    std::uint64_t sizeExact(const std::string& path) const override {
        auto it = entries_.find(path);
        return it == entries_.end() ? 0 : it->second.size;
    }

private:
    std::unique_ptr<ZipArchive> zip_;
    std::unordered_map<std::string, ZipEntry> entries_;
};

bool SafeEntryName(const std::string& name) {
    if (name.empty() || name.front() == '/' || name.find('\\') != std::string::npos) return false;
    std::size_t start = 0;
    while (start <= name.size()) {
        std::size_t end = name.find('/', start);
        if (end == std::string::npos) end = name.size();
        std::string part = name.substr(start, end - start);
        if (part == "..") return false;
        start = end + 1;
    }
    return true;
}

}  // namespace

std::unique_ptr<SourceFileSystem> OpenZip(const std::filesystem::path& path, std::string& error) {
    auto zip = std::make_unique<ZipArchive>();
    if (!zip->open(path)) {
        error = path.string() + ": cannot read zip";
        return nullptr;
    }
    mz_zip_archive* z = zip->get();
    std::vector<ZipEntry> entries;
    mz_uint count = mz_zip_reader_get_num_files(z);
    for (mz_uint i = 0; i < count; ++i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(z, i, &st) || st.m_is_directory) continue;
        std::string name = st.m_filename;
        std::replace(name.begin(), name.end(), '\\', '/');
        if (!SafeEntryName(name)) continue;
        entries.push_back({i, st.m_uncomp_size, std::move(name)});
    }

    // A packaged game: exactly one STFS file inside.
    std::vector<const ZipEntry*> packages;
    for (const ZipEntry& e : entries) {
        std::uint8_t magic[4];
        if (e.size >= 0xB000 && ReadMagic(z, e.index, magic) && IsStfsMagic(magic))
            packages.push_back(&e);
    }
    if (packages.size() == 1) {
        auto data = Extract(z, packages[0]->index, packages[0]->size);
        if (!data) {
            error = path.string() + ": cannot inflate " + packages[0]->name;
            return nullptr;
        }
        auto fs = OpenStfsMemory(std::move(*data), error);
        if (!fs) {
            error = path.string() + "/" + packages[0]->name + ": " + error;
            return nullptr;
        }
        PackageInfo info = fs->info();
        info.kind = "zip+stfs";
        info.location = path.string();
        fs->setInfo(std::move(info));
        return fs;
    }
    if (packages.size() > 1) {
        error = path.string() + ": holds several STFS packages; extract the Quarrel one";
        return nullptr;
    }

    // Extracted files: strip whatever sits above default.xex or media/.
    std::string prefix;
    for (const ZipEntry& e : entries) {
        std::string lower = ToLower(e.name);
        std::size_t at = std::string::npos;
        if (lower == "default.xex" || (lower.size() > 12 && lower.ends_with("/default.xex")))
            at = lower.size() - std::strlen("default.xex");
        else if (lower.rfind("media/", 0) == 0) at = 0;
        else if (std::size_t m = lower.find("/media/"); m != std::string::npos) at = m + 1;
        if (at != std::string::npos) {
            prefix = e.name.substr(0, at);
            break;
        }
    }
    auto fs = std::make_unique<ZipFolderSource>(std::move(zip), std::move(entries), prefix);
    if (fs->files().empty()) {
        error = path.string() + ": zip holds no Quarrel package or files";
        return nullptr;
    }
    PackageInfo info;
    info.kind = "zip";
    info.location = path.string();
    FillPackageInfo(*fs, info);
    fs->setInfo(std::move(info));
    return fs;
}

}  // namespace squabble::importer
