#pragma once
// IRenderDevice that draws nothing and records what it was asked to do.
#include <map>
#include <vector>

#include "render/RenderDevice.h"

namespace XBJam {

class NullRenderDevice final : public IRenderDevice {
public:
    struct RecordedDraw {
        DrawCall call;
        ShaderConstants constants;
        RenderTargetHandle target = 0;
    };

    const char* Name() const override { return "null"; }
    void BeginFrame(int w, int h) override;
    void EndFrame() override { ++framesEnded; }

    TextureHandle CreateTexture(const TextureDesc& desc, const void* rgba) override;
    void UpdateTexture(TextureHandle, int, int, int, int, const void*) override { ++textureUpdates; }
    void DestroyTexture(TextureHandle tex) override { textures.erase(tex); }

    BufferHandle CreateVertexBuffer(size_t bytes, bool dynamic) override;
    BufferHandle CreateIndexBuffer(size_t bytes, bool dynamic) override;
    void UpdateBuffer(BufferHandle buf, size_t offset, size_t bytes, const void* data) override;
    void DestroyBuffer(BufferHandle buf) override { buffers.erase(buf); }

    RenderTargetHandle CreateRenderTarget(int width, int height, ETextureFormat colour, bool depth) override;
    TextureHandle RenderTargetTexture(RenderTargetHandle rt) override;
    void DestroyRenderTarget(RenderTargetHandle rt) override { targets.erase(rt); }
    void SetRenderTarget(RenderTargetHandle rt) override { currentTarget = rt; }

    void Clear(const Colour*, const float*, const int*) override { ++clears; }
    void Draw(const DrawCall& call) override;

    // Recorded state.
    std::map<TextureHandle, TextureDesc> textures;
    std::map<BufferHandle, std::vector<uint8_t>> buffers;
    struct Target { int width, height; TextureHandle texture; };
    std::map<RenderTargetHandle, Target> targets;
    std::vector<RecordedDraw> draws;
    RenderTargetHandle currentTarget = 0;
    ViewportRect backBufferViewport;
    int clears = 0, textureUpdates = 0, framesEnded = 0;

private:
    uint32_t mNext = 1;
};

} // namespace XBJam
