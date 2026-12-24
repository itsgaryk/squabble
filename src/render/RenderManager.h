#pragma once
// XBJam::CRenderManager (..\Source\Render\CRenderManager.cpp).
//
// Owns the device, the texture/shader/buffer managers and every render object,
// and draws the frame. Constructor 0x821fdc70 (initialises the defaults below,
// then InitD3D 0x821fa860 and the shader manager 0x821fb140). Objects are made
// with Create* and released with Destroy*; the original asserted that Destroy
// ran on the main thread and logged "[INTERNAL] Failed to find <thing>! Did you
// destroy it already?" for unknown pointers, as these do.
//
// Original object layout (vectors are MSVC std::vector, begin at +4 of each):
//   +0x0c render trees  +0x1c sprites   +0x2c triangles  +0x3c lines
//   +0x4c bitmap fonts  +0x5c bitmap texts  +0x6c textures  +0x7c particles
//   +0x114 ms2D (script render tree at +0x118 = ms2D.mpcScriptRenderTree, 0x821f9098)
//   +0x134 cameras  +0x144 debug cubes  +0x154 models  +0x164 billboards
//   +0x174 billboard groups  +0x184 beams  +0x194 particles 3D
//   +0x1a4 u8 shadows enabled, +0x1a5 u8 variance shadow maps, +0x1a8 shadow map size
//   +0x240 post technique override, +0x254 main thread id
// Defaults set by the constructor (globals 0x8284f8c0..0x8284f938):
//   light direction (0,-1,0); shadow camera height 100, ortho 40x40, far plane 2000;
//   0x8284f8f8 = 20.0 and 0x8284f904 = 0.3 are written and never read.
// Frame function 0x821fcae8: see render/PostProcess.h for the passes and
// CRenderManager::Render3D for their render states.
//
// Integration with the engine core (DECOMP-21): CRenderManager is the real
// IRenderManager (engine/Managers.h). Install it before ISystem::CreateSystem:
//   XBJam::ISystem::Factories().render = XBJam::MakeRenderManagerFactory(assets, decoder);
// ISystem::Update then calls IRenderManager::Update(dt) once per frame, which
// runs UpdateCamera, UpdateRenderTrees, DrawRenderTrees, the front-end render
// callback (drawn into the same frame, before post copy) and Present.
// Without a GL context (headless) the factory returns nullptr and the engine
// keeps its no-op manager.
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/Managers.h"
#include "engine/System.h"
#include "render/AssetSource.h"
#include "render/BitmapText.h"
#include "render/Camera.h"
#include "render/Model.h"
#include "render/Objects2D.h"
#include "render/Objects3D.h"
#include "render/PostProcess.h"
#include "render/RenderContext.h"
#include "render/RenderDevice.h"
#include "render/RenderObject.h"
#include "render/RenderTree3D.h"
#include "render/Sprite.h"
#include "render/SpriteBatch.h"
#include "render/Texture.h"

namespace XBJam {

struct SRenderManagerConfig {
    bool shadows = true;        // +0x1a4
    bool varianceShadows = true; // +0x1a5
    int shadowMapSize = 1024;   // +0x1a8
    bool depthOfField = true;
    Colour clearColour{0, 0, 0, 1}; // of the picture when there is no 3D scene
};

class CRenderManager : public IRenderManager {
public:
    CRenderManager(IRenderDevice& device, IAssetSource& assets, IImageDecoder& decoder,
                   const SRenderManagerConfig& config = {});
    // Takes ownership of the device (used by MakeRenderManagerFactory).
    CRenderManager(std::unique_ptr<IRenderDevice> device, IAssetSource& assets, IImageDecoder& decoder,
                   const SRenderManagerConfig& config = {});
    ~CRenderManager() override;
    CRenderManager(const CRenderManager&) = delete;
    CRenderManager& operator=(const CRenderManager&) = delete;

    // ---- 2D ------------------------------------------------------------
    CRenderTree* CreateRenderTree(CRenderTree* parent = nullptr);
    void DestroyRenderTree(CRenderTree* tree);
    // 0x821f9098: the tree Script.CreateSprite/CreateText add to.
    void SetScriptRenderTree(CRenderTree* tree) { mpcScriptRenderTree = tree; }
    CRenderTree* RetScriptRenderTree();

    CSprite* CreateSprite(CRenderTree* tree, CTexture* texture, int frame = 0,
                          CSprite::EType type = CSprite::Type_Normal);
    void DestroySprite(CSprite* sprite);

    // Script CreateFont(pack, spacing). charMap: see CBitmapFont.
    CBitmapFont* CreateBitmapFont(CTexture* texture, std::vector<int> charMap, Vec2 spacing, int size = 0);
    // Loads a font pack ("Textures/BlackFont.xbjampack") and its description
    // (<pack>.font.json, written by the importer; the built-in tables of
    // render/FontGlyphs.h when missing). `spacing` overrides the description's
    // spacing (Script CreateFont passes its own). Null if the texture is missing.
    CBitmapFont* LoadBitmapFont(const std::string& packName, const Vec2* spacing = nullptr);
    CBitmapText* CreateBitmapText(CRenderTree* tree, CBitmapFont* font, const std::string& utf8Text);
    void DestroyBitmapText(CBitmapText* text);

    CParticles* CreateParticles(CRenderTree* tree, CTexture* texture);
    void DestroyParticles(CParticles* particles);

