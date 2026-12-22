#include "app/SpoilsMeter.h"

#include <algorithm>
#include <cmath>

#include "game/PlayerData.h"

namespace app::match {

namespace {
constexpr int kFull = game::CPlayerData::kSpoilsPerPowerup;
constexpr float kSpeed = 20.0f;  // spoils a second, 0x8200794c
constexpr int kReach = 5;        // it stops within this of its mark, at 0x82177d40

constexpr float kGroupTime = 0.2f;           // 0x82006f6c
constexpr float kGroupGrowth = 5.0f;         // 0x82008a48
constexpr float kBurstTime = 0.75f;          // 0x820086e4
constexpr float kBurstGrowth = 6.0f;         // 0x82008cac
constexpr float kBurstFadeFrom = 0.375f;     // 0x8200a1fc
constexpr float kBurstFade = 2.6666667f;     // 0x8200a1f8

// Part of 0x8217a450. The original steps the number a tenth each frame.
constexpr float kNumberSmall = 0.3f, kNumberLarge = 0.8f;
constexpr float kNumberSpeed = 6.0f;
// 0x82174948, 0x821749b0
constexpr float kShake = 80.0f, kShakeSpeed = 150.0f, kShakeFade = 50.0f;
constexpr float kShakePhase = 0.15923566f, kShakeScale = 0.004f;
}  // namespace

// 0x82173878
void CSpoilsMeter::SetTotal(int spoils) {
    miTargetSpoils = spoils % kFull;
    miTargetPowerups = spoils / kFull;
}

// 0x82173800, 0x82177e78
void CSpoilsMeter::UsePowerup(int left) {
    miPowerups = miTargetPowerups = left;
    miPulses = 2;
    mbShrinking = false;
    mfNumberScale = std::max(mfNumberScale, kNumberSmall);
    mfShake = kShake;
    mfShakePhase = 0.0f;
}

// 0x82173928
bool CSpoilsMeter::RetMoving() const {
    return static_cast<int>(mfSpoils) != miTargetSpoils || miPowerups != miTargetPowerups;
}

float CSpoilsMeter::RetGroupScale() const { return 1.0f + mfGroupTime * kGroupGrowth; }
float CSpoilsMeter::RetBurstScale() const { return mbBurst ? mfBurstTime * kBurstGrowth : 0.0f; }
float CSpoilsMeter::RetBurstAlpha() const {
    if (!mbBurst) return 0.0f;
    return std::clamp(1.0f - (mfBurstTime - kBurstFadeFrom) * kBurstFade, 0.0f, 1.0f);
}

void CSpoilsMeter::UpdateNumber(float dt) {
    if (miPulses <= 0) return;
    mfNumberScale += (mbShrinking ? -kNumberSpeed : kNumberSpeed) * dt;
    if (!mbShrinking && mfNumberScale >= kNumberLarge) {
        mfNumberScale = kNumberLarge;
        mbShrinking = true;
    } else if (mbShrinking && mfNumberScale <= kNumberSmall) {
        mfNumberScale = kNumberSmall;
        mbShrinking = false;
        --miPulses;
    }
}

// 0x821749b0
void CSpoilsMeter::UpdateIcon(float dt) {
    if (mfShake <= 0.0f) return;
    mfShakePhase += kShakeSpeed * dt * kShakePhase;
    mfIconScale = 1.0f + mfShake * std::sin(mfShakePhase) * kShakeScale;
    mfShake -= kShakeFade * dt;
    if (mfShake <= 0.0f) mfIconScale = 1.0f;
}

// 0x82177b18
bool CSpoilsMeter::Update(float dt) {
    UpdateNumber(dt);
    UpdateIcon(dt);
    mfGroupTime = std::max(0.0f, mfGroupTime - dt);
    if (mbBurst && (mfBurstTime += dt) >= kBurstTime) mbBurst = false;
    if (!RetMoving()) return false;
    // Fewer than before, which only happens when the game changes: start again from there.
    if (miPowerups > miTargetPowerups ||
        (miPowerups == miTargetPowerups && static_cast<int>(mfSpoils) > miTargetSpoils + kReach)) {
        miPowerups = miTargetPowerups;
        mfSpoils = static_cast<float>(miTargetSpoils);
        return false;
    }
    mfSpoils += dt * kSpeed;
    const int now = static_cast<int>(mfSpoils);
    if (now >= miTargetSpoils && now - miTargetSpoils < kReach && miTargetPowerups <= miPowerups)
        mfSpoils = static_cast<float>(miTargetSpoils);
    if (static_cast<int>(mfSpoils) < kFull) return false;
    mfSpoils = 0.0f;
    ++miPowerups;
    mfGroupTime = kGroupTime;
    mbBurst = true;
    mfBurstTime = 0.0f;
    return true;
}

}  // namespace app::match
