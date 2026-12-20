#pragma once
// Camera-facing 3D effects created by CRenderManager:
//   CBillboard3D       (DestroyBillboard3D 0x821fd700)
//   CBillboard3DGroup  (DestroyBillboard3DGroup 0x821fd808): many billboards, one texture
//   CBeam3D            (DestroyBeam3D): a textured strip between two points
//   CParticles3D       (DestroyParticles3D 0x821fda18)
// All are transparent objects in CRenderTree3D and draw with vertex format
// PositionColourTex.
#include <vector>

#include "render/Particles.h"
#include "render/RenderTree3D.h"
#include "render/SpriteBatch.h"

namespace XBJam {

class CTexture;

// Base for objects that rebuild a dynamic vertex buffer each frame.
class CDynamicObject3D : public IRenderObject3D {
public:
    CDynamicObject3D() { SetTransparent(true); SetCastsShadow(false); }
    ~CDynamicObject3D() override;
    void SetTexture(CTexture* t, int frame = 0) { mpcTexture = t; miFrame = frame; }
    void SetBlendMode(EBlendMode b) { meBlend = b; }
    void Render(CRenderContext3D& ctx) override;
    // Fills mVerts (triangle list) for the given camera.
    virtual void BuildVertices(const CCamera& camera, const CTexture* texture) = 0;
    const std::vector<SBatchVertex>& RetVertices() const { return mVerts; }

protected:
    void AddBillboardQuad(const CCamera& camera, Vec3 centre, Vec2 size, float rotation, Colour colour,
                          const CTexture* texture, int frame);
    CTexture* mpcTexture = nullptr;
    int miFrame = 0;
    EBlendMode meBlend = EBlendMode::Alpha;
    std::vector<SBatchVertex> mVerts;

private:
    IRenderDevice* mpDevice = nullptr;
    BufferHandle mBuffer = 0;
    size_t mCapacity = 0;
};

class CBillboard3D : public CDynamicObject3D {
public:
    void SetPosition(Vec3 p) { mWorld = Mat4::Translation(p); }
    void SetSize(Vec2 s) { mvSize = s; }
    void SetRotation(float r) { mfRotation = r; }
    void BuildVertices(const CCamera& camera, const CTexture* texture) override;

private:
    Vec2 mvSize{1, 1};
    float mfRotation = 0.0f;
};

class CBillboard3DGroup : public CDynamicObject3D {
public:
    struct SBillboard {
        Vec3 position;
        Vec2 size{1, 1};
        float rotation = 0.0f;
        Colour colour{1, 1, 1, 1};
        int frame = 0;
        bool visible = true;
    };
    std::vector<SBillboard> mBillboards;
    void BuildVertices(const CCamera& camera, const CTexture* texture) override;
};

class CBeam3D : public CDynamicObject3D {
public:
    void SetEnds(Vec3 a, Vec3 b) { mvStart = a; mvEnd = b; mWorld = Mat4::Translation((a + b) * 0.5f); }
    void SetWidth(float w) { mfWidth = w; }
    // Texture V scrolls along the beam.
    void SetScroll(float v) { mfScroll = v; }
    void BuildVertices(const CCamera& camera, const CTexture* texture) override;

private:
    Vec3 mvStart, mvEnd{0, 1, 0};
    float mfWidth = 1.0f;
    float mfScroll = 0.0f;
};

class CParticles3D : public CDynamicObject3D, public CParticleSystem {
public:
    CParticles3D() { SetBlendMode(EBlendMode::Additive); }
    void BuildVertices(const CCamera& camera, const CTexture* texture) override;
    Vec3 RetSortPosition() const override;
};

} // namespace XBJam
