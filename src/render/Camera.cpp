#include "render/Camera.h"

namespace XBJam {

CCamera::CCamera() : mvEyeFrom(mvEye), mvAtFrom(mvAt) {}

void CCamera::MoveTo(Vec3 eye, Vec3 at, float seconds) {
    if (seconds <= 0.0f) {
        mvEye = mvEyeTarget = eye;
        mvAt = mvAtTarget = at;
        mfMoveTime = 0.0f;
        return;
    }
    mvEyeFrom = mvEye;
    mvAtFrom = mvAt;
    mvEyeTarget = eye;
    mvAtTarget = at;
    mfMoveDuration = mfMoveTime = seconds;
}

void CCamera::Update(float dt) {
    if (mfMoveTime <= 0.0f) return;
    mfMoveTime -= dt;
    if (mfMoveTime <= 0.0f) {
        mfMoveTime = 0.0f;
        mvEye = mvEyeTarget;
        mvAt = mvAtTarget;
        return;
    }
    float t = 1.0f - mfMoveTime / mfMoveDuration;
    t = t * t * (3.0f - 2.0f * t);
    mvEye = Lerp(mvEyeFrom, mvEyeTarget, t);
    mvAt = Lerp(mvAtFrom, mvAtTarget, t);
}

Mat4 CCamera::RetViewMatrix() const { return Mat4::LookAtLH(mvEye, mvAt, mvUp); }

Mat4 CCamera::RetProjectionMatrix() const {
    if (mbOrtho)
        return Mat4::OrthoOffCenterLH(-mfOrthoW * 0.5f, mfOrthoW * 0.5f, -mfOrthoH * 0.5f, mfOrthoH * 0.5f, mfNear, mfFar);
    Mat4 projection = Mat4::PerspectiveFovLH(mfFovY, CameraAspect(), mfNear, mfFar);
    projection.At(0, 2) = 2.0f * mfScreenShift / float(RetViewWidth());
    return projection;
}

float CCamera::RetViewDepth(Vec3 p) const { return Dot(p - mvEye, RetForward()); }

bool CCamera::WorldToScreen(Vec3 p, Vec2* screen) const {
    Vec4 c = RetViewProjectionMatrix() * Vec4(p, 1.0f);
    if (c.w <= 0.0f) return false;
    float nx = c.x / c.w, ny = c.y / c.w;
    if (screen) *screen = {(nx * 0.5f + 0.5f) * float(RetViewWidth()) - RetViewMargin(), (0.5f - ny * 0.5f) * float(kLogicalHeight)};
    return true;
}

Vec3 CCamera::RetForward() const { return Normalize(mvAt - mvEye); }
Vec3 CCamera::RetRight() const { return Normalize(Cross(mvUp, RetForward())); }
Vec3 CCamera::RetUpVector() const { return Cross(RetForward(), RetRight()); }

} // namespace XBJam
