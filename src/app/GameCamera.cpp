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

XBJam::Vec3 Add(XBJam::Vec3 a, XBJam::Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
XBJam::Vec3 Sub(XBJam::Vec3 a, XBJam::Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
XBJam::Vec3 Scale(XBJam::Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
XBJam::Vec3 Direction(XBJam::Vec3 from, XBJam::Vec3 to) {
    const XBJam::Vec3 d = Sub(to, from);
    const float length = XBJam::Length(d);
    return length > 0.0f ? Scale(d, 1.0f / length) : XBJam::Vec3{0.0f, 0.0f, 1.0f};
}

// Rotates (0, 0, 1) by the unit quaternion (x, y, z, w): the view direction
// of a type-0 <Camera> key (position, rotation, target distance).
XBJam::Vec3 QuatForward(const std::array<float, 4>& q) {
    const float x = q[0], y = q[1], z = q[2], w = q[3];
    return {2.0f * (x * z + w * y), 2.0f * (y * z - w * x), 1.0f - 2.0f * (x * x + y * y)};
}

// The orbit (state 1) counts frames at this rate.
constexpr float kOrbitTime = 336.0f / 60.0f;  // 198 frames with the flag 0x821a2158 (skipped intro)
constexpr float kOrbitEnd = 4.712389f;        // in state 1 of 0x82197c38: straight in front
constexpr float kFarScale = 1.25f;            // states 2 and 3, someone else's turn
constexpr float kFurtherScale = 1.5f;         // states 4, 7 and 11
constexpr float kReviewDistance = 1000.0f;    // in state 23
constexpr float kLookTime = 45.0f;            // in 0x821970d0
constexpr float kCloseDelay = 1.0f / 3.0f;    // seconds before states 6 and 9 move
constexpr float kReturnDelay = 1.0f / 6.0f;   // and state 7

bool Same(XBJam::Vec3 a, XBJam::Vec3 b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// 0x821bd7e8 frames these states on the territories; the others keep the points of the one before.
bool SetsPoints(int state) {
    using C = CGameCamera;
    return state == C::kTerritory || state == C::kTransfer || state == C::kQuarrelClose || state == C::kQuarrelSide ||
           state == C::kQuarrelAim || state == C::kQuarrelSideFar;
}

// 0x82196d88: the eye.
// 0x82196dd0: the look.
float Progress(float elapsed, float length) {
    return elapsed >= length ? 1.0f : std::sin(elapsed / length * 1.5707964f);
}

// Moving on its own while a quarrel shot holds (0x821994b0).
constexpr float kFarRadius = 30.0f;     // the side shot of an onlooker
constexpr float kFarClosest = 20.0f;    // 0x8200794c
constexpr float kFarClosing = 60.0f;    // 0x82008cb0: units a second
constexpr float kFarTurn = 0.3f;        // radians a second: 0.005 (at 0x821996ac) in a sixtieth
constexpr float kShiftSpeed = 5.0f;     // squabble's own: the part of the way a second
constexpr float kHoldCreep = 4.5f;      // 0x8200c6b0: units a second

}  // namespace

// 0x82196168
void CGameCamera::Setup(const script::CGameCameraData& data, int levelIndex) {
    using T = script::CGameCameraData;
    miLevel = levelIndex;
    mbFocused = true;
    mbLocalTurn = true;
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
    mfDelay = 0.0f;
    mbLookOnTheWay = false;
    Apply();
}

// 0x82195fe8: move lengths in 1/100 s.
float CGameCamera::RetMoveLength(int state) {
    if (miPrevious == kEstablishing) return 100.0f;
    if (mfNextLength > 0.0f) return mfNextLength;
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
    if (Same(mvEye, eye) && Same(mvLook, look)) {
        mbMoving = false;
        return;
    }
    if (length < 0.0f) length = RetMoveLength(miState);
    mvFromEye = mvEye;
    mvFromLook = mvLook;
    mvToEye = eye;
    mvToLook = look;
    mfEyeLength = mfLookLength = length;
    mfEyeElapsed = mfLookElapsed = 0.0f;
    mbMoving = length > 0.0f;
    if (!mbMoving) {
        mvEye = eye;
        mvLook = look;
    }
}

// 0x821970d0
void CGameCamera::LookAt(XBJam::Vec3 point) {
    if (mvToLook.x == point.x && mvToLook.z == point.z) return;
    if (!mbMoving) {
        mvFromEye = mvToEye = mvEye;
        mfEyeElapsed = mfEyeLength;
    }
    mvFromLook = mvLook;
    mvToLook = {point.x, point.y + mShot.height, point.z};
    if (!mbLookOnTheWay) {
        mfLookElapsed = 0.0f;
        mfLookLength = kLookTime;
    }
    mbMoving = true;
}

XBJam::Vec3 CGameCamera::RetView() const { return Direction(mvEye, mvLook); }

// 0x821966c8
void CGameCamera::AimAt(XBJam::Vec3 direction, XBJam::Vec3 point) {
    mbAimed = true;
    mvAim = point;
    mvLook = Add(mvEye, Scale(direction, XBJam::Length(Sub(point, mvEye))));
}

// 0x82196e18
void CGameCamera::PushIn(EPush push) {
    if (mbPushed) return;
    mbPushed = true;
    const XBJam::Vec3 view = RetView();
    if (push == EPush::Submitted) {
        XBJam::Vec3 beyond = Add(mShot.b, Scale(Sub(mShot.b, mShot.a), 0.75f));
        beyond.y = mShot.height;
        AimAt(view, beyond);
        const XBJam::Vec3 side{view.z * 0.75f, 0.0f, -view.x * 1.25f};
        const XBJam::Vec3 step{view.z * 3.0f + side.x, 3.0f, side.z};
        MoveTo(Add(Add(mvSavedEye, Scale(view, 5.0f)), step), Add(mvSavedLook, side));
    } else if (push == EPush::OtherSubmitted) {
        MoveTo(Add(Add(mvSavedEye, Scale(view, 2.0f)), {0.0f, -3.0f, 0.0f}), mvSavedLook);
    }
}

// 0x82199410 + 0x82197c38
void CGameCamera::SetState(int state, XBJam::Vec3 focus, XBJam::Vec3 focus2) {
    if (state == kStrategic && !mbLocalTurn) state = kStrategicFar;
    if (state == miState) return;
    if (!SetsPoints(state)) Enter(state, SShotPoints(mShot));
    else Enter(state, mResolver ? mResolver(state, focus, focus2) : SShotPoints{focus, focus2, 0.0f});
}

void CGameCamera::SetState(int state, float length) {
    mfNextLength = length;
    SetState(state);
    mfNextLength = 0.0f;
}

void CGameCamera::Enter(int state, const SShotPoints& shot) {
    miPrevious = miState;
    miState = state;
    mbSwing = false;
    mShot = shot;
    const XBJam::Vec3 a = shot.a, b = shot.b;
    const float h = shot.height;
    switch (state) {
        case kEstablishing: {
            // Where the orbit starts: the establishing distance, in the direction of its position.
            const float angle = std::atan2(mvEstablishing.z - mvLevelLook.z, mvEstablishing.x - mvLevelLook.x);
            mvEye = {mvEstablishing.z * std::cos(angle), mvEstablishing.y, -mvEstablishing.z * std::sin(angle)};
            mvLook = mvLevelLook;
            mbMoving = false;
            break;
        }
        case kOrbit: {
            // Spiral from the establishing position to the strategic one
            // around the level's look-at point.
            mfOrbitAngle = std::atan2(mvEye.z - mvLook.z, mvEye.x - mvLook.x);
            mfOrbitTime = 0.0f;
            mvEye = mvEstablishing;
            mvLook = mvLevelLook;
            mbMoving = true;
            break;
        }
        case kStrategic:
            MoveTo(mvStrategic, mvLevelLook);
            break;
        case kStrategicFar:
            MoveTo(Scale(mvStrategic, mbLocalTurn ? 1.0f : kFarScale), mvLevelLook);
            break;
        case kStrategicReturn:
            MoveTo(Scale(mvStrategic, mbLocalTurn ? 1.0f : kFurtherScale), mvLevelLook);
            mfDelay = kReturnDelay;
            break;
        case kEndTurn:
            MoveTo(Scale(mvStrategic, kFurtherScale), mvLevelLook);
            break;
        case kAssemble:
            MoveTo({mvStrategic.x, 140.0f, -200.0f}, mvLevelLook);
            break;
        case kTerritory: {
            XBJam::Vec3 offset{0.0f, 200.0f, -50.0f};
            if (miLevel == 8) offset = {0.0f, 200.0f, -100.0f};
            if (miLevel == 2) offset = {0.0f, 260.0f, -110.0f};
            const XBJam::Vec3 look{a.x, a.y + h, a.z};
            if (miPrevious == kStrategic || miPrevious == kStrategicFar || miPrevious == kStrategicReturn ||
                miPrevious == kQuarrelStrategic)
                mbLookOnTheWay = true;
            MoveTo({look.x + offset.x, look.y + offset.y, look.z + offset.z}, look);
            mfDelay = kCloseDelay;
            break;
        }
        case kTransfer: {
            // Case 8: from behind the nearer of the two, high up, looking between them.
            const XBJam::Vec3 nearer = a.z <= b.z ? a : b, farther = a.z <= b.z ? b : a;
            const XBJam::Vec3 mid = LerpV(a, b, 0.5f);
            MoveTo({2.0f * nearer.x - farther.x, 2.0f * nearer.y - farther.y + 10.0f + h + 267.5f,
                    2.0f * nearer.z - farther.z},
                   {mid.x, mid.y + h, mid.z});
            break;
        }
        case kQuarrelClose: {
            mbPushed = false;
            // Case 9: 30 behind the first side, along the line from the second.
            const float angle = std::atan2(a.z - b.z, a.x - b.x);
            MoveTo({a.x + 30.0f * std::cos(angle), h + 25.0f, a.z + 30.0f * std::sin(angle)}, {b.x, h, b.z});
            mfDelay = kCloseDelay;
            break;
        }
        // 0x82199448
        case kTrack:
            mfTrackTime = 0.0f;
            mbMoving = mpTrack && !mpTrack->frames.empty();
            break;
        case kReview: {
            // Straight back from where it looks, and up, until the board is far away.
            mbAimed = false;
            const XBJam::Vec3 view = RetView();
            MoveTo({mvLook.x - kReviewDistance * view.x, mvLook.y + mvEye.y + kReviewDistance,
                    mvLook.z - kReviewDistance * view.z},
                   mvLook);
            break;
        }
        case kVictory:
            mbAimed = false;
            MoveTo(mvVictoryPos, mvVictoryLook);
            break;
        case kQuarrelOverview: {
            // 0x82197c38 case 10. The look-at is the first side pushed back by (B - A) / 2.4
            // at the territories' height; the eye is 50 above and 70 in front of it.
            mbAimed = false;
            const XBJam::Vec3 look{a.x - (b.x - a.x) / 2.4f, h, a.z - (b.z - a.z) / 2.4f};
            MoveTo({look.x, look.y + 50.0f, look.z - 70.0f}, look);
            break;
        }
        case kQuarrelAim:
            // Case 13, when the side shot has arrived: it is remembered, and stays as it is.
            mvSavedEye = mvEye;
            mvSavedLook = mvLook;
            AimAt(RetView(), {a.x - (b.x - a.x) / 2.4f, h, a.z - (b.z - a.z) / 2.4f});
            break;
        case kQuarrelStrategic:
            MoveTo(Scale(mvStrategic, mbLocalTurn ? 1.0f : kFurtherScale), mvLevelLook);
            break;
        // 0x82197220
        case kQuarrelSide: {
            // Case 12 (0x82197220): 12 behind the first side and 8 above, looking at the second.
            const float angle = std::atan2(a.z - b.z, a.x - b.x);
            const XBJam::Vec3 eye{a.x + 12.0f * std::cos(angle), h + 8.0f, a.z + 12.0f * std::sin(angle)};
            const XBJam::Vec3 look{b.x, h, b.z};
            // Where the two lie along the depth axis and the first is the farther, the eye swings
            // round them (+0x196).
            if (std::fabs(a.x - b.x) <= std::fabs(a.z - b.z) && a.z > b.z) StartOrbit(eye, look, a, b);
            else MoveTo(eye, look);
            mbFarSide = false;
            mbPushed = false;
            break;
        }
        case kQuarrelSideFar: {
            // Case 14: from the side of the middle, 30 out and 15 up.
            const bool swap = b.z < a.z && std::fabs(a.x - b.x) < std::fabs(a.z - b.z);
            const XBJam::Vec3 first = swap ? b : a, second = swap ? a : b;
            const XBJam::Vec3 mid = LerpV(first, second, 0.5f);
            mfFarAngle = std::atan2(first.z - second.z, first.x - second.x);
            mfFarRadius = kFarRadius;
            MoveTo({mid.x + mfFarRadius * std::cos(mfFarAngle), h + 15.0f, mid.z + mfFarRadius * std::sin(mfFarAngle)},
                   {mid.x, h, mid.z});
            mbFarSide = true;
            mbPushed = false;
            mvFarFirst = first;
            mvFarSecond = second;
            break;
        }
        case kQuarrelHold:
            // Case 16: remember the shot (+0x104 / +0xf8) for the kick, and creep forward.
            mvSavedEye = mvEye;
            mvSavedLook = mvLook;
            mbHeld = true;
            break;
        case kQuarrelKick:
        case kQuarrelNudge: {
            const bool kick = state == kQuarrelKick;
            if (kick) mbAimed = false;
            if (kick && mbFarSide) {
                // Case 15 after the far side shot: round the middle, 40 out.
                const XBJam::Vec3 mid = LerpV(mvFarFirst, mvFarSecond, 0.5f);
                const float angle =
                    std::atan2(mvFarFirst.z - mvFarSecond.z, mvFarFirst.x - mvFarSecond.x) - 0.3926991f - 0.2f;
                MoveTo({mid.x + 40.0f * std::cos(angle), h + 15.0f, mid.z + 40.0f * std::sin(angle)},
                       {mid.x, h, mid.z});
                break;
            }
            // Case 15 (kick, 50) and 18 (nudge, 30): the shot shifted sideways by (-12, 20) or
            // (-10, 10) in the frame of the quarrel axis, and 5 / -2 in height. The kick cuts back
            // to the saved shot first; the nudge ends beside it, if state 16 saved one.
            if (kick) {
                mvEye = mvSavedEye;
                mvLook = mvSavedLook;
            }
            const XBJam::Vec3 eye = mbHeld ? mvSavedEye : mvEye, look = mbHeld ? mvSavedLook : mvLook;
            if (!kick) mbHeld = false;
            const XBJam::Vec3 first = mbFarSide ? mvFarFirst : a, second = mbFarSide ? mvFarSecond : b;
            const float angle = kick ? std::atan2(b.z - a.z, b.x - a.x) : std::atan2(first.z - second.z, first.x - second.x);
            const float sx = kick ? -12.0f : -10.0f, sz = kick ? 20.0f : 10.0f;
            const float c = std::cos(angle), sn = std::sin(angle);
            MoveTo({eye.x + sx * c - sz * sn, eye.y + (kick ? 5.0f : -2.0f), eye.z + sx * sn + sz * c}, look);
            break;
        }
        default:
            // Front-end shots (19..21) belong to other views; a move on its way goes on.
            break;
    }
    Apply();
}

void CGameCamera::StartOrbit(XBJam::Vec3 eye, XBJam::Vec3 look, XBJam::Vec3 a, XBJam::Vec3 b) {
    MoveTo(eye, look);
    if (!mbMoving) return;
    mbSwing = true;
    mvCentre = LerpV(mvFromEye, eye, 0.5f);
    mfStartAngle = std::atan2(mvCentre.z - mvFromEye.z, mvCentre.x - mvFromEye.x);
    mfEndAngle = std::atan2(mvCentre.z - eye.z, mvCentre.x - eye.x);
    if (b.x < a.x && mfEndAngle < 0.0f) mfEndAngle += 6.2831853f;
    mfSwingRadius = std::hypot(mvCentre.x - mvFromEye.x, mvCentre.z - mvFromEye.z);
}

// 0x82196118
float CGameCamera::RetZoom(float focusHeight) const {
    const float ground = focusHeight + 5.0f;
    const float range = mvStrategic.y - ground;
    return range != 0.0f ? (mvEye.y - ground) / range : 1.0f;
}

// What a quarrel shot does once it has arrived, part of 0x821994b0.
void CGameCamera::Idle(float dt) {
    if (mbMoving && miState != kQuarrelHold) return;
    if (miState == kQuarrelSide) {
        Enter(kQuarrelAim, SShotPoints(mShot));
    } else if (miState == kQuarrelSideFar) {
        // An onlooker's camera circles the two squads.
        if (mbPushed && mfFarRadius > kFarClosest) mfFarRadius = std::max(mfFarRadius - kFarClosing * dt, kFarClosest);
        mfFarAngle += kFarTurn * dt;
        mvEye = {mvToLook.x + mfFarRadius * std::cos(mfFarAngle), mvToEye.y,
                 mvToLook.z + mfFarRadius * std::sin(mfFarAngle)};
    } else if (miState == kQuarrelHold) {
        mvEye = Add(mvEye, Scale(RetView(), kHoldCreep * dt));
    }
}

void CGameCamera::Update(float dt) {
    mfScreenShift += (mfWantedShift - mfScreenShift) * std::min(dt * kShiftSpeed, 1.0f);
    Idle(dt);
    if (miState == kOrbit && mbMoving) {
        mfOrbitTime += dt;
        const float t = std::min(mfOrbitTime / kOrbitTime, 1.0f);
        const float p = (1.0f - std::cos(t * 3.1415927f)) * 0.5f;
        const float angle = mfOrbitAngle + (kOrbitEnd - mfOrbitAngle) * p;
        const float radius = mvEstablishing.z + (mvStrategic.z - mvEstablishing.z) * p;
        mvEye = {mvEstablishing.x - std::cos(angle) * radius,
                 mvEstablishing.y + (mvStrategic.y - mvEstablishing.y) * p, -std::sin(angle) * radius};
        if (t >= 1.0f) mbMoving = false;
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
    } else if (mfDelay > 0.0f) {
        mfDelay -= dt;  // the move waits
    } else if (mbMoving) {
        UpdateMove(dt);
    }
    Apply();
}

// 0x82197800
void CGameCamera::UpdateMove(float dt) {
    mfEyeElapsed = std::min(mfEyeElapsed + dt * 100.0f, mfEyeLength);
    mfLookElapsed = std::min(mfLookElapsed + dt * 100.0f, mfLookLength);
    const float p = Progress(mfEyeElapsed, mfEyeLength);
    mvEye = LerpV(mvFromEye, mvToEye, p);
    mvLook = LerpV(mvFromLook, mvToLook, Progress(mfLookElapsed, mfLookLength));
    if (mbSwing && mfEyeElapsed < mfEyeLength) {
        // 0x82197528: round the centre, swinging out to twice the radius half way; the look-at
        // stays where it was until the eye arrives.
        const float t = mfEyeElapsed / mfEyeLength;
        const float out = 1.0f + std::sin(2.0f * std::min(t, 1.0f - t) * 1.5707964f);
        const float angle = mfStartAngle + (mfEndAngle - mfStartAngle) * p;
        mvEye.x = mvCentre.x - mfSwingRadius * out * std::cos(angle);
        mvEye.z = mvCentre.z - mfSwingRadius * out * std::sin(angle);
        mvLook = mvFromLook;
    }
    if (mbAimed) AimAt(Direction(mvEye, mvToLook), mvAim);
    if (mfEyeElapsed >= mfEyeLength && mfLookElapsed >= mfLookLength) {
        mbMoving = false;
        mbLookOnTheWay = false;
    }
}

// 0x821994b0
void CGameCamera::ApplyScene(XBJam::CRenderManager& renderer) const {
    const float distance = XBJam::Length(Sub(mvLook, mvEye));
    if (mbFocused) {
        constexpr float kNear = 20.0f;         // 0x8200794c
        constexpr float kPerUnit = 0.00555556f;  // 0x8200a0a8
        const float far = std::clamp((distance - kNear) * kPerUnit, 0.0f, 1.0f);
        // The sharp zone and the blur's growth beyond it are this part of the distance.
        const float band = (far * 0.15f + 0.35f) * distance;  // 0x82007840, 0x82003f9c
        renderer.SetDepthOfField(distance - band, band, distance + band, band);
    } else {
        renderer.SetAllBlurred();
    }
    // The light comes down from behind the camera's right.
    constexpr double kTurn = 0.7857142686843872;    // 0x8200c6c0
    constexpr double kPitch = -0.9285714030265808;  // 0x8200c6b8
    const float flat = static_cast<float>(std::cos(kPitch));
    const XBJam::Vec3 light{flat * static_cast<float>(std::cos(kTurn)), static_cast<float>(std::sin(kPitch)),
                            flat * static_cast<float>(std::sin(kTurn))};
    // The further out the camera, the larger the ground the shadow map covers.
    const float zoom = distance * 0.005f;                                 // 0x82006f40
    const float height = std::clamp(zoom * 150.0f, 50.0f, 150.0f);        // 0x82006f5c, 0x820083d8
    const float size = std::clamp(zoom * 500.0f, 75.0f, 600.0f);          // 0x82003ca8, 0x82009cc0, 0x82007bdc
    renderer.SetLightDirection(light);
    renderer.SetShadowEye(Sub(mvLook, Scale(light, height)));
    renderer.SetShadowBox(size, size, height * 2.0f);
}

void CGameCamera::Apply() {
    mCamera.SetPosition(mvEye);
    mCamera.SetLookAt(mvLook);
    mCamera.SetScreenShift(mfScreenShift);
}

}  // namespace app
