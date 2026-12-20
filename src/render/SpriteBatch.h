#pragma once
// Batches 2D quads/triangles that share a technique, texture and blend mode.
//
// The original drew every CSprite and CBitmapText with its own DrawPrimitive
// call (world matrix and COLOUR_DIFFUSE as shader constants). Here vertices are
// transformed and coloured on the CPU so consecutive objects that share state
// become one draw, while keeping the exact back-to-front order of the render tree.
#include <cstdint>
#include <vector>

#include "render/RenderDevice.h"

namespace XBJam {

struct SBatchVertex { // EVertexFormat::PositionColourTex, 24 bytes
    float x, y, z;
    uint32_t colour; // RGBA8, R in the lowest byte
    float u, v;
};
static_assert(sizeof(SBatchVertex) == 24);

struct SBatchState {
    ETechnique technique = ETechnique::DefaultTextured;
    TextureHandle texture0 = 0;
    TextureHandle texture1 = 0;
    EBlendMode blend = EBlendMode::Alpha;
    // Objects using special techniques (wobble, pie slice...) need their own
    // shader constants and are never merged with neighbours.
    bool unique = false;
    bool operator==(const SBatchState& o) const {
        return !unique && !o.unique && technique == o.technique && texture0 == o.texture0 &&
               texture1 == o.texture1 && blend == o.blend;
    }
};

class CSpriteBatch {
public:
    static constexpr size_t kMaxVertices = 6 * 4096;

    explicit CSpriteBatch(IRenderDevice& device);
    ~CSpriteBatch();

    void Begin(const Mat4& viewProj);
    // Adds a quad given its four corners in order top-left, top-right,
    // bottom-right, bottom-left (as two triangles).
    void AddQuad(const SBatchState& state, const SBatchVertex quad[4], const ShaderConstants* extra = nullptr);
    void AddTriangles(const SBatchState& state, const SBatchVertex* verts, size_t count,
                      const ShaderConstants* extra = nullptr);
    void Flush();
    void End() { Flush(); }

    // Statistics for tests and the debug overlay.
    int RetDrawCalls() const { return miDrawCalls; }
    size_t RetPendingVertices() const { return mVertices.size(); }

private:
    IRenderDevice& mDevice;
    BufferHandle mBuffer = 0;
    std::vector<SBatchVertex> mVertices;
    SBatchState mState;
    ShaderConstants mConstants;
    Mat4 mViewProj;
    bool mbHaveState = false;
    int miDrawCalls = 0;
};

} // namespace XBJam
