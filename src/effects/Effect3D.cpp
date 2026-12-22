#include "effects/Effect3D.h"

namespace effects {

CEffect3D::CEffect3D(int type, Vec3 position, XBJam::CRenderObject3D* object, bool applyPosition)
    : CEntity3D(type, ToCVector(position), object, false, applyPosition), mpObject(object),
      mpRenderer(Context().renderer), mvPos(position) {}

void CEffect3D::MoveTo(Vec3 p) {
    mvPos = p;
    CEntity3D::SetPosition(ToCVector(p));
}

// ---------------------------------------------------------------- billboard

CBillboardEffect::CBillboardEffect(int type, Vec3 position, const char* pack, int frame)
    : CEffect3D(type, position,
                Context().renderer->CreateBillboard3D(Context().tree3D, Texture(pack), frame)) {
    mpBillboard = static_cast<XBJam::CBillboard3D*>(mpObject);
    mpBillboard->SetPosition(mvPos);
}

CBillboardEffect::~CBillboardEffect() { mpRenderer->DestroyBillboard3D(mpBillboard); }

void CBillboardEffect::SetUniformSize(float size) { SetScale(size, size); }

void CBillboardEffect::SetScale(float x, float y) {
    mfSize = x;
    mpBillboard->SetSize({x, y});
}

void CBillboardEffect::SetRotation(float radians) {
    mfRotation = radians;
    mpBillboard->SetRotation(radians);
}

void CBillboardEffect::SetFrame(const char* pack, int frame) { mpBillboard->SetTexture(Texture(pack), frame); }

// -------------------------------------------------------------------- sheet

CSheetEffect::CSheetEffect(float rate, int type, Vec3 position, const char* pack, int first, int last, bool loop)
    : CBillboardEffect(type, position, pack, first), mfRate(rate), miFirst(first), miCount(last - first + 1),
      mbLoop(loop), mpPack(pack) {}

bool CSheetEffect::Update(float dt) {
    CheckExists();
    mfFrame += mfRate * dt;
    if (mfFrame < static_cast<float>(miCount)) {
        SetFrame(mpPack, miFirst + static_cast<int>(mfFrame));
        return true;
    }
    if (!mbLoop) {
        mfFrame = static_cast<float>(miCount) - 1.0f;
        return false;
    }
    mfFrame = static_cast<float>(miFirst);
    return false;
}

// -------------------------------------------------------------------- group

CGroupEffect::CGroupEffect(int type, Vec3 position, const char* pack)
    : CEffect3D(type, position, Context().renderer->CreateBillboard3DGroup(Context().tree3D, Texture(pack))) {
    mpGroup = static_cast<XBJam::CBillboard3DGroup*>(mpObject);
    mpTexture = Texture(pack);
    mpGroup->mbCameraPlane = true;
    mpGroup->SetPosition(ToCVector(position));
}

CGroupEffect::~CGroupEffect() { mpRenderer->DestroyBillboard3DGroup(mpGroup); }

void CGroupEffect::SetColour(Colour c) { mpGroup->SetColour(c); }

// --------------------------------------------------------------------- beam

CBeamEffect::CBeamEffect(int type, Vec3 position)
    : CEffect3D(type, position, Context().renderer->CreateBeam3D(Context().tree3D, Texture(textures::kEffects))) {
    mpBeam = static_cast<XBJam::CBeam3D*>(mpObject);
}

CBeamEffect::~CBeamEffect() { mpRenderer->DestroyBeam3D(mpBeam); }

void CBeamEffect::SetFrame(int frame) { mpBeam->SetTexture(Texture(textures::kEffects), frame); }

} // namespace effects
