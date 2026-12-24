#include "render/Objects3D.h"

#include <algorithm>
#include <cmath>

#include "render/Camera.h"
#include "render/Texture.h"

namespace XBJam {

CDynamicObject3D::~CDynamicObject3D() {
    if (mpDevice && mBuffer) mpDevice->DestroyBuffer(mBuffer);
}

void CDynamicObject3D::AddBillboardQuad(const CCamera& camera, Vec3 centre, Vec2 size, float rotation, Colour colour,
                                        const CTexture* texture, int frame) {
    const STextureImage* im = texture ? texture->RetImage(frame) : nullptr;
    float u0 = im ? im->u0 : 0, v0 = im ? im->v0 : 0, u1 = im ? im->u1 : 1, v1 = im ? im->v1 : 1;
    Vec3 right = camera.RetRight(), up = camera.RetUpVector();
    float c = std::cos(rotation), s = std::sin(rotation);
    Vec3 rx = (right * c + up * s) * (size.x * 0.5f);
    Vec3 ry = (up * c - right * s) * (size.y * 0.5f);
    const uint32_t col = PackColour(colour);
    Vec3 p[4] = {centre - rx + ry, centre + rx + ry, centre + rx - ry, centre - rx - ry};
    SBatchVertex q[4] = {{p[0].x, p[0].y, p[0].z, col, u0, v0}, {p[1].x, p[1].y, p[1].z, col, u1, v0},
                         {p[2].x, p[2].y, p[2].z, col, u1, v1}, {p[3].x, p[3].y, p[3].z, col, u0, v1}};
    const SBatchVertex tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
    const int page = im ? im->page : 0;
    if (mRuns.empty() || mRuns.back().texture != texture || mRuns.back().page != page)
        mRuns.push_back({texture, frame, page, mVerts.size(), 0});
    mRuns.back().count += 6;
    mVerts.insert(mVerts.end(), tri, tri + 6);
}

// 0x8220c880 (billboard), 0x8220d300 (group), 0x8220db78 (beam), 0x8220e680 (particles)
void CDynamicObject3D::Render(CRenderContext3D& ctx) {
    mVerts.clear();
    mRuns.clear();
    BuildVertices(ctx.Camera(), mpcTexture);
    if (mVerts.empty()) return;
    IRenderDevice& dev = ctx.Device();
    if (mpDevice != &dev || mCapacity < mVerts.size()) {
        if (mpDevice && mBuffer) mpDevice->DestroyBuffer(mBuffer);
        mpDevice = &dev;
        mCapacity = std::max<size_t>(mVerts.size(), 64);
        mBuffer = dev.CreateVertexBuffer(mCapacity * sizeof(SBatchVertex), true);
    }
    dev.UpdateBuffer(mBuffer, 0, mVerts.size() * sizeof(SBatchVertex), mVerts.data());
    ShaderConstants c;
    ctx.FillConstants(Mat4{}, &c); // vertices are already in world space
    c.diffuseColour = mcColour;
    DrawCall dc;
    dc.vertexFormat = EVertexFormat::PositionColourTex;
    dc.vertexBuffer = mBuffer;
    dc.constants = &c;
    if (ctx.mePass == ERenderPass3D::GlowAndBlur) {
        dc.technique = ETechnique::DefaultGlowAndBlurAlphaTest;
        dc.blend = EBlendMode::Opaque;
        dc.depth = EDepthMode::Test;
        c.diffuseColour = {0, 0, 0, 0};
        if (mbInFocus && !ctx.Scene().allBlurred) {
            constexpr float kOutOfReach = 1e6f;  // every depth lies between the two planes
            c.nearBlurPlaneStart = -kOutOfReach;
            c.farBlurPlaneStart = kOutOfReach;
        }
    } else {
        dc.technique = meTechnique;
        c.zBias = RetZBias(ctx.Scene());
        dc.blend = meBlend;
        dc.depth = EDepthMode::Test;
    }
    // Objects that add raw vertices (beams) have no runs: one draw.
    if (mRuns.empty()) mRuns.push_back({mpcTexture, miFrame, 0, 0, mVerts.size()});
    for (const SRun& run : mRuns) {
        dc.first = uint32_t(run.first);
        dc.count = uint32_t(run.count);
        dc.textures[0] = ctx.Textures().BindTexture(run.texture, run.frame);
        dev.Draw(dc);
    }
}

// 0x8220c980 and, turned to the camera, 0x8220cab8
void CBillboard3D::BuildVertices(const CCamera& camera, const CTexture* texture) {
    AddBillboardQuad(camera, {mWorld.At(0, 3), mWorld.At(1, 3), mWorld.At(2, 3)}, mvSize, mfRotation, {1, 1, 1, 1},
                     texture, miFrame);
}

// 0x8220ce70 and, turned to the camera, 0x8220d6c8
void CBillboard3DGroup::BuildVertices(const CCamera& camera, const CTexture* texture) {
    if (!mbCameraPlane) {
        for (const SBillboard& b : mBillboards)
            if (b.visible)
                AddBillboardQuad(camera, mWorld.TransformPoint(b.position), b.size, b.rotation, b.colour,
                                 b.texture ? b.texture : texture, b.frame);
        return;
    }
    const Vec3 origin{mWorld.At(0, 3), mWorld.At(1, 3), mWorld.At(2, 3)};
    const Vec3 right = camera.RetRight(), up = camera.RetUpVector(), back = camera.RetForward() * -1.0f;
    const float k = mfPlaneScale;
    for (const SBillboard& b : mBillboards) {
        if (!b.visible) continue;
        const Vec3 centre = origin + right * (b.position.x * k) + up * (b.position.y * k) + back * (b.position.z * k);
        AddBillboardQuad(camera, centre, b.size * k, b.rotation, b.colour, b.texture ? b.texture : texture, b.frame);
    }
}

// 0x8220dc78 and 0x8220dd80: the image once along the whole beam, its top at the far end.
void CBeam3D::BuildVertices(const CCamera& camera, const CTexture* texture) {
    const STextureImage* im = texture ? texture->RetImage(miFrame) : nullptr;
    float u0 = im ? im->u0 : 0, v0 = im ? im->v0 : 0, u1 = im ? im->u1 : 1, v1 = im ? im->v1 : 1;
    Vec3 axis = mvEnd - mvStart;
    Vec3 toEye = camera.RetPosition() - (mvStart + mvEnd) * 0.5f;
    Vec3 side = Normalize(Cross(axis, toEye)) * (mfWidth * 0.5f);
    const uint32_t col = PackColour({1, 1, 1, 1});
    Vec3 p[4] = {mvStart - side, mvStart + side, mvEnd + side, mvEnd - side};
    SBatchVertex q[4] = {{p[0].x, p[0].y, p[0].z, col, u0, v1}, {p[1].x, p[1].y, p[1].z, col, u1, v1},
                         {p[2].x, p[2].y, p[2].z, col, u1, v0}, {p[3].x, p[3].y, p[3].z, col, u0, v0}};
    const SBatchVertex tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
    mVerts.insert(mVerts.end(), tri, tri + 6);
}

// 0x8220e398
void CParticles3D::BuildVertices(const CCamera& camera, const CTexture* texture) {
    for (const SParticle& p : mParticles) {
        float s = CParticleSystem::CurrentSize(p);
        AddBillboardQuad(camera, mWorld.TransformPoint(p.position), {s, s}, p.rotation, CParticleSystem::CurrentColour(p),
                         texture, p.frame);
    }
}

Vec3 CParticles3D::RetSortPosition() const {
    if (mParticles.empty()) return CRenderObject3D::RetSortPosition();
    Vec3 sum;
    for (const SParticle& p : mParticles) sum = sum + p.position;
    return mWorld.TransformPoint(sum * (1.0f / float(mParticles.size())));
}

} // namespace XBJam
