#pragma once
// Other 2D render objects created by CRenderManager.
#include "render/Particles.h"
#include "render/RenderDevice.h"
#include "render/RenderObject.h"

namespace XBJam {

class CTexture;

// XBJam::CParticles: 2D particles in the render tree (places in pixels, y down; sizes as
// a part of the image).
class CParticles : public CRenderObject, public CParticleSystem {
public:
    void SetTexture(CTexture* t) { mpcTexture = t; }
    void SetBlendMode(EBlendMode b) { meBlend = b; }
    void Render(CRenderContext& ctx) override;

private:
    CTexture* mpcTexture = nullptr;
    EBlendMode meBlend = EBlendMode::Additive;
};

// Flat-coloured triangles/lines ("Transfer %d Triangles", "Transfer %d Lines"
// in the render manager); used for debug drawing and simple UI shapes.
class CTriangle2D : public CRenderObject {
public:
    Vec2 mvPoints[3];
    void Render(CRenderContext& ctx) override;
};

} // namespace XBJam
