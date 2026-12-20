#pragma once
// XBJam::CTimer: the frame timer owned by the system object.
//
// Original layout (0x10 bytes, created in CSystem::CSystem):
//   +0x00 int64 miLastTicks      QueryPerformanceCounter at the last Tick
//   +0x08 float mfSecondsPerTick 1 / QueryPerformanceFrequency
//
// Tick returns the seconds elapsed since the previous Tick: a variable time
// step. Squabble reads the clock through a replaceable function so tests can
// drive time; it defaults to platform::TimeSeconds.

namespace XBJam {

using ClockFunction = double (*)();

class CTimer {
public:
    // 0x82225660
    CTimer();
    // 0x822256b8: seconds since the last call.
    float Tick();
    // Restarts the interval without returning it.
    void Reset();

    // Clock used by every CTimer created afterwards (nullptr = platform clock).
    static void SetClock(ClockFunction clock);
    static double Now();

private:
    double mLastSeconds = 0.0;
};

} // namespace XBJam
