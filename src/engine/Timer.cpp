#include "engine/Timer.h"

#include "platform/Platform.h"

namespace XBJam {
namespace {
ClockFunction g_clock = nullptr;
} // namespace

void CTimer::SetClock(ClockFunction clock) { g_clock = clock; }

double CTimer::Now() { return g_clock ? g_clock() : platform::TimeSeconds(); }

CTimer::CTimer() : mLastSeconds(Now()) {}

float CTimer::Tick() {
    double now = Now();
    double elapsed = now - mLastSeconds;
    mLastSeconds = now;
    return static_cast<float>(elapsed);
}

void CTimer::Reset() { mLastSeconds = Now(); }

} // namespace XBJam
