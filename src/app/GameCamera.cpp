#include "app/GameCamera.h"

#include <algorithm>
#include <cmath>

namespace app {

namespace {

XBJam::Vec3 ToVec(const script::SCameraVec3* v, XBJam::Vec3 fallback) {
    return v ? XBJam::Vec3{v->x, v->y, v->z} : fallback;
}

XBJam::Vec3 LerpV(XBJam::Vec3 a, XBJam::Vec3 b, float t) {
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

// Rotates (0, 0, 1) by the unit quaternion (x, y, z, w): the view direction
// of a type-0 <Camera> key (position, rotation, target distance).
XBJam::Vec3 QuatForward(const std::array<float, 4>& q) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {2.0f * (x * z + w * y), 2.0f * (y * z - w * x), 1.0f - 2.0f * (x * x + y * y)};
}

// The orbit (state 1) counts frames at this rate.
constexpr float kOrbitFps = 30.0f;
constexpr float kOrbitFrames = 336.0f;   // 198 with the flag 0x821a2158 (skipped intro)
constexpr float kOrbitTurn = 6.28f;

}  // namespace

// 0x82196168
void CGameCamera::Setup(const script::CGameCameraData& data, int levelIndex) {
    using T = script::CGameCameraData;
    miLevel = levelIndex;
    mvLevelLook = ToVec(data.RetEntry(T::kLookAt, levelIndex), {0, 0, 0});
    mvEstablishing = ToVec(data.RetEntry(T::kEstablishingPos, levelIndex), {0, 400, -400});
    mvStrategic = ToVec(data.RetEntry(T::kStrategicPos, levelIndex), {0, 200, -180});
    mvVictoryLook = ToVec(data.RetEntry(T::kVictoryLookAt, levelIndex), mvLevelLook);
    mvVictoryPos = ToVec(data.RetEntry(T::kVictoryPosition, levelIndex), mvStrategic);
    // The constructor (0x821967a8) leaves the camera in state 2 at the
    // strategic position; squabble starts there so a level shows at once.
    mvEye = mvStrategic;
    mvLook = mvLevelLook;
    miState = miPrevious = kStrategic;
    mbMoving = false;
    Apply();
}

// 0x82195fe8: move lengths in 1/100 s.
float CGameCamera::RetMoveLength(int state) {
    if (miPrevious == kEstablishing) return 100.0f;
    switch (state) {
        case 4: return 400.0f;
        case 5: return 100.0f;
        case 2: case 3: case 6: case 7: case 8: case 9: case 11: case 13: return 25.0f;
        case 10: case 12: case 14: return 75.0f;
        case 15: return 50.0f;
        case 18: return 30.0f;
        case 23: return 1000.0f;
        case 24: return 100.0f;
        default: return 0.0f;  // 19..21 and the rest: cut
    }
}

// 0x82196c58
void CGameCamera::MoveTo(XBJam::Vec3 eye, XBJam::Vec3 look, float length) {
    if (length < 0.0f) length = RetMoveLength(miState);
    mvFromEye = mvEye;
    mvFromLook = mvLook;
    mvToEye = eye;
    mvToLook = look;
    mfLength = length;
    mfElapsed = 0.0f;
    mbMoving = length > 0.0f;
    if (!mbMoving) {
        mvEye = eye;
        mvLook = look;
    }
}

// 0x82199410 + 0x82197c38
void CGameCamera::SetState(int state, XBJam::Vec3 focus, XBJam::Vec3 focus2) {
    miPrevious = miState;
    miState = state;
    switch (state) {
        case kEstablishing:
            MoveTo(mvEstablishing, mvLevelLook, 0.0f);
            break;
        case kOrbit: {
            // Spiral from the establishing position to the strategic one
            // around the level's look-at point.
            const float ex = mvEstablishing.x - mvLevelLook.x, ez = mvEstablishing.z - mvLevelLook.z;
            const float sx = mvStrategic.x - mvLevelLook.x, sz = mvStrategic.z - mvLevelLook.z;
            mfAngle = std::atan2(ex, ez);
            mfRadius = std::sqrt(ex * ex + ez * ez);
            mfHeight = mvEstablishing.y;
            mfOrbitFrames = kOrbitFrames;
            const float endAngle = std::atan2(sx, sz) + kOrbitTurn;
            mfAngleStep = (endAngle - mfAngle) / kOrbitFrames;
            mfRadiusStep = (std::sqrt(sx * sx + sz * sz) - mfRadius) / kOrbitFrames;
            mfHeightStep = (mvStrategic.y - mfHeight) / kOrbitFrames;
            mvEye = mvEstablishing;
            mvLook = mvLevelLook;
            mbMoving = true;
            break;
        }
        case kStrategic:
        case kStrategicReturn:
            MoveTo(mvStrategic, mvLevelLook);
            break;
        case kStrategicFar:
        case kEndTurn: {
            const float k = state == kStrategicFar ? 1.25f : 1.5f;
            const XBJam::Vec3 d{mvStrategic.x - mvLevelLook.x, mvStrategic.y - mvLevelLook.y,
                                mvStrategic.z - mvLevelLook.z};
            MoveTo({mvLevelLook.x + d.x * k, mvLevelLook.y + d.y * k, mvLevelLook.z + d.z * k}, mvLevelLook);
            break;
        }
        case kAssemble:
            MoveTo({mvStrategic.x, 140.0f, -200.0f}, mvLevelLook);
            break;
        case kTerritory: {
            XBJam::Vec3 offset{0.0f, 200.0f, -50.0f};
            if (miLevel == 8) offset = {0.0f, 200.0f, -100.0f};
            if (miLevel == 2) offset = {0.0f, 260.0f, -110.0f};
            MoveTo({focus.x + offset.x, focus.y + offset.y, focus.z + offset.z}, focus);
            break;
        }
        case kTransfer: {
            const XBJam::Vec3 mid = LerpV(focus, focus2, 0.5f);
            MoveTo({mid.x, mid.y + 200.0f, mid.z - 50.0f}, mid);
            break;
        }
        case kTrack:
            mfTrackTime = 0.0f;
            mbMoving = mpTrack && !mpTrack->frames.empty();
            break;
        case kReview: {
            // State 23 (game review): a slow 10 s pull-back from above the
            // level (0x82197c38 case 0x17 puts the eye 1000 above the
            // look-at; squabble keeps the strategic direction).
            const XBJam::Vec3 d{mvStrategic.x - mvLevelLook.x, mvStrategic.y - mvLevelLook.y,
                                mvStrategic.z - mvLevelLook.z};
            MoveTo({mvLevelLook.x + d.x * 2.0f, mvLevelLook.y + d.y * 2.0f, mvLevelLook.z + d.z * 2.0f}, mvLevelLook);
            break;
        }
        case kVictory:
            MoveTo(mvVictoryPos, mvVictoryLook);
            break;
        case kQuarrelOverview:
        case kQuarrelCut: {
            // 0x82197c38 case 10 / 13. The look-at is the first territory
            // pushed back by (B - A) / 2.4 at the strategic height; the eye
            // is 50 above and 70 in front of it. State 13 first saves the
            // current shot, then cuts there (0x821966c8).
            if (state == kQuarrelCut) {
                mvSavedEye = mvEye;
                mvSavedLook = mvLook;
            }
            const XBJam::Vec3 look{focus.x - (focus2.x - focus.x) / 2.4f, focus.y, focus.z - (focus2.z - focus.z) / 2.4f};
            MoveTo({look.x, look.y + 50.0f, look.z - 70.0f}, look, state == kQuarrelCut ? 0.0f : -1.0f);
            break;
        }
        case kQuarrelStrategic:
            MoveTo(mvStrategic, mvLevelLook);  // case 11 (+0x249 set): the strategic shot
            break;
        case kQuarrelSide:
        case kQuarrelSideFar: {
            // Case 12 / 14 (0x82197220): a low shot from one territory
            // across to the other; 14 looks from the nearer side. ESTIMATE:
            // the orbit arguments (radius 12, +8 height).
            const bool swap = state == kQuarrelSideFar && std::fabs(focus.x - focus2.x) < std::fabs(focus.z - focus2.z);
            const XBJam::Vec3 from = swap ? focus2 : focus, to = swap ? focus : focus2;
            const float len = std::max(0.001f, std::hypot(to.x - from.x, to.z - from.z));
            const XBJam::Vec3 back{(from.x - to.x) / len * 12.0f, 0.0f, (from.z - to.z) / len * 12.0f};
            MoveTo({from.x + back.x, from.y + 8.0f, from.z + back.z}, {to.x, to.y, to.z}, 0.0f);
            mvSavedEye = mvEye;
            mvSavedLook = mvLook;
            break;
        }
        case kQuarrelHold:
            // Case 16: remember the shot (+0x104 / +0xf8) for the kick.
            mvSavedEye = mvEye;
            mvSavedLook = mvLook;
            mbMoving = false;
            break;
        case kQuarrelKick:
        case kQuarrelNudge: {
            // Case 15 (kick, 50) and 18 (nudge, 30): the saved or current
            // shot shifted sideways by (-12, 20) or (-10, 10) in the frame
            // of the quarrel axis, and 5 / -2 in height.
            const bool kick = state == kQuarrelKick;
            const XBJam::Vec3 eye = kick ? mvSavedEye : mvEye, look = kick ? mvSavedLook : mvLook;
            const float angle = std::atan2(focus.z - focus2.z, focus.x - focus2.x);
            const float sx = kick ? -12.0f : -10.0f, sz = kick ? 20.0f : 10.0f;
            const float c = std::cos(angle), sn = std::sin(angle);
            MoveTo({eye.x + sx * c - sz * sn, eye.y + (kick ? 5.0f : -2.0f), eye.z + sx * sn + sz * c}, look);
            break;
        }
        default:
            // Front-end shots (19..21) belong to other views; the level
            // camera holds still.
            mbMoving = false;
            break;
    }
    Apply();
}

// 0x82196118
float CGameCamera::RetZoom(float focusHeight) const {
    const float ground = focusHeight + 5.0f;
    const float range = mvStrategic.y - ground;
    return range != 0.0f ? (mvEye.y - ground) / range : 1.0f;
}

void CGameCamera::Update(float dt) {
    if (miState == kOrbit && mbMoving) {
        const float frames = std::min(dt * kOrbitFps, mfOrbitFrames);
        mfOrbitFrames -= frames;
        mfAngle += mfAngleStep * frames;
        mfRadius += mfRadiusStep * frames;
        mfHeight += mfHeightStep * frames;
        mvEye = {mvLevelLook.x + std::sin(mfAngle) * mfRadius, mfHeight, mvLevelLook.z + std::cos(mfAngle) * mfRadius};
        if (mfOrbitFrames <= 0.0f) {
            mvEye = mvStrategic;
            mbMoving = false;
        }
    } else if (miState == kTrack && mbMoving) {
        const auto& frames = mpTrack->frames;
        mfTrackTime += dt * mpTrack->fps;
        const float last = static_cast<float>(frames.size() - 1);
        const float t = std::min(mfTrackTime, last);
        const size_t i = static_cast<size_t>(t);
        const size_t j = std::min(i + 1, frames.size() - 1);
        const float f = t - static_cast<float>(i);
        auto key = [&](const engine::data::CameraFrame& k, XBJam::Vec3& eye, XBJam::Vec3& look) {
            eye = {k.position.x, k.position.y, k.position.z};
            if (k.hasW) {
                const XBJam::Vec3 d = QuatForward(k.look);
                const float dist = k.distance.value_or(100.0f);
                look = {eye.x + d.x * dist, eye.y + d.y * dist, eye.z + d.z * dist};
            } else {
                look = {k.look[0], k.look[1], k.look[2]};
            }
        };
        XBJam::Vec3 e0, l0, e1, l1;
        key(frames[i], e0, l0);
        key(frames[j], e1, l1);
        mvEye = LerpV(e0, e1, f);
        mvLook = LerpV(l0, l1, f);
        if (mfTrackTime >= last) mbMoving = false;
    } else if (mbMoving) {
        // 0x82197800
        mfElapsed += dt * 100.0f;
        const float p = mfElapsed >= mfLength ? 1.0f : std::sin(mfElapsed / mfLength * 1.5707964f);
        mvEye = LerpV(mvFromEye, mvToEye, p);
        mvLook = LerpV(mvFromLook, mvToLook, p);
        if (mfElapsed >= mfLength) mbMoving = false;
    }
    Apply();
}

void CGameCamera::Apply() {
    mCamera.SetPosition(mvEye);
    mCamera.SetLookAt(mvLook);
}

}  // namespace app
