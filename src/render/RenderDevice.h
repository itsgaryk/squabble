#pragma once
// Backend-agnostic GPU interface.
//
// XBJam drove Direct3D 9 on Xenos directly from its render objects. Squabble
// routes those calls through IRenderDevice so the scene code (render trees,
// sprites, models, post-processing) is shared by every backend. The first
// backend is OpenGL ES 3.0 / WebGL 2 (gles3/GLES3Device); NullRenderDevice
// records calls for tests.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

#include "render/RenderMath.h"
#include "render/Viewport.h"

namespace XBJam {

using TextureHandle = uint32_t;      // 0 = none
using BufferHandle = uint32_t;       // 0 = none
using RenderTargetHandle = uint32_t; // 0 = the back buffer (letterboxed 1280x720)

// Vertex layouts registered by the original XBJam::SetVertexFormat
// (table at 0x82017e28, 7 entries of D3DVERTEXELEMENT9, FVF codes at 0x82018170).
enum class EVertexFormat : uint8_t {
    Position = 0,                    // P            12 bytes  (FVF 0x002)
    PositionTex = 1,                 // P T0         20 bytes  (FVF 0x102)
    PositionTex2 = 2,                // P T0 T1      28 bytes  (FVF 0x302)
    PositionColourTex = 3,           // P C T0       24 bytes  (FVF 0x142)
    PositionNormalTex = 4,           // P N T0       32 bytes  (FVF 0x112)
    PositionNormalTex2 = 5,          // P N T0 T1    40 bytes  (FVF 0x312)
    Particle = 6,                    // P C S        24 bytes  (colour + float2 scale)
    Count
};
size_t VertexStride(EVertexFormat f);

// Draw techniques, one per technique the original effect files defined. The
// names match XBJam's CShaderManager lookups so data that names techniques
// keeps working; the GLSL implementing them is new.
enum class ETechnique : uint8_t {
    // XBJam/Default.fx
    DefaultNonTextured,
    DefaultTextured,
    DefaultTexturedFog,
    DefaultTexturedLit,
    DefaultCameraTextureCopy,
    DefaultCameraRemoteTextureCopy,
    DefaultShadowNonTextured,
    DefaultShadowTextured,
    DefaultShadowTexturedLit,
    DefaultShadowTexturedLit2Tex,
    DefaultShadowMap,
    DefaultShadowMapAlphaTest,
    DefaultVideo,
    DefaultParticle,
    DefaultParticle2D,
    // XBJam/GlowBlur.fx
    DefaultGlowAndBlur,
    DefaultGlowAndBlurAlphaTest,
    // XBJam/Post.fx
    DefaultPostApplyGlow,
    DefaultPostCalcBlurEffect,
    DefaultPostScaledEffect,
    DefaultPostEffect,
    DefaultPostCopy,
    HorizontalDepthVariance,
    VerticalDepthVariance,
    // Shaders/TestShaders.fx (game-specific)
    WobbleVertex2D,
    WobbleVertex3D,
    WobblePixel,
    DefaultTexturedZBias,
    StencilTextured,
    CameraStencilTextured,
    CameraRemoteStencilTextured,
    PieSlice,
    Count
};
const char* TechniqueName(ETechnique t);
bool TechniqueFromName(const std::string& name, ETechnique* out);

enum class EBlendMode : uint8_t {
    Opaque,          // blending off
    Alpha,           // SRCALPHA, INVSRCALPHA (XBJam default for 2D and transparent 3D)
    Additive,        // SRCALPHA, ONE (particles)
    Add,             // ONE, ONE (the glow over the scene)
    Multiply,        // DESTCOLOR, ZERO
};
enum class EDepthMode : uint8_t { Off, Test, TestWrite, Write };
enum class ECullMode : uint8_t { None, Back, Front };
enum class EPrimitive : uint8_t { Triangles, TriangleStrip, TriangleFan, Lines, LineStrip, Points };

enum class ETextureFormat : uint8_t {
    RGBA8,      // A8R8G8B8 on the 360
    RG16F,      // G16R16F: variance shadow map (z, z^2)
    Depth24S8,  // D24S8
};
enum class ETextureFilter : uint8_t { Point, Linear, LinearMipmap };
enum class ETextureWrap : uint8_t { Clamp, Repeat };

struct TextureDesc {
    int width = 0, height = 0;
    ETextureFormat format = ETextureFormat::RGBA8;
    ETextureFilter filter = ETextureFilter::Linear;
    ETextureWrap wrap = ETextureWrap::Clamp;
    bool dynamic = false; // updated often (CTextureDynamic)
};

// Values bound to the shader semantics the original effects declared
// (MATRIX_WORLDVIEWPROJ, COLOUR_DIFFUSE, FOG_NEAR, ...). See CShader.
struct ShaderConstants {
    Mat4 worldViewProj;                 // MATRIX_WORLDVIEWPROJ
    Mat4 worldViewProjShadow;           // MATRIX_WORLDVIEWPROJSHADOW
    Mat4 secondTexture;                 // MATRIX_SECONDTEXTURE
    Colour lightColour{1, 1, 1, 1};     // LIGHT0_COLOUR
    Vec3 lightDirection{0, -1, 0};      // LIGHT0_DIRECTION
    Colour ambientColour{0, 0, 0, 0};   // COLOUR_AMBIENT
    Colour diffuseColour{1, 1, 1, 1};   // COLOUR_DIFFUSE
    Colour fogColour{0, 0, 0, 0};       // FOG_COLOUR
    float fogNear = 0.0f;               // FOG_NEAR
    float fogRange = 1.0f;              // FOG_RANGE
    float zBias = 0.0f;                 // Z_BIAS (also used as a mode flag by several shaders)
    float nearBlurPlaneStart = 0.0f;    // NEAR_BLUR_PLANE_START
    float nearBlurPlaneRange = 1.0f;    // NEAR_BLUR_PLANE_RANGE
    float farBlurPlaneStart = 0.0f;     // FAR_BLUR_PLANE_START
    float farBlurPlaneRange = 1.0f;     // FAR_BLUR_PLANE_RANGE
    float oneOverNearClip = 0.0f;       // ONE_OVER_NEAR_CLIP
    float clipScaler = 0.0f;            // CLIP_SCALER
    Vec4 userVec3{0, 0, 0, 0};          // USER_VEC3
    float time = 0.0f;                  // FLOAT_TIME
};

struct DrawCall {
    ETechnique technique = ETechnique::DefaultTextured;
    EVertexFormat vertexFormat = EVertexFormat::PositionTex;
    EPrimitive primitive = EPrimitive::Triangles;
    BufferHandle vertexBuffer = 0;
    BufferHandle indexBuffer = 0; // 16-bit indices; 0 = non-indexed
    uint32_t first = 0;           // first vertex (or index)
    uint32_t count = 0;           // vertices (or indices)
    TextureHandle textures[4] = {0, 0, 0, 0}; // samplers s0..s3
    EBlendMode blend = EBlendMode::Alpha;
    EDepthMode depth = EDepthMode::Off;
    ECullMode cull = ECullMode::None;
    // Alpha test GREATER: pixels with no more alpha than this are left out (below 0: none are).
    // The techniques that draw the scene use it.
    float alphaRef = -1.0f;
    const ShaderConstants* constants = nullptr; // required
};

class IRenderDevice {
public:
    virtual ~IRenderDevice() = default;

