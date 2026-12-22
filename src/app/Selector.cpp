#include "app/Selector.h"

#include <algorithm>

namespace app {

namespace {
constexpr float kAboveTerritory = 8.0f;    // in 0x821ea450
constexpr float kAboveSelected = 16.0f;    // 0x8200eed4
constexpr float kDropFrom = 300.0f;        // in 0x821ea2e0
constexpr float kHopSeconds = 1.0f / 3.0f;  // in 0x821ea450
constexpr float kQuickHopSeconds = 1.0f / 6.0f;
}  // namespace

void CSelector::MoveTo(int territory, XBJam::Vec3 home, float height, bool selectable, bool quick) {
    const XBJam::Vec3 target{home.x, home.y + height + kAboveTerritory, home.z};
    mfFloor = home.y + height + kAboveTerritory;
    mvTarget = target;
    if (miTerritory == -1) {
        mvPosition = mvRest = target;
        miTerritory = territory;
        meNext = selectable ? EState::Bounce : EState::Sway;
        return;
    }
    if (miTerritory == territory) return;
    mfHopLength = quick ? kQuickHopSeconds : kHopSeconds;
    miTerritory = territory;
    meNext = selectable ? EState::Bounce : EState::Sway;
    meState = EState::Hop;
    mfHop = mfHopLength;
    // 0x821ea178: a straight line over the ground, the height rising by 5 the first step and by
    // a third less each step after it.
    maPath[0] = mvPosition;
    float rise = 5.0f;
    for (int i = 1; i < kHopPoints; ++i) {
        maPath[i] = {maPath[i - 1].x + (target.x - mvPosition.x) * (1.0f / kHopPoints), maPath[i - 1].y + rise,
                     maPath[i - 1].z + (target.z - mvPosition.z) * (1.0f / kHopPoints)};
        rise -= 1.0f / 3.0f;
    }
}

void CSelector::JumpTo(int territory, XBJam::Vec3 home, float height, bool selectable) {
    miTerritory = territory;
    mfFloor = home.y + height + kAboveTerritory;
    mvPosition = mvRest = mvTarget = {home.x, mfFloor, home.z};
    mvRotation = {};
    meNext = selectable ? EState::Bounce : EState::Sway;
    meState = meNext;
    if (meState == EState::Bounce) mfVelocity = 1.5f;
}

void CSelector::Show(bool visible) {
    if (visible) {
        if (miTerritory < 0 || (meState != EState::Hidden && meState != EState::Rise)) return;
        mvPosition.y += kDropFrom;
        meState = EState::Drop;
    } else if (meState != EState::Hidden && meState != EState::Rise) {
        meState = EState::Rise;
    }
}

void CSelector::Select() {
    if (meState == EState::Hidden || meState == EState::Rise) return;
    if (meState == EState::Hop) FinishHop();
    meState = EState::FallBack;
    mfVelocity = 3.0f;
}

void CSelector::SetFloor(float top) { mfFloor = top + kAboveSelected; }

bool CSelector::TakeLanded() {
    const bool landed = mbLanded;
    mbLanded = false;
    return landed;
}

// 0x821e9f20
void CSelector::FinishHop() {
    mvPosition = mvRest = mvTarget;
    mvRotation = {};
}

// 0x821ea2e0
void CSelector::SetState(EState state) {
    meState = state;
    if (state == EState::Bounce) {
        mvRest = mvPosition;
        mfVelocity = 1.5f;
    }
}

void CSelector::Update(float dt) {
    const float frames = dt * 100.0f;  // 0x82006f7c
    switch (meState) {
    case EState::Hidden:
    case EState::Unused:
        break;
    // 0x821ea800
    case EState::Drop:  // 0x821ea800
        mvPosition.y -= frames * 9.0f;
        if (mvPosition.y < mvRest.y) {
            mvPosition = mvRest;
            SetState(meNext);
        }
        break;
    // 0x821ea740
    case EState::Hop:  // 0x821ea740
        mfHop -= dt;
        if (mfHop > 0.0f) {
            const int i = static_cast<int>((mfHopLength - mfHop) / mfHopLength * kHopPoints);
            mvPosition = maPath[std::clamp(i, 0, kHopPoints - 1)];
        } else {
            FinishHop();
            SetState(meNext);
        }
        break;
    case EState::Bounce: {  // 0x821e9d80
        const float velocity = mfVelocity;
        mfVelocity = std::max(velocity - frames * 0.1f, -1.5f);
        mvPosition.y += velocity * frames;
        if (mvPosition.y < mfFloor && mfVelocity < 0.0f) {
            mvPosition.y = mfFloor;
            mvRest = mvPosition;
            mfVelocity = 1.5f;
            mbLanded = true;
        }
        break;
    }
    // 0x821e9e40
    case EState::Sway:  // 0x821e9e40
        if (mbSwayBack) {
            mvRotation.z -= frames * 0.04f;
            if (mvRotation.z < -0.6f) mbSwayBack = false;
        } else {
            mvRotation.z += frames * 0.04f;
            if (mvRotation.z > 0.6f) mbSwayBack = true;
        }
        break;
    case EState::FallBack: {  // 0x821ea920
        const float velocity = mfVelocity;
        mfVelocity = std::max(velocity - frames * 0.1f, -2.0f);
        mvPosition.y += velocity * frames;
        mvRotation.y -= frames * 0.5f;
        if (mvPosition.y < mfFloor && mfVelocity < 0.0f) {
            mvPosition.y = mfFloor;
            mvRotation = {};
            meState = EState::Bounce;
            mvRest = mvPosition;
            mfVelocity = 1.5f;
        }
        break;
    }
    // 0x821ea878
    case EState::Rise:  // 0x821ea878
        mvPosition.y += frames * 6.0f;
        if (mvRest.y + kDropFrom < mvPosition.y) meState = EState::Hidden;
        break;
    }
}

}  // namespace app
