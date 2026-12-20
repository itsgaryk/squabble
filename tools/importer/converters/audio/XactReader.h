#pragma once
// Bounds-checked reader for XACT binaries. Xbox 360 banks are big-endian,
// Windows banks little-endian; every multi-byte read honours `bigEndian`.
#include <cstdint>
#include <cmath>
#include <cstring>
#include <span>
#include <stdexcept>
#include <string>

namespace squabble::import::xact {

class FormatError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class Reader {
public:
    Reader(std::span<const uint8_t> data, bool bigEndian, size_t pos = 0)
        : data_(data), bigEndian_(bigEndian), pos_(pos) {}

    size_t Pos() const { return pos_; }
    void Seek(size_t pos) {
        if (pos > data_.size()) throw FormatError("seek past end of file");
        pos_ = pos;
    }
    void Skip(size_t n) { Seek(pos_ + n); }
    size_t Size() const { return data_.size(); }
    bool BigEndian() const { return bigEndian_; }

    uint8_t U8() {
        Need(1);
        return data_[pos_++];
    }
    int8_t S8() { return static_cast<int8_t>(U8()); }
    uint16_t U16() {
        Need(2);
        const uint8_t* p = &data_[pos_];
        pos_ += 2;
        return bigEndian_ ? uint16_t(p[0] << 8 | p[1]) : uint16_t(p[1] << 8 | p[0]);
    }
    int16_t S16() { return static_cast<int16_t>(U16()); }
    uint32_t U32() {
        Need(4);
        const uint8_t* p = &data_[pos_];
        pos_ += 4;
        return bigEndian_ ? (uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3])
                          : (uint32_t(p[3]) << 24 | uint32_t(p[2]) << 16 | uint32_t(p[1]) << 8 | p[0]);
    }
    int32_t S32() { return static_cast<int32_t>(U32()); }
    float F32() {
        uint32_t bits = U32();
        float f;
        std::memcpy(&f, &bits, sizeof f);
        return f;
    }
    // Fixed-size, NUL-padded string field.
    std::string FixedString(size_t size) {
        Need(size);
        const char* p = reinterpret_cast<const char*>(&data_[pos_]);
        pos_ += size;
        return std::string(p, strnlen(p, size));
    }
    // NUL-terminated string at an absolute offset (does not move the cursor).
    std::string CStringAt(size_t offset) const {
        if (offset >= data_.size()) throw FormatError("string offset past end of file");
        const char* p = reinterpret_cast<const char*>(&data_[offset]);
        return std::string(p, strnlen(p, data_.size() - offset));
    }

private:
    void Need(size_t n) const {
        if (pos_ + n > data_.size()) throw FormatError("unexpected end of file");
    }
    std::span<const uint8_t> data_;
    bool bigEndian_;
    size_t pos_;
};

// XACT stores volumes as one byte. The XACT authoring tool's dB -> byte table
// fits this curve exactly (FAudio, zlib licence, derived the same formula).
// Returns decibels; byte 0 is silence (-96 dB, XACT's minimum).
inline float VolumeByteToDecibels(uint8_t b) {
    if (b == 0) return -96.0f;
    return float((3969.0 * std::log10(b / 28240.0) + 8715.0) / 100.0);
}

} // namespace squabble::import::xact
