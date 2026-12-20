#include "engine/Random.h"

#include "engine/Timer.h"

namespace XBJam {
namespace {
std::uint32_t g_seedCounter = 0; // 0x82850844
}

// 0x821ffd40: GetTickCount() + counter.
CRandom::CRandom()
    : mSeed(static_cast<std::uint32_t>(CTimer::Now() * 1000.0) + g_seedCounter++) {}

int CRandom::Next() {
    mSeed = mSeed * 214013u + 2531011u;
    return static_cast<int>((mSeed >> 16) & 0x7fff);
}

// 0x821ffd88
float CRandom::RandFloat(float fRange) {
    return static_cast<float>(Next()) * fRange * (1.0f / 32767.0f);
}

// 0x821ffdd0
int CRandom::RandInt(int iRange) {
    return static_cast<int>(static_cast<float>(Next()) * static_cast<float>(iRange) * (1.0f / 32767.0f) + 0.5f);
}

} // namespace XBJam
