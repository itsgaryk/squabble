#include "render/Sprite.h"

#include "render/RenderContext.h"
#include "render/SpriteBatch.h"
#include "render/Texture.h"

namespace XBJam {

void CSprite::BuildQuad(SBatchVertex out[4]) {
    const Mat4& w = RetWorldMatrix();
    const uint32_t c = PackColour(RetWorldColour());
    float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
    if (mpcTexture) {
        if (const STextureImage* im = mpcTexture->RetImage(miFrame)) {
            u0 = im->u0; v0 = im->v0; u1 = im->u1; v1 = im->v1;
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
    // Unit quad (0,0)-(1,-1) in the y-up 2D space, z = 1 as in the original vertices.
    const Vec3 corners[4] = {{0, 0, 1}, {1, 0, 1}, {1, -1, 1}, {0, -1, 1}};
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
