#pragma once
// IRenderDevice on OpenGL ES 3.0 / WebGL 2 / desktop OpenGL 3.3 core.
#include <array>
#include <map>
#include <memory>

#include "render/RenderDevice.h"
#include "render/gles3/GLApi.h"

namespace XBJam::gles3 {

class GLES3Device final : public IRenderDevice {
public:
    // The GL context must be current. getProc resolves GL entry points;
    // swap presents the back buffer (may be null for off-screen use).
    GLES3Device(void* (*getProc)(const char*), bool es, void (*swap)());
    ~GLES3Device() override;
    bool RetIsValid() const { return mbValid; }
    // Compiles and links every technique; returns how many failed (logged).
    int CompileAllPrograms();
    // Reads RGBA8 pixels from the current target (origin bottom-left). For tests and screenshots.
    void ReadPixels(int x, int y, int w, int h, void* rgba);

    const char* Name() const override { return "OpenGL ES 3.0"; }
    void BeginFrame(int drawableWidth, int drawableHeight) override;
    void EndFrame() override;

    TextureHandle CreateTexture(const TextureDesc& desc, const void* rgba) override;
    void UpdateTexture(TextureHandle tex, int x, int y, int w, int h, const void* rgba) override;
    void DestroyTexture(TextureHandle tex) override;

    BufferHandle CreateVertexBuffer(size_t bytes, bool dynamic) override;
    BufferHandle CreateIndexBuffer(size_t bytes, bool dynamic) override;
    void UpdateBuffer(BufferHandle buf, size_t offset, size_t bytes, const void* data) override;
    void DestroyBuffer(BufferHandle buf) override;

    RenderTargetHandle CreateRenderTarget(int width, int height, ETextureFormat colour, bool depth) override;
    TextureHandle RenderTargetTexture(RenderTargetHandle rt) override;
    void DestroyRenderTarget(RenderTargetHandle rt) override;
    void SetRenderTarget(RenderTargetHandle rt) override;

    void Clear(const Colour* colour, const float* depth, const int* stencil) override;
    void Draw(const DrawCall& call) override;

private:
    struct Texture { GLuint id = 0; TextureDesc desc; };
    struct Buffer { GLuint id = 0; GLenum target = 0; size_t size = 0; bool dynamic = false; };
    struct Target { GLuint fbo = 0, depth = 0; TextureHandle texture = 0; int width = 0, height = 0; };
    struct Program {
        GLuint id = 0;
        GLint wvp = -1, wvpShadow = -1, secondTex = -1, lightColour = -1, lightDir = -1, ambient = -1,
              diffuse = -1, fogColour = -1, fogNear = -1, fogRange = -1, zBias = -1, blurPlanes = -1,
              userVec3 = -1, time = -1, alphaRef = -1;
        bool failed = false;
    };

    Program* GetProgram(ETechnique t);
    GLuint Compile(GLenum type, const char* body, ETechnique t);
    void ApplyState(const DrawCall& call);
    void BindVertexFormat(EVertexFormat f);

    GLApi gl;
    bool mbValid = false;
    bool mbES = false;
    void (*mSwap)() = nullptr;
    GLuint mVao = 0;
    std::map<uint32_t, Texture> mTextures;
    std::map<uint32_t, Buffer> mBuffers;
    std::map<uint32_t, Target> mTargets;
    std::array<Program, size_t(ETechnique::Count)> mPrograms{};
    uint32_t mNextHandle = 1;
    RenderTargetHandle mCurrentTarget = 0;
    ViewportRect mBackBufferViewport;
    int miDrawableWidth = 0, miDrawableHeight = 0;
};

} // namespace XBJam::gles3
