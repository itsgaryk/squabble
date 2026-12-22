#pragma once
// The 3D effect base classes: a CEntity3D that owns the render object it was
// made with and releases it when the entity manager deletes it.
//
// Original layout used by the billboard effects (0x82164328): +0x04 the render
// object, +0x20 a timer, +0x2c onwards the effect's own fields.
#include "effects/Context.h"
#include "engine/Entity.h"

namespace effects {

using XBJam::Colour;
using XBJam::Vec2;
using XBJam::Vec3;

// CEntity3D type ids, as the constructors pass them.
enum EEffectType {
    kDustPuff = 0, kExplosion = 2, kHitSpark = 3, kCard = 3, kScorePopup = 5, kChest = 6, kLightRay = 7,
    kFireball = 8, kSmokePuff = 9, kDebris = 10, kShockwave = 0xb, kSparkleSystem = 0xc, kSmokeSystem = 0xe,
    kSmokeRise = 0xe, kWaterfallBeam = 0x10, kDroplet = 0x11, kHitFlash = 0x12, kDrift = 0x13, kTrail = 0x14,
    kPopRing = 0x16, kFireSystem = 0x18, kFlameBeam = 0x19, kPoofSystem = 0x1a, kSpark = 0x1c, kFlash = 0x1d,
};

inline XBJam::CVector3 ToCVector(Vec3 v) { return {v.x, v.y, v.z}; }

// 0x82163d50 with the render object already made in the 3D tree.
class CEffect3D : public CEntity3D {
public:
    Vec3 Position() const { return mvPos; }
    void MoveTo(Vec3 p);

protected:
    CEffect3D(int type, Vec3 position, XBJam::CRenderObject3D* object, bool applyPosition = true);

    XBJam::CRenderObject3D* mpObject = nullptr;
    XBJam::CRenderManager* mpRenderer = nullptr;
    Vec3 mvPos;
};

// 0x82164328: one camera-facing image (0x821643d0 releases it).
class CBillboardEffect : public CEffect3D {
public:
    ~CBillboardEffect() override; // 0x821643d0
    XBJam::CBillboard3D& Billboard() { return *mpBillboard; }
    float Size() const { return mfSize; }
    float Rotation() const { return mfRotation; }

protected:
    CBillboardEffect(int type, Vec3 position, const char* pack, int frame);
    void SetUniformSize(float size); // 0x82164428
    void SetScale(float x, float y);
    void SetRotation(float radians);
    void SetColour(Colour c) { mpBillboard->SetColour(c); } // 0x821644c8
    void SetFrame(const char* pack, int frame);             // 0x82164470

    XBJam::CBillboard3D* mpBillboard = nullptr;
    float mfSize = 1.0f;
    float mfRotation = 0.0f;
};

// 0x82164100: an image that steps through a run of frames.
class CSheetEffect : public CBillboardEffect {
public:
    bool Update(float dt) override; // 0x82164198

protected:
    CSheetEffect(float rate, int type, Vec3 position, const char* pack, int first, int last, bool loop);

    float mfFrame = 0.0f; // +0x2c
    float mfRate = 0.0f;  // +0x30 (0x82164288)
    int miFirst = 0;
    int miCount = 1;
    bool mbLoop = false;
    const char* mpPack;
};

// 0x82164570: several images in one object, laid out in the camera plane.
class CGroupEffect : public CEffect3D {
public:
    ~CGroupEffect() override; // 0x82164618
    XBJam::CBillboard3DGroup& Group() { return *mpGroup; }

protected:
    CGroupEffect(int type, Vec3 position, const char* pack);
    void SetColour(Colour c);

    XBJam::CBillboard3DGroup* mpGroup = nullptr;
    XBJam::CTexture* mpTexture = nullptr;
};

// A textured strip between two points (0x82200118 / 0x82200120).
class CBeamEffect : public CEffect3D {
public:
    ~CBeamEffect() override;
    XBJam::CBeam3D& Beam() { return *mpBeam; }

protected:
    CBeamEffect(int type, Vec3 position);
    void SetFrame(int frame); // 0x82203dd8

    XBJam::CBeam3D* mpBeam = nullptr;
};

} // namespace effects
