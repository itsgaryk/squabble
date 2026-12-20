#include "engine/data/Dictionary.h"

#include <cstring>

namespace engine::data {

namespace {

constexpr std::uint32_t kNone = 0xFFFFFFFFu;
constexpr std::size_t kHeaderSize = 8 + 4 * 4;
constexpr std::size_t kRecordSize = 16;

void Put32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) out.push_back(static_cast<std::uint8_t>(v >> (8 * i)));
}

std::uint32_t Get32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 |
           std::uint32_t(p[3]) << 24;
}

std::uint32_t FloatBits(float f) {
    std::uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}

float BitsFloat(std::uint32_t u) {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

bool Fail(std::string* error, const char* msg) {
    if (error) *error = msg;
    return false;
}

}  // namespace

std::vector<std::uint8_t> Dictionary::Serialize(const std::vector<Entry>& entries,
                                                std::uint32_t fileFlags) {
    std::string pool;
    std::vector<std::uint8_t> out;
    out.insert(out.end(), kMagic, kMagic + 8);
    Put32(out, kVersion);
    Put32(out, static_cast<std::uint32_t>(entries.size()));
    Put32(out, fileFlags);
    std::size_t poolSizeAt = out.size();
    Put32(out, 0);
    for (const Entry& e : entries) {
        std::uint32_t w = static_cast<std::uint32_t>(pool.size());
        pool.append(e.word).push_back('\0');
        std::uint32_t info = kNone;
        if (!e.info.empty()) {
            info = static_cast<std::uint32_t>(pool.size());
            pool.append(e.info).push_back('\0');
        }
        Put32(out, w);
        Put32(out, info);
        Put32(out, FloatBits(e.rating));
        Put32(out, e.flags);
    }
    std::uint32_t poolSize = static_cast<std::uint32_t>(pool.size());
    for (int i = 0; i < 4; ++i) out[poolSizeAt + i] = static_cast<std::uint8_t>(poolSize >> (8 * i));
    out.insert(out.end(), pool.begin(), pool.end());
    return out;
}

bool Dictionary::load(std::span<const std::uint8_t> b, std::string* error) {
    records_.clear();
    pool_.clear();
    index_.clear();
    if (b.size() < kHeaderSize || std::memcmp(b.data(), kMagic, 8) != 0)
        return Fail(error, "not a Squabble dictionary");
    if (Get32(&b[8]) != kVersion) return Fail(error, "unsupported dictionary version");
    std::uint32_t count = Get32(&b[12]);
    fileFlags_ = Get32(&b[16]);
    std::uint32_t poolSize = Get32(&b[20]);
    std::uint64_t need = kHeaderSize + std::uint64_t(count) * kRecordSize + poolSize;
    if (need != b.size()) return Fail(error, "dictionary size mismatch");
    const std::uint8_t* rec = b.data() + kHeaderSize;
    pool_.assign(reinterpret_cast<const char*>(rec + std::size_t(count) * kRecordSize), poolSize);
    if (poolSize && pool_.back() != '\0') return Fail(error, "dictionary pool not terminated");
    records_.resize(count);
    for (std::uint32_t i = 0; i < count; ++i, rec += kRecordSize) {
        Record& r = records_[i];
        r.word = Get32(rec);
        r.info = Get32(rec + 4);
        r.rating = BitsFloat(Get32(rec + 8));
        r.flags = Get32(rec + 12);
        if (r.word >= poolSize || (r.info != kNone && r.info >= poolSize)) {
            records_.clear();
            return Fail(error, "dictionary offset out of range");
        }
    }
    buildIndex();
    return true;
}

void Dictionary::buildIndex() {
    index_.clear();
    index_.reserve(records_.size());
    for (std::size_t i = 0; i < records_.size(); ++i)
        index_.emplace(word(i), static_cast<std::uint32_t>(i));  // first wins
}

Dictionary& Dictionary::operator=(Dictionary&& other) noexcept {
    if (this != &other) {
        records_ = std::move(other.records_);
        pool_ = std::move(other.pool_);
        fileFlags_ = other.fileFlags_;
        other.records_.clear();
        other.pool_.clear();
        other.index_.clear();
        buildIndex();
    }
    return *this;
}

std::string_view Dictionary::word(std::size_t i) const {
    return std::string_view(pool_.c_str() + records_[i].word);
}

std::string_view Dictionary::info(std::size_t i) const {
    if (records_[i].info == kNone) return {};
    return std::string_view(pool_.c_str() + records_[i].info);
}

long Dictionary::find(std::string_view w) const {
    auto it = index_.find(w);
    return it == index_.end() ? -1 : static_cast<long>(it->second);
}

}  // namespace engine::data