    // ---- 3D ------------------------------------------------------------
    CRenderTree3D* CreateRenderTree3D(CCamera* camera);
    void DestroyRenderTree3D(CRenderTree3D* tree);
    CCamera* CreateCamera();
    void DestroyCamera(CCamera* camera);
    CModel3D* CreateModel3D(CRenderTree3D* tree, CModelData* data);
    void DestroyModel3D(CModel3D* model);
    CBillboard3D* CreateBillboard3D(CRenderTree3D* tree, CTexture* texture, int frame = 0);
    void DestroyBillboard3D(CBillboard3D* billboard);
    CBillboard3DGroup* CreateBillboard3DGroup(CRenderTree3D* tree, CTexture* texture);
    void DestroyBillboard3DGroup(CBillboard3DGroup* group);
    CBeam3D* CreateBeam3D(CRenderTree3D* tree, CTexture* texture, int frame = 0);
    void DestroyBeam3D(CBeam3D* beam);
    CParticles3D* CreateParticles3D(CRenderTree3D* tree, CTexture* texture);
    void DestroyParticles3D(CParticles3D* particles);

    // Lighting, fog, depth-of-field planes and shadow camera used by 3D passes.
    SScene3D& Scene() { return mScene; }
    void SetLightColour(Colour c) { mScene.lightColour = c; }           // 0x821f9188
    void SetLightDirection(Vec3 d) { mScene.lightDirection = d; }       // 0x82200160
    void SetShadowEye(Vec3 eye) { mvShadowEye = eye; }                  // 0x82200168
    // 0x82200170: size and depth of the box the shadow map covers, in front of the shadow eye.
    void SetShadowBox(float width, float height, float depth) {
        mfShadowWidth = width;
        mfShadowHeight = height;
        mfShadowDepth = depth;
    }
    // 0x8220eb78. Without fog the original moves its start out of reach.
    void SetFog(bool enabled, float start, float range, Colour colour);
    // 0x82202ad8: sharp from nearStart to farStart, fully blurred nearRange before the one and
    // farRange beyond the other.
    void SetDepthOfField(float nearStart, float nearRange, float farStart, float farRange);
    // Everything fully blurred, also what CDynamicObject3D::SetInFocus keeps sharp.
    void SetAllBlurred();
    const SRenderManagerConfig& RetConfig() const { return mConfig; }
    void SetPostTechnique(ETechnique t) { mePostTechnique = t; } // +0x240

    // ---- Frame ---------------------------------------------------------
    // IRenderManager::Update(dt) (0x821fcdc0) runs a whole frame through the
    // overrides below, sizing the back buffer from the platform window.
    // Render draws and presents one frame at an explicit drawable size,
    // without advancing time (tools and tests).
    void Render(int drawableWidth, int drawableHeight);
    void DrawFrame(int drawableWidth, int drawableHeight);
    void PresentFrame();

    CTextureManager& TextureManager() { return mTextures; }
    CModelDataManager& ModelDataManager() { return mModels; }
    IRenderDevice& Device() { return mDevice; }
    int RetLastFrame2DDrawCalls() const { return miLast2DDrawCalls; }

protected:
    void UpdateCamera(float dt) override;
    void UpdateRenderTrees(float dt) override;
    void DrawRenderTrees() override;
    void Present() override;

private:
    template <class T> bool DestroyFrom(std::vector<std::unique_ptr<T>>& list, T* obj, const char* what);
    void Render3D();
    void Render2D();

    std::unique_ptr<IRenderDevice> mOwnedDevice;
    IRenderDevice& mDevice;
    SRenderManagerConfig mConfig;
    CTextureManager mTextures;
    CModelDataManager mModels;
    CSpriteBatch mBatch;
    CPostProcess mPost;
    SScene3D mScene;
    Vec3 mvShadowEye{0, 100, 0};                                 // 0x8284f8d0
    float mfShadowWidth = 40.0f, mfShadowHeight = 40.0f;         // 0x8284f930, 0x8284f934
    float mfShadowDepth = 2000.0f;                               // 0x8284f938
    ETechnique mePostTechnique = ETechnique::DefaultPostEffect;
    float mfTime = 0.0f;
    int miLast2DDrawCalls = 0;

    std::vector<std::unique_ptr<CRenderTree>> mRenderTrees;    // +0x0c
    std::vector<std::unique_ptr<CSprite>> mSprites;            // +0x1c
    std::vector<std::unique_ptr<CBitmapFont>> mBitmapFonts;    // +0x4c
    std::vector<std::unique_ptr<CBitmapText>> mBitmapTexts;    // +0x5c
    std::vector<std::unique_ptr<CParticles>> mParticles;       // +0x7c
    std::vector<std::unique_ptr<CRenderTree3D>> mRenderTree3Ds;
    std::vector<std::unique_ptr<CCamera>> mCameras;            // +0x134
    std::vector<std::unique_ptr<CModel3D>> mModel3Ds;          // +0x154
    std::vector<std::unique_ptr<CBillboard3D>> mBillboards;    // +0x164
    std::vector<std::unique_ptr<CBillboard3DGroup>> mBillboardGroups; // +0x174
    std::vector<std::unique_ptr<CBeam3D>> mBeams;              // +0x184
    std::vector<std::unique_ptr<CParticles3D>> mParticles3D;   // +0x194
    CRenderTree* mpcScriptRenderTree = nullptr;                // ms2D.mpcScriptRenderTree
};

// Creates the OpenGL ES 3.0 / WebGL 2 device on the platform window
// (platform::CreateGLContext). Returns nullptr if no context could be made.
std::unique_ptr<IRenderDevice> CreateGLES3Device();

// ISystem::Factories().render entry: creates the GL context and device on the
// platform window and returns a CRenderManager, or nullptr when no context can
// be made. assets and decoder must outlive the system.
std::function<std::unique_ptr<IRenderManager>(const SSystemDesc&)> MakeRenderManagerFactory(
    IAssetSource& assets, IImageDecoder& decoder, SRenderManagerConfig config = {});

} // namespace XBJam
