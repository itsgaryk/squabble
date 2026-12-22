#include "render/Objects2D.h"

#include <cmath>

#include "render/RenderContext.h"
#include "render/Texture.h"

namespace XBJam {

// 0x8220aad8
void CParticles::Render(CRenderContext& ctx) {
    if (mParticles.empty()) return;
    const Mat4& w = RetWorldMatrix();
    const Colour node = RetWorldColour();
    SBatchState st;
    st.technique = ETechnique::DefaultTextured;
    st.blend = meBlend;
    for (const SParticle& p : mParticles) {
        st.texture0 = ctx.Textures().BindTexture(mpcTexture, p.frame);
        const STextureImage* im = mpcTexture ? mpcTexture->RetImage(p.frame) : nullptr;
        float u0 = im ? im->u0 : 0, v0 = im ? im->v0 : 0, u1 = im ? im->u1 : 1, v1 = im ? im->v1 : 1;
        // The size is a scale of the image, as 0x8220aad8 has it.
        float h = CParticleSystem::CurrentSize(p) * (im ? static_cast<float>(im->height) : 1.0f) * 0.5f;
        float c = std::cos(p.rotation) * h, s = std::sin(p.rotation) * h;
        const uint32_t col = PackColour(CParticleSystem::CurrentColour(p) * node);
        // Particle positions are in pixels with y down; the tree space is y-up.
        const Vec2 off[4] = {{-c + s, -s - c}, {c + s, s - c}, {c - s, s + c}, {-c - s, -s + c}};
        const float us[4] = {u0, u1, u1, u0}, vs[4] = {v0, v0, v1, v1};
        SBatchVertex q[4];
        for (int i = 0; i < 4; ++i) {
            Vec3 pw = w.TransformPoint({p.position.x + off[i].x, -(p.position.y + off[i].y), 1});
            q[i] = {pw.x, pw.y, 0, col, us[i], vs[i]};
        }
        ctx.Batch().AddQuad(st, q);
    }
}

void CTriangle2D::Render(CRenderContext& ctx) {
    const Mat4& w = RetWorldMatrix();
    const uint32_t col = PackColour(RetWorldColour());
    SBatchState st;
    st.technique = ETechnique::DefaultTextured;
    st.texture0 = ctx.Textures().RetWhiteTexture();
    SBatchVertex v[3];
    for (int i = 0; i < 3; ++i) {
        Vec3 p = w.TransformPoint({mvPoints[i].x, -mvPoints[i].y, 1});
        v[i] = {p.x, p.y, 0, col, 0.5f, 0.5f};
    }
    ctx.Batch().AddTriangles(st, v, 3);
}

} // namespace XBJam
