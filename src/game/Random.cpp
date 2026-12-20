#include "game/Random.h"

#include <cmath>

namespace game {

namespace {
// 0x82017008: 1 / 32767 as a single-precision constant.
constexpr float kInv32767 = 3.0518509447574615e-05f;
}  // namespace

uint32_t CRandom::Next15() {
    m_uSeed = m_uSeed * 0x343fdu + 0x269ec3u;
    return (m_uSeed >> 16) & 0x7fffu;
}

// 0x821ffd88
float CRandom::RetRandFloat(float fMax) {
    // fcfid/frsp, fmuls by fMax, fmuls by 1/32767: two separately rounded
    // single-precision products.
    volatile float fR = static_cast<float>(Next15());
    volatile float fScaled = fR * fMax;
    return fScaled * kInv32767;
}

// 0x821ffdd0
int CRandom::RetRandInt(int iMax) {
    float fR = static_cast<float>(Next15());
    volatile float fScaled = fR * static_cast<float>(iMax);
    // fmadds: one rounding for (scaled * 1/32767 + 0.5), then fctiwz.
    float fResult = std::fmaf(fScaled, kInv32767, 0.5f);
    return static_cast<int>(fResult);
}

}  // namespace game