    virtual const char* Name() const = 0;

    // Frame boundaries. The drawable size is the window's size in pixels.
    virtual void BeginFrame(int drawableWidth, int drawableHeight) = 0;
    virtual void EndFrame() = 0;

    virtual TextureHandle CreateTexture(const TextureDesc& desc, const void* rgba = nullptr) = 0;
    // Replaces a rectangle of an RGBA8 texture (CTexture::LockRectangle / UnlockRectangle).
    virtual void UpdateTexture(TextureHandle tex, int x, int y, int w, int h, const void* rgba) = 0;
    virtual void DestroyTexture(TextureHandle tex) = 0;

    virtual BufferHandle CreateVertexBuffer(size_t bytes, bool dynamic) = 0;
    virtual BufferHandle CreateIndexBuffer(size_t bytes, bool dynamic) = 0;
    virtual void UpdateBuffer(BufferHandle buf, size_t offset, size_t bytes, const void* data) = 0;
    virtual void DestroyBuffer(BufferHandle buf) = 0;

    // Off-screen colour target (+ optional depth) whose colour can be sampled.
    virtual RenderTargetHandle CreateRenderTarget(int width, int height, ETextureFormat colour, bool depth) = 0;
    virtual TextureHandle RenderTargetTexture(RenderTargetHandle rt) = 0;
    virtual void DestroyRenderTarget(RenderTargetHandle rt) = 0;
    // 0 selects the back buffer; its viewport is the letterbox rectangle.
    virtual void SetRenderTarget(RenderTargetHandle rt) = 0;

    virtual void Clear(const Colour* colour, const float* depth, const int* stencil) = 0;
    virtual void Draw(const DrawCall& call) = 0;
};

// Records the calls made on it; used by tests and headless runs.
std::unique_ptr<IRenderDevice> CreateNullRenderDevice();

} // namespace XBJam
