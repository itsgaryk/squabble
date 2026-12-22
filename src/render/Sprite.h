#pragma once
// XBJam::CSprite (constructor 0x82208158, render 0x82208a60, vertices 0x82208478).
//
// A textured unit quad scaled by the node transform, so SetScale(w, h) sets the
// size in pixels (scripts call Script.SetScale(h, 1280, 80) for a full-width panel).
// Type 1 sprites use one texture (FVF XYZ|TEX1, 4 vertices, triangle fan);
// other types add a second "stencil" texture whose alpha masks the first
// (technique StencilTextured, FVF XYZ|TEX2). Original fields:
//   +0x120 type, +0x144 CTexture*, +0x148 stencil CTexture*, +0x154/+0x158 frames,
//   +0x164 frame index, +0x174 u8 inset UVs by one texel.
#include "render/RenderObject.h"
#include "render/RenderDevice.h"

namespace XBJam {

class CTexture;

class CSprite : public CRenderObject {
public:
    enum EType { Type_Normal = 1, Type_Stencil = 2 };

    explicit CSprite(EType type = Type_Normal) : miType(type) {}

    // Script.SetData(handle, texture, frame)
    // 0x82208270
    void SetTexture(CTexture* texture, int frame = 0) { mpcTexture = texture; miFrame = frame; }
    void SetFrame(int frame) { miFrame = frame; }
    CTexture* RetTexture() const { return mpcTexture; }
    int RetFrame() const { return miFrame; }

    void SetStencilTexture(CTexture* texture, int frame = 0) { mpcStencil = texture; miStencilFrame = frame; }

    void SetTechnique(ETechnique t) { meTechnique = t; }
    ETechnique RetTechnique() const { return meTechnique; }
    void SetBlendMode(EBlendMode b) { meBlend = b; }

    // Shrinks the UV rectangle by one texel on each side to avoid bleeding.
    void SetInsetUVs(bool inset) { mbInsetUVs = inset; }

    // Per-sprite constants for special techniques (PieSlice, Wobble...).
    ShaderConstants& Constants() { return mConstants; }

    // Fills the four corners (TL, TR, BR, BL) in 2D world space, before projection.
    void BuildQuad(struct SBatchVertex out[4]);

    void Render(CRenderContext& ctx) override;

private:
    EType miType;
    CTexture* mpcTexture = nullptr;
    int miFrame = 0;
    CTexture* mpcStencil = nullptr;
    int miStencilFrame = 0;
    ETechnique meTechnique = ETechnique::DefaultTextured;
    EBlendMode meBlend = EBlendMode::Alpha;
    bool mbInsetUVs = false;
    ShaderConstants mConstants;
};

} // namespace XBJam
