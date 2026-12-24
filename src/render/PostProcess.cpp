#include "render/PostProcess.h"

namespace XBJam {

namespace {
struct QuadVertex { float x, y, z, u, v; }; // EVertexFormat::PositionTex
// Full-screen quad in clip space as a 4-vertex fan. Every full-screen pass samples
// render targets, whose rows are stored bottom-up, so v = 1 is the top.
const QuadVertex kQuad[4] = {{-1, 1, 0, 0, 1}, {1, 1, 0, 1, 1}, {1, -1, 0, 1, 0}, {-1, -1, 0, 0, 0}};
} // namespace

CPostProcess::CPostProcess(IRenderDevice& device) : mDevice(device) {
    mQuad = mDevice.CreateVertexBuffer(sizeof(kQuad), false);
    mDevice.UpdateBuffer(mQuad, 0, sizeof(kQuad), kQuad);
}

CPostProcess::~CPostProcess() {
    Release();
    mDevice.DestroyBuffer(mQuad);
}

void CPostProcess::Release() {
    for (RenderTargetHandle* rt : {&mScene, &mBlur, &mGlow, &mResolve, &mScaled, &mFinal, &mShadow, &mShadowTemp,
                                   &mShadowCopies}) {
        if (*rt) mDevice.DestroyRenderTarget(*rt);
        *rt = 0;
    }
    for (RenderTargetHandle rt : mShadowSmaller) mDevice.DestroyRenderTarget(rt);
    mShadowSmaller.clear();
}

void CPostProcess::Init(int shadowMapSize) {
    Release();
    miWidth = RetViewWidth();
    mScene = mDevice.CreateRenderTarget(miWidth, kLogicalHeight, ETextureFormat::RGBA8, true);
    mBlur = mDevice.CreateRenderTarget(miWidth, kLogicalHeight, ETextureFormat::RGBA8, true);
    mGlow = mDevice.CreateRenderTarget(miWidth / 4, kLogicalHeight / 4, ETextureFormat::RGBA8, false);
    mResolve = mDevice.CreateRenderTarget(miWidth, kLogicalHeight, ETextureFormat::RGBA8, false);
    mScaled = mDevice.CreateRenderTarget(miWidth / 4, kLogicalHeight / 4, ETextureFormat::RGBA8, false);
    mFinal = mDevice.CreateRenderTarget(miWidth, kLogicalHeight, ETextureFormat::RGBA8, false);
    miShadowSize = shadowMapSize;
    if (shadowMapSize > 0) {
        mShadow = mDevice.CreateRenderTarget(shadowMapSize, shadowMapSize, ETextureFormat::RGBA8, true);
        mShadowTemp = mDevice.CreateRenderTarget(shadowMapSize, shadowMapSize, ETextureFormat::RGBA8, false);
        constexpr float kSmallest = 0.03125f;  // 0x82016398, one part of 32 pixels
        for (int size = shadowMapSize / 2; float(size) * kSmallest >= 1.0f; size /= 2)
            mShadowSmaller.push_back(mDevice.CreateRenderTarget(size, size, ETextureFormat::RGBA8, false));
        if (!mShadowSmaller.empty())
            mShadowCopies =
                mDevice.CreateRenderTarget(shadowMapSize * 3 / 4, shadowMapSize / 2, ETextureFormat::RGBA8, false);
    }
}

void CPostProcess::FollowViewWidth() {
    if (miWidth != 0 && miWidth != RetViewWidth()) Init(miShadowSize);
}

TextureHandle CPostProcess::RetShadowTexture() const {
    return mShadow ? mDevice.RenderTargetTexture(mShadow) : 0;
}

TextureHandle CPostProcess::RetShadowCopies() const {
    return mShadowCopies ? mDevice.RenderTargetTexture(mShadowCopies) : 0;
}

void CPostProcess::DrawFullScreen(ETechnique technique, TextureHandle t0, TextureHandle t1, const ShaderConstants* c,
                                  EBlendMode blend) {
    ShaderConstants defaults;
    DrawCall dc;
    dc.technique = technique;
    dc.vertexFormat = EVertexFormat::PositionTex;
    dc.primitive = EPrimitive::TriangleFan;
    dc.vertexBuffer = mQuad;
    dc.count = 4;
    dc.textures[0] = t0;
    dc.textures[1] = t1;
    dc.blend = blend;
    dc.depth = EDepthMode::Off;
    dc.constants = c ? c : &defaults; // worldViewProj = identity: the quad is in clip space
    mDevice.Draw(dc);
}

// 0x821f93f0
void CPostProcess::BlurShadowMap() {
    if (!mShadow) return;
    ShaderConstants c;
    c.userVec3 = {1.0f / float(miShadowSize), 1.0f / float(miShadowSize), 0, 0}; // texel size
    mDevice.SetRenderTarget(mShadowTemp);
    DrawFullScreen(ETechnique::HorizontalDepthVariance, mDevice.RenderTargetTexture(mShadow), 0, &c);
    mDevice.SetRenderTarget(mShadow);
    DrawFullScreen(ETechnique::VerticalDepthVariance, mDevice.RenderTargetTexture(mShadowTemp), 0, &c);

    c.userVec3.z = 1.0f;  // to half the size
    RenderTargetHandle larger = mShadow;
    for (RenderTargetHandle smaller : mShadowSmaller) {
        mDevice.SetRenderTarget(smaller);
        DrawFullScreen(ETechnique::VerticalDepthVariance, mDevice.RenderTargetTexture(larger), 0, &c);
        larger = smaller;
    }
    if (!mShadowCopies) return;
    c.userVec3.z = 2.0f;  // as it is
    mDevice.SetRenderTarget(mShadowCopies);
    const float width = float(miShadowSize) * 0.75f, height = float(miShadowSize) * 0.5f;
    float size = height, x = 0.0f, y = 0.0f;
    for (RenderTargetHandle smaller : mShadowSmaller) {
        // The quad covers -1 to 1.
        c.worldViewProj = Mat4::Translation({(x * 2.0f + size) / width - 1.0f, (y * 2.0f + size) / height - 1.0f, 0.0f}) *
                          Mat4::Scale({size / width, size / height, 1.0f});
        DrawFullScreen(ETechnique::VerticalDepthVariance, mDevice.RenderTargetTexture(smaller), 0, &c);
        if (x > 0.0f) y += size;
        x = height;
        size *= 0.5f;
    }
}

void CPostProcess::ScaleGlow() {
    mDevice.SetRenderTarget(mGlow);
    DrawFullScreen(ETechnique::DefaultPostScaledEffect, mDevice.RenderTargetTexture(mBlur));
}

void CPostProcess::ApplyGlow() {
    DrawFullScreen(ETechnique::DefaultPostApplyGlow, mDevice.RenderTargetTexture(mGlow), 0, nullptr, EBlendMode::Add);
}

void CPostProcess::ApplyDepthOfField(bool depthOfField, ETechnique postTechnique) {
    if (!depthOfField) {
        mDevice.SetRenderTarget(mFinal);
        DrawFullScreen(ETechnique::DefaultPostCopy, mDevice.RenderTargetTexture(mScene));
        return;
    }
    // 0x821f9da0: scene rgb + blur factor alpha -> resolve
    mDevice.SetRenderTarget(mResolve);
    DrawFullScreen(ETechnique::DefaultPostCalcBlurEffect, mDevice.RenderTargetTexture(mScene),
                   mDevice.RenderTargetTexture(mBlur));
    // 0x821f9fb0: quarter-resolution blurred copy
    mDevice.SetRenderTarget(mScaled);
    DrawFullScreen(ETechnique::DefaultPostScaledEffect, mDevice.RenderTargetTexture(mResolve));
    // 0x821fa160: Poisson depth of field
    mDevice.SetRenderTarget(mFinal);
    DrawFullScreen(postTechnique, mDevice.RenderTargetTexture(mResolve), mDevice.RenderTargetTexture(mScaled));
}

void CPostProcess::Present() {
    mDevice.SetRenderTarget(0);
    const Colour black{0, 0, 0, 1};
    mDevice.Clear(&black, nullptr, nullptr);
    DrawFullScreen(ETechnique::DefaultPostCopy, mDevice.RenderTargetTexture(mFinal));
}

} // namespace XBJam
