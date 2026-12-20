#include "render/RenderManager.h"

#include <SDL3/SDL_log.h>

#include <algorithm>

#include "platform/Platform.h"
#include "render/FontGlyphs.h"
#include "render/Viewport.h"

namespace XBJam {

CRenderManager::CRenderManager(IRenderDevice& device, IAssetSource& assets, IImageDecoder& decoder,
                               const SRenderManagerConfig& config)
    : mDevice(device), mConfig(config), mTextures(device, assets, decoder), mModels(device, mTextures, assets),
      mBatch(device), mPost(device) {
    SDL_Log("CRenderManager: Creating render manager (%s)", device.Name());
    mPost.Init(mConfig.shadows ? mConfig.shadowMapSize : 0);
    mScene.lightDirection = {0, -1, 0};
    SDL_Log("CRenderManager: Initialised render manager successfully");
}

CRenderManager::CRenderManager(std::unique_ptr<IRenderDevice> device, IAssetSource& assets,
                               IImageDecoder& decoder, const SRenderManagerConfig& config)
    : CRenderManager(*device, assets, decoder, config) {
    mOwnedDevice = std::move(device);
}

CRenderManager::~CRenderManager() {
    // Objects first (they unlink from trees), then trees.
    mSprites.clear();
    mBitmapTexts.clear();
    mParticles.clear();
    mModel3Ds.clear();
    mBillboards.clear();
    mBillboardGroups.clear();
    mBeams.clear();
    mParticles3D.clear();
    mRenderTree3Ds.clear();
    mRenderTrees.clear();
}

template <class T>
bool CRenderManager::DestroyFrom(std::vector<std::unique_ptr<T>>& list, T* obj, const char* what) {
    auto it = std::find_if(list.begin(), list.end(), [&](const std::unique_ptr<T>& p) { return p.get() == obj; });
    if (it == list.end()) {
        SDL_Log("CRenderManager: [INTERNAL] Failed to find %s! Did you destroy it already?", what);
        return false;
    }
    list.erase(it);
    return true;
}

// ---- 2D -------------------------------------------------------------------
CRenderTree* CRenderManager::CreateRenderTree(CRenderTree* parent) {
    mRenderTrees.push_back(std::make_unique<CRenderTree>());
    CRenderTree* t = mRenderTrees.back().get();
    if (parent) parent->AddRenderObject(t);
    if (!mpcScriptRenderTree && !parent) mpcScriptRenderTree = t;
    return t;
}

void CRenderManager::DestroyRenderTree(CRenderTree* tree) {
    if (tree == mpcScriptRenderTree) mpcScriptRenderTree = nullptr;
    DestroyFrom(mRenderTrees, tree, "render tree");
}

CRenderTree* CRenderManager::RetScriptRenderTree() {
    if (!mpcScriptRenderTree) SDL_Log("CRenderManager::RetScriptRenderTree: No render tree set for the script system to use!");
    return mpcScriptRenderTree;
}

CSprite* CRenderManager::CreateSprite(CRenderTree* tree, CTexture* texture, int frame, CSprite::EType type) {
    mSprites.push_back(std::make_unique<CSprite>(type));
    CSprite* s = mSprites.back().get();
    s->SetTexture(texture, frame);
    if (tree) tree->AddRenderObject(s);
    return s;
}

void CRenderManager::DestroySprite(CSprite* s) { DestroyFrom(mSprites, s, "sprite"); }

CBitmapFont* CRenderManager::CreateBitmapFont(CTexture* texture, std::vector<int> charMap, Vec2 spacing, int size) {
    mBitmapFonts.push_back(std::make_unique<CBitmapFont>(texture, std::move(charMap), spacing, size));
    if (mBitmapFonts.back()->RetSpansPages())
        SDL_Log("CBitmapFont: Performance warning! Font spans multiple texture pages!");
    return mBitmapFonts.back().get();
}

CBitmapFont* CRenderManager::LoadBitmapFont(const std::string& packName, const Vec2* spacing) {
    CTexture* texture = mTextures.LoadTexture(packName);
    if (!texture) return nullptr;
    SFontDescription desc;
    std::vector<uint8_t> file;
    std::string error;
    const std::string path = FontDescriptionPathFor(packName);
    if (!mTextures.Assets().ReadFile(path, &file) ||
        !ParseFontDescription(std::string_view(reinterpret_cast<const char*>(file.data()), file.size()), &desc, &error)) {
        if (!error.empty()) SDL_Log("CRenderManager: bad font description '%s': %s", path.c_str(), error.c_str());
        desc.charMap = CharMapFromGlyphs(BuiltInGlyphsForPack(packName));
        desc.spacing = DefaultSpacingForPack(packName);
        desc.lineHeight = 0;
    }
    return CreateBitmapFont(texture, std::move(desc.charMap), spacing ? *spacing : desc.spacing, desc.lineHeight);
}

CBitmapText* CRenderManager::CreateBitmapText(CRenderTree* tree, CBitmapFont* font, const std::string& text) {
    mBitmapTexts.push_back(std::make_unique<CBitmapText>(font));
    CBitmapText* t = mBitmapTexts.back().get();
    t->SetText(text);
    if (tree) tree->AddRenderObject(t);
    return t;
}

void CRenderManager::DestroyBitmapText(CBitmapText* t) { DestroyFrom(mBitmapTexts, t, "bitmap text"); }

CParticles* CRenderManager::CreateParticles(CRenderTree* tree, CTexture* texture) {
    mParticles.push_back(std::make_unique<CParticles>());
    CParticles* p = mParticles.back().get();
    p->SetTexture(texture);
    if (tree) tree->AddRenderObject(p);
    return p;
}

void CRenderManager::DestroyParticles(CParticles* p) { DestroyFrom(mParticles, p, "particles"); }

// ---- 3D -------------------------------------------------------------------
CRenderTree3D* CRenderManager::CreateRenderTree3D(CCamera* camera) {
    mRenderTree3Ds.push_back(std::make_unique<CRenderTree3D>());
    mRenderTree3Ds.back()->SetCamera(camera);
    return mRenderTree3Ds.back().get();
}

void CRenderManager::DestroyRenderTree3D(CRenderTree3D* t) { DestroyFrom(mRenderTree3Ds, t, "render tree 3D"); }

CCamera* CRenderManager::CreateCamera() {
    mCameras.push_back(std::make_unique<CCamera>());
    return mCameras.back().get();
}

void CRenderManager::DestroyCamera(CCamera* c) {
    for (auto& t : mRenderTree3Ds)
        if (t->RetCamera() == c) t->SetCamera(nullptr);
    DestroyFrom(mCameras, c, "camera");
}

CModel3D* CRenderManager::CreateModel3D(CRenderTree3D* tree, CModelData* data) {
    mModel3Ds.push_back(std::make_unique<CModel3D>(data));
    CModel3D* m = mModel3Ds.back().get();
    if (tree) tree->AddRenderObject(m);
    return m;
}

void CRenderManager::DestroyModel3D(CModel3D* m) { DestroyFrom(mModel3Ds, m, "debug object"); }

CBillboard3D* CRenderManager::CreateBillboard3D(CRenderTree3D* tree, CTexture* texture, int frame) {
    mBillboards.push_back(std::make_unique<CBillboard3D>());
    CBillboard3D* b = mBillboards.back().get();
    b->SetTexture(texture, frame);
    if (tree) tree->AddRenderObject(b);
    return b;
}

void CRenderManager::DestroyBillboard3D(CBillboard3D* b) { DestroyFrom(mBillboards, b, "billboard"); }

CBillboard3DGroup* CRenderManager::CreateBillboard3DGroup(CRenderTree3D* tree, CTexture* texture) {
    mBillboardGroups.push_back(std::make_unique<CBillboard3DGroup>());
    CBillboard3DGroup* g = mBillboardGroups.back().get();
    g->SetTexture(texture);
    if (tree) tree->AddRenderObject(g);
    return g;
}

void CRenderManager::DestroyBillboard3DGroup(CBillboard3DGroup* g) { DestroyFrom(mBillboardGroups, g, "billboard group"); }

CBeam3D* CRenderManager::CreateBeam3D(CRenderTree3D* tree, CTexture* texture, int frame) {
    mBeams.push_back(std::make_unique<CBeam3D>());
    CBeam3D* b = mBeams.back().get();
    b->SetTexture(texture, frame);
    if (tree) tree->AddRenderObject(b);
    return b;
}

void CRenderManager::DestroyBeam3D(CBeam3D* b) { DestroyFrom(mBeams, b, "beam"); }

CParticles3D* CRenderManager::CreateParticles3D(CRenderTree3D* tree, CTexture* texture) {
    mParticles3D.push_back(std::make_unique<CParticles3D>());
    CParticles3D* p = mParticles3D.back().get();
    p->SetTexture(texture);
    if (tree) tree->AddRenderObject(p);
    return p;
}

void CRenderManager::DestroyParticles3D(CParticles3D* p) { DestroyFrom(mParticles3D, p, "particles"); }

// ---- Frame ----------------------------------------------------------------
// 0x821fcdc0 CRenderManager::Update, step 1: the camera.
void CRenderManager::UpdateCamera(float dt) {
    for (auto& c : mCameras) c->Update(dt);
}

// Step 2: time and the simulated objects (particles) in the render trees.
void CRenderManager::UpdateRenderTrees(float dt) {
    mfTime += dt;
    for (auto& p : mParticles) p->Update(dt);
    for (auto& p : mParticles3D) p->Update(dt);
}

// Step 3: draw, sized to the window's drawable (1280x720 when there is none).
void CRenderManager::DrawRenderTrees() {
    int w = 0, h = 0;
    platform::DrawableSize(&w, &h);
    if (w <= 0 || h <= 0) {
        w = kLogicalWidth;
        h = kLogicalHeight;
    }
    DrawFrame(w, h);
}

// Step 5: 0x821fa7b0 present.
void CRenderManager::Present() { PresentFrame(); }

void CRenderManager::Render3D() {
    bool any = false;
    const Colour clearShadow{1, 1, 1, 1};
    const Colour clearBlur{0, 0, 0, 1}; // alpha 1: background counts as "far" (most blurred)
    const float one = 1.0f;
    mDevice.SetRenderTarget(mPost.RetSceneTarget());
    mDevice.Clear(&mConfig.clearColour, &one, nullptr);
    mDevice.SetRenderTarget(mPost.RetBlurTarget());
    mDevice.Clear(&clearBlur, &one, nullptr);

    for (auto& tree : mRenderTree3Ds) {
        CCamera* cam = tree->RetCamera();
        if (!tree->RetVisible() || !cam) continue;
        any = true;
        tree->Sort(*cam);
        mScene.view = cam->RetViewMatrix();
        mScene.projection = cam->RetProjectionMatrix();
        mScene.viewProj = mScene.projection * mScene.view;
        mScene.time = mfTime;

        CCamera shadowCam;
        shadowCam.SetPosition(mvShadowEye);
        shadowCam.SetLookAt(mvShadowAt);
        shadowCam.SetUp({0, 0, 1});
        shadowCam.SetOrthographic(40.0f, 40.0f, 1.0f, 2000.0f); // 0x8284f930/34/38
        mScene.shadowViewProj = shadowCam.RetViewProjectionMatrix();
        mScene.shadowsEnabled = mConfig.shadows && mPost.RetShadowTarget() != 0;
        mScene.shadowMap = mPost.RetShadowTexture();

        if (mScene.shadowsEnabled) {
            SScene3D shadowScene = mScene;
            shadowScene.viewProj = mScene.shadowViewProj;
            CRenderContext3D sctx(mDevice, mTextures, shadowCam, shadowScene);
            sctx.mePass = ERenderPass3D::ShadowMap;
            mDevice.SetRenderTarget(mPost.RetShadowTarget());
            mDevice.Clear(&clearShadow, &one, nullptr);
            tree->Render(sctx);
            if (mConfig.varianceShadows) mPost.BlurShadowMap();
        }
        CRenderContext3D ctx(mDevice, mTextures, *cam, mScene);
        if (mConfig.depthOfField) {
            ctx.mePass = ERenderPass3D::GlowAndBlur;
            mDevice.SetRenderTarget(mPost.RetBlurTarget());
            tree->Render(ctx);
        }
        ctx.mePass = ERenderPass3D::Main;
        mDevice.SetRenderTarget(mPost.RetSceneTarget());
        tree->Render(ctx);
    }

    if (any) {
        mPost.ApplyDepthOfField(mConfig.depthOfField, mePostTechnique);
    } else {
        mDevice.SetRenderTarget(mPost.RetFinalTarget());
        mDevice.Clear(&mConfig.clearColour, nullptr, nullptr);
    }
}

void CRenderManager::Render2D() {
    mDevice.SetRenderTarget(mPost.RetFinalTarget());
    CRenderContext ctx(mDevice, mTextures, mBatch);
    ctx.mfTime = mfTime;
    mBatch.Begin(Projection2D());
    for (auto& tree : mRenderTrees)
        if (!tree->RetParent() && tree->RetVisible()) tree->Render(ctx);
    mBatch.End();
    miLast2DDrawCalls = mBatch.RetDrawCalls();
}

void CRenderManager::DrawFrame(int drawableWidth, int drawableHeight) {
    mDevice.BeginFrame(drawableWidth, drawableHeight);
    Render3D();
    Render2D();
    // The final target stays bound so the front-end callback draws on top.
}

void CRenderManager::PresentFrame() {
    mPost.Present();
    mDevice.EndFrame();
}

void CRenderManager::Render(int drawableWidth, int drawableHeight) {
    DrawFrame(drawableWidth, drawableHeight);
    PresentFrame();
}

std::function<std::unique_ptr<IRenderManager>(const SSystemDesc&)> MakeRenderManagerFactory(
    IAssetSource& assets, IImageDecoder& decoder, SRenderManagerConfig config) {
    return [&assets, &decoder, config](const SSystemDesc&) -> std::unique_ptr<IRenderManager> {
        std::unique_ptr<IRenderDevice> device = CreateGLES3Device();
        if (!device) return nullptr;
        return std::make_unique<CRenderManager>(std::move(device), assets, decoder, config);
    };
}

} // namespace XBJam
