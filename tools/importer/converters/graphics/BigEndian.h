// Big-endian readers for Xbox 360 data. The original files are written by a
// PowerPC build, so every multi-byte field is big-endian.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>

namespace squabble::importer::graphics {

inline uint16_t ReadBE16(std::span<const uint8_t> d, size_t o) {
    return static_cast<uint16_t>((d[o] << 8) | d[o + 1]);
}

inline uint32_t ReadBE32(std::span<const uint8_t> d, size_t o) {
    return (uint32_t{d[o]} << 24) | (uint32_t{d[o + 1]} << 16) | (uint32_t{d[o + 2]} << 8) |
           uint32_t{d[o + 3]};
}

inline float ReadBEFloat(std::span<const uint8_t> d, size_t o) {
    uint32_t bits = ReadBE32(d, o);
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

// Reads a fixed-size, NUL-terminated string field (the rest of the field is
// debug-heap fill such as 0xFD and must be ignored).
inline std::string_view ReadFixedString(std::span<const uint8_t> d, size_t o, size_t size) {
    const char* p = reinterpret_cast<const char*>(d.data() + o);
    size_t n = 0;
    while (n < size && p[n] != '\0') ++n;
    return {p, n};
}

}  // namespace squabble::importer::graphics
