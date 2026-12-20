#pragma once
// State shared by render objects while a frame is drawn.
#include "render/RenderDevice.h"
#include "render/SpriteBatch.h"

namespace XBJam {

class CTextureManager;
class CCamera;

class CRenderContext {
public:
    CRenderContext(IRenderDevice& device, CTextureManager& textures, CSpriteBatch& batch)
        : mDevice(device), mTextures(textures), mBatch(batch) {}

    IRenderDevice& Device() { return mDevice; }
    CTextureManager& Textures() { return mTextures; }
    CSpriteBatch& Batch() { return mBatch; }

    float mfTime = 0.0f;           // FLOAT_TIME
    const CCamera* mpcCamera = nullptr; // active 3D camera, if any

private:
    IRenderDevice& mDevice;
    CTextureManager& mTextures;
    CSpriteBatch& mBatch;
};

} // namespace XBJam
