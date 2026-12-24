#pragma once
// Full-screen passes of XBJam's frame (CRenderManager::InitD3D 0x821fa860 creates
// the surfaces; the frame function 0x821fcae8 runs them).
//
// Original surfaces (1280x720 unless noted):
//   front buffer texture, scene resolve texture (A8R8G8B8), scaled scene resolve
//   (320x180), blur texture, tiling render target + depth (predicated tiling,
//   Xbox only), post render target + depth, scaled post render target (320x180),
//   shadow depth buffer / variance shadow map (G16R16F, square, size from the
//   render manager config).
// Pass order of 0x821fcae8:
//   1. 0x821fb800 shadow map: scene with DefaultShadowMap(AlphaTest); VSM blurs
//      it with HorizontalDepthVariance + VerticalDepthVariance (0x821f93f0).
//   2. 0x821fbea0 camera matrices and sorting, then 0x821f9958: scene with
//      DefaultGlowAndBlur(AlphaTest), colour = the object's glow colour and
//      alpha = ComputeDepthBlur(z) into the blur texture.
//   3. 0x821f9fb0(1) scale the blur texture down to 320x180 (Scaled technique).
//   4. 0x821fc4d0 main colour pass (lit, fogged, shadowed): opaque objects, the
//      scaled glow added over the whole picture (ApplyGlow, 0x821f9b58), then
//      transparent objects.
//   5. 0x821fa160 post: CalcBlur (scene rgb + blur alpha -> scene resolve),
//      Scaled (5-tap box filter to 320x180), PostEffect (8-tap Poisson
//      depth-of-field mixing full and quarter resolution), drawn with an
//      orthographic 1280x720 (or 1280x960) projection, z range 0..10, as a
//      3-vertex RECTLIST.
// Then the 2D render trees are drawn on top and the frame is presented.
//
// GL port: shadow moments are packed into RGBA8 (two 16-bit fixed-point values)
// because float colour targets are optional on GLES 3.0 / WebGL 2. The smaller copies of the
// shadow map (its mip levels) are targets of their own, as packed values cannot be averaged by
// the GPU, and OpenGL 3.3 cannot draw into one level of a texture while it reads another.
#include <vector>

#include "render/RenderDevice.h"

namespace XBJam {

class CPostProcess {
public:
    explicit CPostProcess(IRenderDevice& device);
    ~CPostProcess();

    // (Re)creates targets. Shadow map size 0 disables shadows.
    void Init(int shadowMapSize);
    void FollowViewWidth();  // KEEP(wide-screen): Init again when the view's width is another

    RenderTargetHandle RetSceneTarget() const { return mScene; }       // main colour pass
    RenderTargetHandle RetBlurTarget() const { return mBlur; }         // glow colour + DoF factor pass
    RenderTargetHandle RetShadowTarget() const { return mShadow; }     // shadow moments
    RenderTargetHandle RetFinalTarget() const { return mFinal; }       // post output + 2D
    TextureHandle RetShadowTexture() const;
    int RetShadowMapSize() const { return miShadowSize; }

    // The smaller copies of the shadow map, down to 32 pixels, side by side in one texture: the
    // first at the left, the others in a column beside it. For ground that is far away.
    TextureHandle RetShadowCopies() const;
    // Separable 5-tap Gaussian blur of the shadow moments (VSM), and the smaller copies.
    void BlurShadowMap();
    // 0x821f9fb0(1): the glow colours at a quarter of the size, softened.
    void ScaleGlow();
    // 0x821f9b58: adds them to the scene (the current target).
    void ApplyGlow();
    // CalcBlur + Scaled + PostEffect into the final target. When depthOfField is
    // false the scene is copied straight to the final target.
    void ApplyDepthOfField(bool depthOfField, ETechnique postTechnique = ETechnique::DefaultPostEffect);
    // Copies the final target to the back buffer (letterboxed by the device).
    void Present();

    // Draws a textured full-screen quad into the current target.
    void DrawFullScreen(ETechnique technique, TextureHandle t0, TextureHandle t1 = 0, const ShaderConstants* c = nullptr,
                        EBlendMode blend = EBlendMode::Opaque);

private:
    void Release();
    IRenderDevice& mDevice;
    BufferHandle mQuad = 0;
    RenderTargetHandle mScene = 0, mBlur = 0, mGlow = 0, mResolve = 0, mScaled = 0, mFinal = 0;
    RenderTargetHandle mShadow = 0, mShadowTemp = 0;
    std::vector<RenderTargetHandle> mShadowSmaller;  // each half the size of the one before
    RenderTargetHandle mShadowCopies = 0;
    int miShadowSize = 0;
    int miWidth = 0;
};

} // namespace XBJam
