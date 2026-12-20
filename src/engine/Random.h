#pragma once
// XBJam random number generator (CGlobals' instance at 0x8284b628, 4 bytes).
// The MSVC rand() linear congruential generator on a private seed:
//   seed = seed * 214013 + 2531011;  value = (seed >> 16) & 0x7fff
// Each new generator is seeded with GetTickCount() plus a global counter
// (0x82850844) so two generators made in the same tick differ.
#include <cstdint>

namespace XBJam {

class CRandom {
public:
    static constexpr int kMax = 0x7fff;

    // 0x821ffd40
    CRandom();
    explicit CRandom(std::uint32_t seed) : mSeed(seed) {}

    // 0x821ffd88: uniform in [0, fRange].
    float RandFloat(float fRange);
    // 0x821ffdd0: rounded, in [0, iRange].
    int RandInt(int iRange);

    std::uint32_t RetSeed() const { return mSeed; }
    void SetSeed(std::uint32_t seed) { mSeed = seed; }

private:
    int Next();
    std::uint32_t mSeed;
};

} // namespace XBJam
