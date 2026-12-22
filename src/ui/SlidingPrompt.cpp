#include "ui/SlidingPrompt.h"

#include <algorithm>
#include <cmath>

namespace ui {

namespace {

constexpr float kSpeed = 2040.0f;       // 0x8200b9c4: pixels a second
constexpr float kVertical = 0.25f;      // 0x820094a4: of that speed, up and down
constexpr float kScaleSpeed = 3.0f;     // 0x820085c8: a second
constexpr float kGoneX = -300.0f;       // 0x820077f4
constexpr float kSwing = 0.15f;         // 0x82007840
constexpr float kSwingDecay = 0.625f;   // 0x8200a0ac: a second
constexpr float kSwingRate = 70.0f;     // 0x8200a238
constexpr float kSwingAngle = 0.15923566f;  // 0x8200a0b0
constexpr float kSwingSize = 0.2f;      // 0x82006f6c
constexpr float kFirstSwing = 10.0f;    // 0x82002520

float Approach(float value, float target, float step) {
    return value < target ? std::min(value + step, target) : std::max(value - step, target);
}

}  // namespace

void CSlidingPrompt::Update(float dt, bool fast) {
    const float step = dt * kSpeed * (fast ? 2.0f : 1.0f);
    if (!mbShown) {
        if (mPosition.x > kGoneX) mPosition.x -= step;
        if (mfScale > mfTargetScale) mfScale = std::max(mfScale - dt * kScaleSpeed, mfTargetScale);
        return;
    }
    // It never slides back to the left: a target further left only counts once it is hidden.
    const bool arriving = mPosition.x < mTarget.x;
    if (arriving) mPosition.x = std::min(mPosition.x + step, mTarget.x);
    mPosition.y = Approach(mPosition.y, mTarget.y, step * kVertical);
    mfScale = Approach(mfScale, mfTargetScale, dt * kScaleSpeed);
    if (arriving) {
        if (!mbSettling) {
            mbSettling = mbFirstSwing = true;
            mfSwing = kSwing;
            mfPhase = 0.0f;
            mfFromX = mPosition.x;
            mfToX = mTarget.x;
        }
    } else if (mbSettling) {
        Settle(dt);
    }
}

// 0x82188688: a swing of a few pixels that fades within a quarter of a second. The first one, past
// the resting place, is ten times as large.
void CSlidingPrompt::Settle(float dt) {
    mfPhase += kSwingRate * dt * kSwingAngle;
    float offset = std::cos(mfPhase) * mfSwing * kSwingSize;
    if (offset < 0.0f) mbFirstSwing = false;
    if (mbFirstSwing) offset *= kFirstSwing;
    mfSwing -= dt * kSwingDecay;
    if (mfSwing < 0.0f) offset = 0.0f;
    if (mfSwing <= 0.0f) mbSettling = false;
    mPosition.x = mfFromX + (mfToX - mfFromX) * (1.0f + offset * 0.25f);
}

}  // namespace ui
