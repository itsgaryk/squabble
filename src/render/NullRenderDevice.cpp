#include "render/NullRenderDevice.h"

#include <cstring>

namespace XBJam {

std::unique_ptr<IRenderDevice> CreateNullRenderDevice() { return std::make_unique<NullRenderDevice>(); }

void NullRenderDevice::BeginFrame(int w, int h) {
    draws.clear();
    clears = 0;
    currentTarget = 0;
    backBufferViewport = ComputeLetterbox(w, h);
}

TextureHandle NullRenderDevice::CreateTexture(const TextureDesc& desc, const void*) {
    TextureHandle h = mNext++;
    textures[h] = desc;
    return h;
}

BufferHandle NullRenderDevice::CreateVertexBuffer(size_t bytes, bool) {
    BufferHandle h = mNext++;
    buffers[h].resize(bytes);
    return h;
}

BufferHandle NullRenderDevice::CreateIndexBuffer(size_t bytes, bool dynamic) {
    return CreateVertexBuffer(bytes, dynamic);
}

void NullRenderDevice::UpdateBuffer(BufferHandle buf, size_t offset, size_t bytes, const void* data) {
    auto it = buffers.find(buf);
    if (it == buffers.end()) return;
    if (it->second.size() < offset + bytes) it->second.resize(offset + bytes);
    std::memcpy(it->second.data() + offset, data, bytes);
}

RenderTargetHandle NullRenderDevice::CreateRenderTarget(int width, int height, ETextureFormat colour, bool) {
    TextureDesc d;
    d.width = width;
    d.height = height;
    d.format = colour;
    TextureHandle tex = CreateTexture(d, nullptr);
    RenderTargetHandle h = mNext++;
    targets[h] = {width, height, tex};
    return h;
}

TextureHandle NullRenderDevice::RenderTargetTexture(RenderTargetHandle rt) {
    auto it = targets.find(rt);
    return it == targets.end() ? 0 : it->second.texture;
}

void NullRenderDevice::Draw(const DrawCall& call) {
    RecordedDraw d;
    d.call = call;
    if (call.constants) d.constants = *call.constants;
    d.call.constants = nullptr;
    d.target = currentTarget;
    draws.push_back(d);
}

} // namespace XBJam
