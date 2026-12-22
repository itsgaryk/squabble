#include "app/TerritoryVisual.h"

#include <algorithm>
#include <cmath>

namespace app {

namespace {
constexpr float kMoveSeconds = 1.0f / 6.0f;  // 0x820010e4
constexpr float kBrightnessRate = 0.2f * 60.0f;  // per second, from the step at 0x82006f6c
constexpr float kGlowRate = 0.02f * 60.0f;
constexpr float kCaptureSeconds = 1.0f;  // in 0x821f17a0
constexpr float kBounceSeconds = 0.2f;   // in 0x821efe60
constexpr float kHighlightRate = 6.0f;   // 0x82008cac
constexpr float kHighlightSize = 0.7f;   // 0x82006f74
constexpr float kPickedSize = 2.0f;      // 0x82001868
constexpr float kPulseSize = 1.5f;       // 0x827e4dcc
constexpr float kCaptureGrowth = 1.5f;   // in 0x821f0c58: it reaches the corners before the end

float Approach(float value, float target, float step) {
    return value < target ? std::min(value + step, target) : std::max(value - step, target);
}
}  // namespace

float CTerritoryVisual::RetHeight(EState state, bool indicated) {
    switch (state) {
    case EState::Selectable: return indicated ? 20.0f : 12.5f;
    case EState::Unselectable: return indicated ? -10.0f : -5.0f;
    case EState::Selected:
    case EState::Attacker:
    case EState::Defender:
    case EState::Captured: return 55.0f;
    case EState::Refused: return -20.0f;
    case EState::Normal:
    case EState::DropIn: break;
    }
    return kResting;
}

void CTerritoryVisual::StartMove() {
    mfMove = kMoveSeconds;
    mfMoveBy = RetRest() - mfOffset;
}

void CTerritoryVisual::SetState(EState state) {
    if (state == meState) return;
    if (meState == EState::Captured ||
        (meState == EState::Selected && (state == EState::Attacker || state == EState::Defender)))
        mfHighlight = 0.0f;
    meState = state;
    mfTime = 0.0f;
    if (state != EState::DropIn && state != EState::Selected) StartMove();
    switch (state) {
    case EState::DropIn:
        mfMove = mfFall = 0.0f;
        miLanded = 0;
        break;
    case EState::Selected:
        mfMove = 0.0f;
        mfOffset = RetRest();
        mfGlow = 1.0f;
        mfGlowTarget = 0.0f;
        break;
    case EState::Attacker:
    case EState::Defender: mfBrightnessTarget = 1.0f; break;
    default: break;
    }
}

void CTerritoryVisual::SetIndicated(bool indicated) {
    if (indicated == mbIndicated) return;
    mbIndicated = indicated;
    mfTime = 0.0f;
    if (meState == EState::DropIn) return;
    if (meState == EState::Selected) {
        mfOffset = RetRest();
        return;
    }
    StartMove();
}

float CTerritoryVisual::RetOverlay() const {
    return meState == EState::Captured ? mfTime * kCaptureGrowth : mfHighlight;
}

void CTerritoryVisual::Bounce(bool big) {
    mfBounce = kBounceSeconds;
    mfBounceFrom = mfOffset;
    mbBigBounce = big;
}

void CTerritoryVisual::Pulse() { mfHighlight = kPulseSize; }

void CTerritoryVisual::Update(float dt) {
    mfBrightness = Approach(mfBrightness, mfBrightnessTarget, kBrightnessRate * dt);
    mfGlow = Approach(mfGlow, mfGlowTarget, kGlowRate * dt);
    if (meState == EState::Selected)
        mfHighlight = std::min(mfHighlight + kHighlightRate * dt, kPickedSize);
    else if (meState != EState::Captured && meState != EState::Attacker && meState != EState::Defender)
        mfHighlight = Approach(mfHighlight, mbIndicated ? kHighlightSize : 0.0f, kHighlightRate * dt);
    if (mfMove > 0.0f) {
        mfMove -= dt;
        if (mfMove > 0.0f) {
            const float p = (kMoveSeconds - mfMove) / kMoveSeconds;
            mfOffset = RetRest() - (mfMoveBy - std::sin(p * 2.426984f) * 1.5f * mfMoveBy);
        } else {
            mfMove = 0.0f;
            mfOffset = RetRest();
        }
    }
    if (meState != EState::Normal) mfTime += dt;
    const int frame = static_cast<int>(mfTime * 60.0f);
    switch (meState) {
    case EState::Normal:
        mfBrightnessTarget = 1.0f;
        mfGlowTarget = 0.0f;
        break;
    case EState::DropIn:  // a jump, then a fall with two bounces
        mfBrightnessTarget = 1.0f;
        mfGlowTarget = 0.0f;
        if (frame < 3) {
            mfOffset = kResting + static_cast<float>(frame) * 0.2f * 35.0f;
        } else if (frame < 6) {
            mfOffset = kResting + 35.0f;
        } else {
            mfFall -= dt * 60.0f * 0.8f;
            mfOffset += mfFall * dt * 60.0f;
            if (mfOffset < kResting) {
                mfOffset = kResting;
                mfFall *= -0.5f;
                if (++miLanded == 2) SetState(EState::Normal);
            }
        }
        break;
    case EState::Selectable: mfBrightnessTarget = 1.0f; break;
    case EState::Unselectable:
        mfGlowTarget = 0.0f;
        mfBrightnessTarget = mbIndicated ? 0.1f : 0.3f;
        break;
    case EState::Selected:
        mfBrightnessTarget = 1.0f;
        if (frame < 5) mfOffset = RetHeight(EState::Selectable, true) - static_cast<float>(frame);
        else if (frame < 7) mfOffset = 20.0f + 40.0f * static_cast<float>(frame - 5) * 0.5f;
        else if (frame < 9) mfOffset = RetRest() + 5.0f;
        else mfOffset = RetRest();
        break;
    case EState::Refused: {
        mfBrightnessTarget = 0.1f;
        const float sunk = RetHeight(EState::Unselectable, true);
        if (frame < 3) {
            mfOffset = sunk - static_cast<float>(frame) * 10.0f / 3.0f;
        } else if (frame < 5) {
            mfOffset = sunk - 10.0f;
        } else if (frame < 9) {
            mfOffset = sunk + 5.0f - static_cast<float>(9 - frame) * 0.25f * 8.0f;
        } else {
            mfOffset = sunk;
            SetState(EState::Unselectable);
        }
        break;
    }
    case EState::Attacker:
    case EState::Defender: mfGlowTarget = 0.0f; break;
    case EState::Captured:
        if (mfTime >= kCaptureSeconds) SetState(EState::Attacker);
        break;
    }
    if (mfBounce > 0.0f) {
        mfBounce -= dt;
        if (mfBounce > 0.0f) {
            const float wave = std::sin(mfBounce * 5.0f * 3.142857f);
            mfOffset = RetRest() - wave * (mbBigBounce ? 5.0f : 1.0f);
        } else {
            mfBounce = 0.0f;
            mfOffset = mfBounceFrom;
        }
    }
}

}  // namespace app
