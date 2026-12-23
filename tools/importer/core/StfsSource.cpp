// Xbox 360 STFS (LIVE/PIRS/CON) package reader. C++ port of
// quarrel-game/tools/stfs.py; the block mapping follows Velocity's
// StfsPackage::ComputeBackingDataBlockNumber / ComputeLevel0BackingHashBlockNumber.
//
// Layout notes (offsets into the file, multi-byte values big-endian unless noted):
//   0x340 u32  header size (0xAD0E for Quarrel); data blocks start at the next
//              4 KB boundary
//   0x344 u32  content type, 0x360 u32 title id, 0x411 display name (UTF-16BE)
//   0x37B u8   block separation; with a 0xB000 data start and bit 0 set, the
//              package keeps one hash table per level ("female" layout)
//   0x37C u16  file table block count (little-endian)
//   0x37E u24  file table first block (little-endian)
// File table entries are 0x40 bytes: name[0x28], flags/length u8 (0x80 dir,
// 0x40 consecutive blocks, low 6 bits name length), block count u24le, copy
// u24le, first block u24le, parent index s16be (-1 = root), size u32be.
// Files that are not stored in consecutive blocks follow the "next block"
// field of each block's level-0 hash entry (24 bits at entry offset 0x15).
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>

#include "core/Sha1.h"
#include "core/SourceFileSystem.h"

namespace squabble::importer {

namespace {

constexpr std::uint32_t kBlockSize = 0x1000;
constexpr std::uint32_t kBlocksPerHashTable = 0xAA;
constexpr std::uint32_t kBlocksPerLevel1 = 0x70E4;  // 0xAA * 0xAA

// Random-access bytes: either a whole file in memory or an open file.
class ByteSource {
public:
    virtual ~ByteSource() = default;
    virtual std::uint64_t size() const = 0;
    // Reads up to `n` bytes at `offset`; returns the count read.
    virtual std::size_t readAt(std::uint64_t offset, void* dst, std::size_t n) const = 0;
};

class MemorySource final : public ByteSource {
public:
    explicit MemorySource(Bytes data) : data_(std::move(data)) {}
    std::uint64_t size() const override { return data_.size(); }
    std::size_t readAt(std::uint64_t offset, void* dst, std::size_t n) const override {
        if (offset >= data_.size()) return 0;
        std::size_t count = static_cast<std::size_t>(std::min<std::uint64_t>(n, data_.size() - offset));
        std::memcpy(dst, data_.data() + offset, count);
        return count;
    }

private:
    Bytes data_;
};

class FileSource final : public ByteSource {
public:
    bool open(const std::filesystem::path& path) {
        file_.open(path, std::ios::binary);
        if (!file_) return false;
        file_.seekg(0, std::ios::end);
        size_ = static_cast<std::uint64_t>(file_.tellg());
        return true;
    }
    std::uint64_t size() const override { return size_; }
    std::size_t readAt(std::uint64_t offset, void* dst, std::size_t n) const override {
        std::lock_guard<std::mutex> lock(mutex_);
        file_.clear();
        file_.seekg(static_cast<std::streamoff>(offset));
        file_.read(static_cast<char*>(dst), static_cast<std::streamsize>(n));
        return static_cast<std::size_t>(file_.gcount());
    }

private:
    mutable std::ifstream file_;
    mutable std::mutex mutex_;
    std::uint64_t size_ = 0;
};

std::uint32_t Be32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) << 24 | std::uint32_t(p[1]) << 16 | std::uint32_t(p[2]) << 8 | p[3];
}
std::uint32_t Le24(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16;
}
std::uint32_t Be24(const std::uint8_t* p) {
    return std::uint32_t(p[0]) << 16 | std::uint32_t(p[1]) << 8 | p[2];
}

struct Entry {
    std::string name;
    bool directory = false;
    bool consecutive = false;
    std::uint32_t blockCount = 0;
    std::uint32_t firstBlock = 0;
    int parent = -1;
    std::uint32_t size = 0;
};

class StfsSource final : public SourceFileSystem {
public:
    explicit StfsSource(std::unique_ptr<ByteSource> bytes) : bytes_(std::move(bytes)) {}

