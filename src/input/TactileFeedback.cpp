#include "input/TactileFeedback.h"

#include "input/GameInput.h"

namespace XBJam {

CTactileFeedback::CTactileFeedback(VibrationSink sink, EnabledQuery enabled)
    : mSink(std::move(sink)), mEnabled(std::move(enabled)) {}

void CTactileFeedback::Send(unsigned left, unsigned right) const {
    if (mSink) mSink(left, right);
    else CGameInput::Get().SetVibration(left, right);
}

// 0x821ef2a0
void CTactileFeedback::SetPattern(int pattern) {
    if (mEnabled && !mEnabled()) return;
    const int previous = mPattern;
    mPattern = pattern;
    if (unsigned(pattern) <= 3) {
        switch (pattern) {
        case 1:
            mPhase1Left = 0;
            mPhase1Right = previous == 1 ? 20000 : 55535;
            mPhase2Left = 0;
            mPhase2Right = 30000;
            mPhase1Time = 0.05f;        // 0x82003b30
            mPhase2Time = 1.0f / 30.0f; // 0x82008c9c
            break;
        case 2:
            mPhase2Time = 0.25f;        // 0x82006d38
            mPhase2Left = 0;
            mPhase2Right = 40000;
            mPhase1Time = 0.0f;
            break;
        case 3:
            mPhase2Time = 5.0f / 12.0f; // 0x820090dc
            mPhase2Left = 20000;
            mPhase2Right = 40000;
            mPhase1Time = 0.0f;
            break;
        default: // 0
            mPhase2Time = 0.0f;
            mPhase1Time = 0.0f;
            break;
        }
    }
    if (mPhase1Time != 0.0f) Send(unsigned(mPhase1Left), unsigned(mPhase1Right));
    else Send(unsigned(mPhase2Left), unsigned(mPhase2Right));
}

void CTactileFeedback::StartConstant(int strength, float seconds) {
    mConstantStrength = strength;
    mConstantTime = seconds;
    mPattern = 4;
}

// 0x821ef3d0
void CTactileFeedback::Update(float dt) {
    if (mPattern <= 0) return;
    if (mPattern < 4) {
        if (mPhase1Time > 0.0f) {
            mPhase1Time -= dt;
            if (mPhase1Time > 0.0f) return;
            // The overshoot is subtracted from phase 2 with the wrong sign, so
            // phase 2 runs slightly longer (kept as in the original).
            mPhase2Time -= mPhase1Time;
            mPhase1Time = 0.0f;
            if (mPhase2Time > 0.0f) {
                Send(unsigned(mPhase2Left), unsigned(mPhase2Right));
                return;
            }
        } else {
            if (mPhase2Time <= 0.0f) return;
            mPhase2Time -= dt;
            if (mPhase2Time > 0.0f) return;
        }
        mPhase2Time = 0.0f;
        Send(0, 0);
        mPattern = 0;
    } else if (mPattern == 4) {
        mConstantTime -= dt;
        if (mConstantTime <= 0.0f) {
            mConstantTime = 0.0f;
            mPattern = 0;
            Send(0, 0);
            return;
        }
        Send(unsigned(mConstantStrength), unsigned(mConstantStrength));
    }
}

} // namespace XBJam
