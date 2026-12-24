#pragma once
// Camera-facing 3D effects created by CRenderManager:
//   CBillboard3D       (DestroyBillboard3D 0x821fd700)
//   CBillboard3DGroup  (DestroyBillboard3DGroup 0x821fd808): many billboards, one texture
//   CBeam3D            (DestroyBeam3D): a textured strip between two points
//   CParticles3D       (DestroyParticles3D 0x821fda18)
// All are transparent objects in CRenderTree3D and draw with vertex format
// PositionColourTex. Billboards and groups draw in the glow pass (no glow of their
// own, 0x8220d300) and the main one, beams (0x8220db78) and particles (0x8220e680)
// only in the main one; none is in the shadow map. Except for particles they take
// the scene's light colour and fog (DefaultTexturedFog, the default technique of
// 0x822243f8).
#include <vector>

#include "render/Particles.h"
#include "render/RenderTree3D.h"
#include "render/SpriteBatch.h"

namespace XBJam {

class CTexture;

// Base for objects that rebuild a dynamic vertex buffer each frame.
class CDynamicObject3D : public CRenderObject3D {
public:
    CDynamicObject3D() { SetTransparent(true); SetCastsShadow(false); }
    ~CDynamicObject3D() override;
    void SetTexture(CTexture* t, int frame = 0) { mpcTexture = t; miFrame = frame; }
    void SetBlendMode(EBlendMode b) { meBlend = b; }
    // Sharp at any distance from the camera, unless the whole picture is blurred.
    void SetInFocus(bool inFocus) { mbInFocus = inFocus; }
    bool RetInFocus() const { return mbInFocus; }
    void Render(CRenderContext3D& ctx) override;
    bool RetDrawsInPass(ERenderPass3D pass) const override { return pass != ERenderPass3D::ShadowMap; }
    // Fills mVerts (triangle list) for the given camera.
    virtual void BuildVertices(const CCamera& camera, const CTexture* texture) = 0;
    const std::vector<SBatchVertex>& RetVertices() const { return mVerts; }

protected:
    void AddBillboardQuad(const CCamera& camera, Vec3 centre, Vec2 size, float rotation, Colour colour,
                          const CTexture* texture, int frame);
    // Draw runs: consecutive quads that share a texture. AddBillboardQuad
    // starts a new run whenever the texture changes, so one object can mix
    // images from several textures and keep its draw order.
    struct SRun {
        const CTexture* texture = nullptr;
        int frame = 0;                // an image of the run (selects the atlas page)
        int page = 0;
        size_t first = 0, count = 0;  // vertices
    };
    virtual float RetZBias(const SScene3D&) const { return 0.0f; }
    CTexture* mpcTexture = nullptr;
    ETechnique meTechnique = ETechnique::DefaultTexturedFog;
    int miFrame = 0;
    EBlendMode meBlend = EBlendMode::Alpha;
    bool mbInFocus = false;
    std::vector<SBatchVertex> mVerts;
    std::vector<SRun> mRuns;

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

// The game's billboard group (IRenderObject3D wrapper 0x82203c98..0x82203d10,
// object 0x8220ce70): the little people are drawn with one group each. The
// original takes 0x18-byte records {x, y, width, height, rotation, image}
// (0x82203d08) with x/y in the camera plane, scaled by the group's scale
// and drawn in record order. Images below the first texture's image count
// come from that texture, the rest from the second one (0x82203c98), with an
// optional remap table for the first (0x82203d10).
class CBillboard3DGroup : public CDynamicObject3D {
public:
    struct SBillboard {
        Vec3 position;
        Vec2 size{1, 1};
        float rotation = 0.0f;
        Colour colour{1, 1, 1, 1};
        int frame = 0;
        bool visible = true;
        // Texture of this billboard; null uses the group's texture.
        const CTexture* texture = nullptr;
    };
    std::vector<SBillboard> mBillboards;
    // When set, positions are offsets in the camera plane (x right, y up,
    // z towards the camera) from the group origin, scaled by mfPlaneScale,
    // and sizes are scaled too: the little people's cardboard cut-outs.
    bool mbCameraPlane = false;
    float mfPlaneScale = 1.0f;
    void BuildVertices(const CCamera& camera, const CTexture* texture) override;

protected:
    float RetZBias(const SScene3D& scene) const override { return scene.billboardZBias; }
};

class CBeam3D : public CDynamicObject3D {
public:
    void SetEnds(Vec3 a, Vec3 b) { mvStart = a; mvEnd = b; mWorld = Mat4::Translation((a + b) * 0.5f); }
    void SetWidth(float w) { mfWidth = w; }
    bool RetDrawsInPass(ERenderPass3D pass) const override { return pass == ERenderPass3D::Main; }
    void BuildVertices(const CCamera& camera, const CTexture* texture) override;

private:
    Vec3 mvStart, mvEnd{0, 1, 0};
    float mfWidth = 1.0f;
};

class CParticles3D : public CDynamicObject3D, public CParticleSystem {
public:
    CParticles3D() {
        SetBlendMode(EBlendMode::Additive);
        meTechnique = ETechnique::DefaultParticle; // no fog and no light
    }
    bool RetDrawsInPass(ERenderPass3D pass) const override { return pass == ERenderPass3D::Main; }
    void BuildVertices(const CCamera& camera, const CTexture* texture) override;
    Vec3 RetSortPosition() const override;
};

} // namespace XBJam
