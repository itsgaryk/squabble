#include "render/Sprite.h"

#include "render/RenderContext.h"
#include "render/SpriteBatch.h"
#include "render/Texture.h"

namespace XBJam {

void CSprite::BuildQuad(SBatchVertex out[4]) {
    const Mat4& w = RetWorldMatrix();
    const uint32_t c = PackColour(RetWorldColour());
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    // The quad is the current image's size in pixels times the node scale
    // (0x822088d8 builds T(anchor) * S(scale * image size) from the width and
    // height the sprite keeps at +0x124 / +0x134), so SetScale(1, 1) draws an
    // image at its own size and a 1x1 pixel panel takes SetScale(w, h).
    float sw = 1.0f, sh = 1.0f;
    if (mpcTexture) {
        if (const STextureImage* im = mpcTexture->RetImage(miFrame)) {
            u0 = im->u0; v0 = im->v0; u1 = im->u1; v1 = im->v1;
            if (im->width > 0 && im->height > 0) {
                sw = float(im->width);
                sh = float(im->height);
            }
            if (mbInsetUVs) {
                const STexturePage* page = mpcTexture->RetPage(im->page);
                if (page && page->width > 0 && page->height > 0) {
                    u0 += 1.0f / float(page->width);
                    v0 += 1.0f / float(page->height);
                    u1 -= 1.0f / float(page->width);
                    v1 -= 1.0f / float(page->height);
                }
            }
        }
    }
    // Unit quad (0,0)-(1,-1) in the y-up 2D space, z = 1 as in the original
    // vertices, stretched to the image size about the anchor (the node matrix
    // offsets by anchor * scale; the image needs anchor * scale * size).
    const Vec2 a = RetAnchor();
    const float x0 = -a.x * (sw - 1.0f), x1 = x0 + sw;
    const float y0 = a.y * (sh - 1.0f), y1 = y0 - sh;
    const Vec3 corners[4] = {{x0, y0, 1}, {x1, y0, 1}, {x1, y1, 1}, {x0, y1, 1}};
    const float us[4] = {u0, u1, u1, u0};
    const float vs[4] = {v0, v0, v1, v1};
    for (int i = 0; i < 4; ++i) {
        Vec3 p = w.TransformPoint(corners[i]);
        out[i] = {p.x, p.y, 0.0f, c, us[i], vs[i]};
    }
}

void CSprite::Render(CRenderContext& ctx) {
    if (!mpcTexture) return;
    SBatchVertex quad[4];
    BuildQuad(quad);
    SBatchState st;
    st.technique = meTechnique;
    st.texture0 = ctx.Textures().BindTexture(mpcTexture, miFrame);
    st.blend = meBlend;
    const ShaderConstants* extra = nullptr;
    if (miType != Type_Normal && mpcStencil) {
        st.technique = ETechnique::StencilTextured;
        st.texture1 = ctx.Textures().BindTexture(mpcStencil, miStencilFrame);
    }
    if (st.technique != ETechnique::DefaultTextured && st.technique != ETechnique::StencilTextured) {
        st.unique = true;
        mConstants.time = ctx.mfTime;
        mConstants.diffuseColour = {1, 1, 1, 1}; // colour travels in the vertices
        extra = &mConstants;
    }
    ctx.Batch().AddQuad(st, quad, extra);
}

} // namespace XBJam
