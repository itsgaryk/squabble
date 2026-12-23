#pragma once
// SHA-1 (FIPS 180-4), used by Xbox 360 packages to protect each block. Only
// good for finding damage, not for security.
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace squabble::importer {

inline std::array<std::uint8_t, 20> Sha1(const std::uint8_t* data, std::size_t size) {
    std::uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    auto chunk = [&h](const std::uint8_t* p) {
        std::uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = std::uint32_t(p[i * 4]) << 24 | std::uint32_t(p[i * 4 + 1]) << 16 |
                   std::uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
        for (int i = 16; i < 80; ++i) w[i] = std::rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; ++i) {
            std::uint32_t f, k;
            if (i < 20) f = (b & c) | (~b & d), k = 0x5A827999;
            else if (i < 40) f = b ^ c ^ d, k = 0x6ED9EBA1;
            else if (i < 60) f = (b & c) | (b & d) | (c & d), k = 0x8F1BBCDC;
            else f = b ^ c ^ d, k = 0xCA62C1D6;
            const std::uint32_t t = std::rotl(a, 5) + f + e + k + w[i];
            e = d, d = c, c = std::rotl(b, 30), b = a, a = t;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e;
    };
    std::size_t at = 0;
    for (; at + 64 <= size; at += 64) chunk(data + at);
    std::uint8_t tail[128] = {};
    const std::size_t left = size - at;
    for (std::size_t i = 0; i < left; ++i) tail[i] = data[at + i];
    tail[left] = 0x80;
    const std::size_t end = left < 56 ? 64 : 128;
    const std::uint64_t bits = std::uint64_t(size) * 8;
    for (int i = 0; i < 8; ++i) tail[end - 1 - std::size_t(i)] = std::uint8_t(bits >> (8 * i));
    chunk(tail);
    if (end == 128) chunk(tail + 64);
    std::array<std::uint8_t, 20> out;
    for (std::size_t i = 0; i < 20; ++i) out[i] = std::uint8_t(h[i / 4] >> (24 - 8 * (i % 4)));
    return out;
}

}  // namespace squabble::importer