    bool open(std::string& error, PackageInfo& info) {
        std::uint8_t h[0x1000];
        if (bytes_->readAt(0, h, sizeof h) != sizeof h) {
            error = "STFS header truncated";
            return false;
        }
        if (std::memcmp(h, "LIVE", 4) && std::memcmp(h, "PIRS", 4) && std::memcmp(h, "CON ", 4)) {
            error = "not an STFS package";
            return false;
        }
        std::uint32_t headerSize = Be32(&h[0x340]);
        std::uint8_t separation = h[0x37B];
        std::uint32_t tableBlocks = std::uint32_t(h[0x37C]) | std::uint32_t(h[0x37D]) << 8;
        std::uint32_t tableFirst = Le24(&h[0x37E]);
        dataStart_ = (std::uint64_t(headerSize) + 0xFFF) & ~std::uint64_t(0xFFF);
        shift_ = ((dataStart_ >> 12) == 0xB && (separation & 1)) ? 0 : 1;

        char id[16];
        std::snprintf(id, sizeof id, "%08X", Be32(&h[0x360]));
        info.titleId = id;
        // Display name, UTF-16BE; keep ASCII (enough for a title).
        for (int i = 0x411; i + 1 < 0x411 + 0x80; i += 2) {
            std::uint16_t c = std::uint16_t(h[i] << 8 | h[i + 1]);
            if (c == 0) break;
            if (c < 0x80) info.displayName.push_back(static_cast<char>(c));
        }

        // File table.
        std::vector<Entry> entries;
        std::uint8_t block[kBlockSize];
        for (std::uint32_t i = 0; i < tableBlocks; ++i) {
            if (!readBlock(tableFirst + i, block)) {
                error = "cannot read STFS file table";
                return false;
            }
            for (std::uint32_t j = 0; j < kBlockSize; j += 0x40) {
                const std::uint8_t* e = block + j;
                Entry entry;
                std::uint8_t flags = e[0x28];
                std::size_t len = flags & 0x3F;
                if (len == 0) {  // unused slot; keep indices aligned
                    entries.push_back(entry);
                    continue;
                }
                entry.name.assign(reinterpret_cast<const char*>(e), std::min<std::size_t>(len, 0x28));
                entry.directory = flags & 0x80;
                entry.consecutive = flags & 0x40;
                entry.blockCount = Le24(&e[0x29]);
                entry.firstBlock = Le24(&e[0x2F]);
                entry.parent = static_cast<std::int16_t>(std::uint16_t(e[0x32] << 8 | e[0x33]));
                entry.size = Be32(&e[0x34]);
                entries.push_back(entry);
            }
        }

        std::vector<std::string> files;
        for (std::size_t i = 0; i < entries.size(); ++i) {
            const Entry& e = entries[i];
            if (e.name.empty() || e.directory) continue;
            std::string path = e.name;
            int p = e.parent;
            for (int guard = 0; p >= 0 && static_cast<std::size_t>(p) < entries.size() && guard < 64;
                 ++guard) {
                path = entries[static_cast<std::size_t>(p)].name + "/" + path;
                p = entries[static_cast<std::size_t>(p)].parent;
            }
            if (path.find("..") != std::string::npos) continue;  // hostile name
            byPath_.emplace(path, e);
            files.push_back(path);
        }
        setFiles(std::move(files));
        return true;
    }

    // Every 4 KB block a file uses has a SHA-1 in its level-0 hash table.
    bool verify(const ProgressFunction& progress, std::string& error) const override {
        std::uint64_t total = 0, done = 0;
        for (const auto& [path, e] : byPath_) total += e.size;
        std::uint8_t block[kBlockSize];
        for (const std::string& path : files()) {
            const Entry& e = byPath_.at(path);
            std::uint32_t b = e.firstBlock;
            for (std::uint32_t at = 0; at < e.size; at += kBlockSize) {
                if (!readBlock(b, block) || !blockMatchesHash(b, block)) {
                    error = path + " is damaged";
                    return false;
                }
                if (at + std::uint64_t(kBlockSize) >= e.size) break;
                auto next = e.consecutive ? std::optional<std::uint32_t>(b + 1) : nextBlock(b);
                if (!next) {
                    error = path + " is cut short";
                    return false;
                }
                b = *next;
            }
            done += e.size;
            if (progress && !progress(total ? double(done) / double(total) : 1.0)) return false;
        }
        return true;
    }

protected:
    std::uint64_t sizeExact(const std::string& path) const override {
        auto it = byPath_.find(path);
        return it == byPath_.end() ? 0 : it->second.size;
    }
    std::optional<Bytes> readExact(const std::string& path) const override {
        auto it = byPath_.find(path);
        if (it == byPath_.end()) return std::nullopt;
        const Entry& e = it->second;
        Bytes out;
        out.reserve(e.size);
        std::uint8_t block[kBlockSize];
        std::uint32_t b = e.firstBlock;
        std::uint32_t remaining = e.size;
        for (std::uint32_t k = 0; k < e.blockCount && remaining > 0; ++k) {
            if (!readBlock(b, block)) return std::nullopt;
            std::uint32_t n = std::min(remaining, kBlockSize);
            out.insert(out.end(), block, block + n);
            remaining -= n;
            if (remaining == 0) break;
            if (e.consecutive) {
                ++b;
            } else {
                auto next = nextBlock(b);
                if (!next) return std::nullopt;
                b = *next;
            }
        }
        if (remaining != 0) return std::nullopt;
        return out;
    }

private:
    // Data block number -> physical block, skipping the interleaved hash tables.
    std::uint64_t backingDataBlock(std::uint32_t b) const {
        std::uint64_t r = (std::uint64_t((b + kBlocksPerHashTable) / kBlocksPerHashTable) << shift_) + b;
        if (b < kBlocksPerHashTable) return r;
        if (b < kBlocksPerLevel1)
            return r + (std::uint64_t((b + kBlocksPerLevel1) / kBlocksPerLevel1) << shift_);
        return (std::uint64_t(1) << shift_) + r +
               (std::uint64_t((b + kBlocksPerLevel1) / kBlocksPerLevel1) << shift_);
    }

