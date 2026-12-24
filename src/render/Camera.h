#pragma once
// XBJam::ICamera / CCamera (..\Source\Render\3D\ICamera.cpp; constructor 0x8220b490).
//
// The original camera stores current and target eye/look-at pairs (initial eye
// (0, 10, -20), look-at origin) so game code can glide between shots
// (GameCamera.lua / AvatarCamera.lua feed CGameCameraData / CAvatarCameraData,
// which call SetPosition/SetLookAt and MoveTo). Left-handed, +Y up.
#include "render/RenderMath.h"
#include "render/Viewport.h"

namespace XBJam {

class CCamera {
public:
    CCamera();

    void SetPosition(Vec3 eye) { mvEye = eye; mvEyeTarget = eye; mfMoveTime = 0; }
    void SetLookAt(Vec3 at) { mvAt = at; mvAtTarget = at; mfMoveTime = 0; }
    void SetUp(Vec3 up) { mvUp = up; }
    // Glides eye and look-at to new values over 'seconds' (smoothstep).
    void MoveTo(Vec3 eye, Vec3 at, float seconds);
    bool RetMoveFinished() const { return mfMoveTime <= 0.0f; }
    void Update(float dt);

    Vec3 RetPosition() const { return mvEye; }
    Vec3 RetLookAt() const { return mvAt; }
    Vec3 RetUp() const { return mvUp; }

    // Vertical field of view in radians; near/far clip distances.
    void SetPerspective(float fovY, float zNear, float zFar) { mfFovY = fovY; mfNear = zNear; mfFar = zFar; mbOrtho = false; }
    // Orthographic view of the given width/height in world units (shadow camera).
    void SetOrthographic(float width, float height, float zNear, float zFar) {
        mfOrthoW = width; mfOrthoH = height; mfNear = zNear; mfFar = zFar; mbOrtho = true;
    }
    // Moves the whole picture right by this many of the 1280 logical pixels.
    void SetScreenShift(float pixels) { mfScreenShift = pixels; }
    float RetNear() const { return mfNear; }
    float RetFar() const { return mfFar; }
    float RetFovY() const { return mfFovY; }

    Mat4 RetViewMatrix() const;
    Mat4 RetProjectionMatrix() const; // uses CameraAspect() for perspective
    Mat4 RetViewProjectionMatrix() const { return RetProjectionMatrix() * RetViewMatrix(); }
    // Distance along the view direction (view-space z); used for sorting.
    float RetViewDepth(Vec3 worldPos) const;
    // Projects a world point to logical 1280x720 screen pixels (y down). Returns false if behind.
    bool WorldToScreen(Vec3 worldPos, Vec2* screen) const;
    // Camera basis vectors in world space (for billboards).
    Vec3 RetRight() const;
    Vec3 RetUpVector() const;
    Vec3 RetForward() const;

private:
    Vec3 mvEye{0, 10, -20};
    Vec3 mvAt{0, 0, 0};
    Vec3 mvUp{0, 1, 0};
    Vec3 mvEyeFrom, mvAtFrom, mvEyeTarget{0, 10, -20}, mvAtTarget{0, 0, 0};
    float mfMoveTime = 0.0f, mfMoveDuration = 0.0f;
    float mfFovY = kPi / 4.0f;
    float mfNear = 1.0f;
    float mfFar = 6500.0f; // 0x82016450
    float mfOrthoW = 40.0f, mfOrthoH = 40.0f;
    float mfScreenShift = 0.0f;
    bool mbOrtho = false;
};

} // namespace XBJam
