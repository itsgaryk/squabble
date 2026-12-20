#include "render/SpriteBatch.h"

namespace XBJam {

CSpriteBatch::CSpriteBatch(IRenderDevice& device) : mDevice(device) {
    mBuffer = mDevice.CreateVertexBuffer(kMaxVertices * sizeof(SBatchVertex), true);
    mVertices.reserve(kMaxVertices);
}

CSpriteBatch::~CSpriteBatch() { mDevice.DestroyBuffer(mBuffer); }

void CSpriteBatch::Begin(const Mat4& viewProj) {
    mViewProj = viewProj;
    mVertices.clear();
    mbHaveState = false;
    miDrawCalls = 0;
}

void CSpriteBatch::AddQuad(const SBatchState& state, const SBatchVertex q[4], const ShaderConstants* extra) {
    const SBatchVertex tri[6] = {q[0], q[1], q[2], q[0], q[2], q[3]};
    AddTriangles(state, tri, 6, extra);
}

void CSpriteBatch::AddTriangles(const SBatchState& state, const SBatchVertex* verts, size_t count,
                                const ShaderConstants* extra) {
    if (count == 0) return;
    if (!mbHaveState || !(state == mState) || mVertices.size() + count > kMaxVertices) {
        Flush();
        mState = state;
        mbHaveState = true;
        mConstants = extra ? *extra : ShaderConstants{};
        mConstants.worldViewProj = mViewProj;
    }
    mVertices.insert(mVertices.end(), verts, verts + count);
}

void CSpriteBatch::Flush() {
    if (mVertices.empty()) return;
    mDevice.UpdateBuffer(mBuffer, 0, mVertices.size() * sizeof(SBatchVertex), mVertices.data());
    DrawCall dc;
    dc.technique = mState.technique;
    dc.vertexFormat = EVertexFormat::PositionColourTex;
    dc.primitive = EPrimitive::Triangles;
    dc.vertexBuffer = mBuffer;
    dc.count = uint32_t(mVertices.size());
    dc.textures[0] = mState.texture0;
    dc.textures[1] = mState.texture1;
    dc.blend = mState.blend;
    dc.depth = EDepthMode::Off;
    dc.constants = &mConstants;
    mDevice.Draw(dc);
    ++miDrawCalls;
    mVertices.clear();
}

} // namespace XBJam