    // Physical block of the level-0 hash table that covers data block `b`.
    std::uint64_t level0HashBlock(std::uint32_t b) const {
        if (b < kBlocksPerHashTable) return 0;
        std::uint64_t n = std::uint64_t(b / kBlocksPerHashTable) * (shift_ == 0 ? 0xAB : 0xAC) +
                          (std::uint64_t(b / kBlocksPerLevel1 + 1) << shift_);
        return b < kBlocksPerLevel1 ? n : n + (std::uint64_t(1) << shift_);
    }

    bool readBlock(std::uint32_t b, std::uint8_t* dst) const {
        std::uint64_t at = dataStart_ + backingDataBlock(b) * kBlockSize;
        std::size_t got = bytes_->readAt(at, dst, kBlockSize);
        if (got == 0) return false;
        if (got < kBlockSize) std::memset(dst + got, 0, kBlockSize - got);  // last block may be short
        return true;
    }

    // Layouts with shift 1 keep two copies of each table; either may be current.
    bool blockMatchesHash(std::uint32_t b, const std::uint8_t* data) const {
        const auto digest = Sha1(data, kBlockSize);
        for (int copy = 0; copy <= shift_; ++copy) {
            std::uint8_t want[20];
            const std::uint64_t at = dataStart_ + (level0HashBlock(b) + std::uint64_t(copy)) * kBlockSize +
                                     (b % kBlocksPerHashTable) * 0x18;
            if (bytes_->readAt(at, want, sizeof want) == sizeof want && !std::memcmp(want, digest.data(), sizeof want))
                return true;
        }
        return false;
    }

    std::optional<std::uint32_t> nextBlock(std::uint32_t b) const {
        std::uint64_t at =
            dataStart_ + level0HashBlock(b) * kBlockSize + (b % kBlocksPerHashTable) * 0x18 + 0x15;
        std::uint8_t x[3];
        if (bytes_->readAt(at, x, 3) != 3) return std::nullopt;
        return Be24(x);
    }

    std::unique_ptr<ByteSource> bytes_;
    std::uint64_t dataStart_ = 0;
    int shift_ = 1;
    std::unordered_map<std::string, Entry> byPath_;
};

std::unique_ptr<SourceFileSystem> Finish(std::unique_ptr<StfsSource> fs, std::string& error,
                                         std::string location) {
    PackageInfo info;
    if (!fs->open(error, info)) return nullptr;
    info.kind = "stfs";
    info.location = std::move(location);
    FillPackageInfo(*fs, info);
    fs->setInfo(std::move(info));
    return fs;
}

}  // namespace

std::unique_ptr<SourceFileSystem> OpenStfsFile(const std::filesystem::path& path,
                                               std::string& error) {
    auto file = std::make_unique<FileSource>();
    if (!file->open(path)) {
        error = "cannot open " + path.string();
        return nullptr;
    }
    auto fs = Finish(std::make_unique<StfsSource>(std::move(file)), error, path.string());
    if (!fs) error = path.string() + ": " + error;
    return fs;
}

std::unique_ptr<SourceFileSystem> OpenStfsMemory(Bytes data, std::string& error) {
    return Finish(std::make_unique<StfsSource>(std::make_unique<MemorySource>(std::move(data))),
                  error, "");
}

}  // namespace squabble::importer
