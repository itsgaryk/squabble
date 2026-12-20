#pragma once
// XBJam random number generator used by all Quarrel game logic.
//
// The original keeps one 32-bit state per generator (the game's shared one
// lives at 0x8284b628 and is returned by 0x821a21e8) and advances it with the
// MSVC rand() LCG. Results are computed in single precision exactly as the
// PowerPC code does (fmuls / fmadds), so a given seed produces the same
// sequence as the original.
#include <cstdint>

namespace game {

class CRandom {
public:
    explicit CRandom(uint32_t uSeed = 0) : m_uSeed(uSeed) {}

    void SetSeed(uint32_t uSeed) { m_uSeed = uSeed; }
    uint32_t RetSeed() const { return m_uSeed; }

    // 0x821ffd88: uniform float in [0, fMax].
    float RetRandFloat(float fMax);

    // 0x821ffdd0: integer in [0, iMax], rounded to nearest (so 0 and iMax
    // are half as likely as the values in between). iMax may be 0.
    int RetRandInt(int iMax);

private:
    // 15-bit output of the LCG step (state * 0x343fd + 0x269ec3) >> 16.
    uint32_t Next15();

    uint32_t m_uSeed;
};

}  // namespace game
