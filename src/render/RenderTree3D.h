#pragma once
// 3D scene: XBJam::CRenderObject3D and XBJam::CRenderTree3D. The real objects
// derive from the engine core's XBJam::IRenderObject3D / IRenderTree3D
// interfaces (engine/RenderObject.h; see render/RenderObject.h).
//
// CRenderTree3D::AddRenderObject(object, bTransparent) (0x8220a8c0) puts each
// object in one of two lists: +0x120 opaque objects and +0x130 transparent
// objects (when the bool argument is set). Before drawing,
// 0x8220aa08 sorts them:
//   opaque:      ascending view depth (front to back)            pred 0x82209c00
//   transparent: ascending layer, then descending view depth     pred 0x82209b70
//                (back to front within a layer)
// where view depth is the float at object+0x48 and layer the int at +0x58.
//
// The frame draws the 3D scene several times (see CRenderManager::Render):
// a shadow-map pass, a depth-of-field "glow and blur" pass that writes a blur
// factor per pixel, and the main colour pass.
#include <vector>

#include "engine/RenderObject.h"
#include "render/RenderDevice.h"

namespace XBJam {

class CCamera;
class CTextureManager;

enum class ERenderPass3D : uint8_t {
    ShadowMap,    // 2: DefaultShadowMap into the shadow target; opaque objects only
    GlowAndBlur,  // 1: DefaultGlowAndBlur(AlphaTest): glow colour, alpha = depth-of-field blur factor
    Main,         // 0: lit, fogged, shadowed colour
};

// Per-frame scene constants shared by every 3D object.
struct SScene3D {
    Mat4 view, projection, viewProj;
    Mat4 shadowViewProj;           // light camera, for MATRIX_WORLDVIEWPROJSHADOW
    bool shadowsEnabled = false;
    TextureHandle shadowMap = 0;   // variance shadow map (z, z^2)
    TextureHandle shadowCopies = 0;  // and its smaller copies
    Colour lightColour{1, 1, 1, 1};
    Vec3 lightDirection{0, -1, 0};
    Colour ambientColour{0.5f, 0.5f, 0.5f, 0.0f}; // 0x821fc4d0
    // 0x8220eb78: without fog, a start no drawing reaches (CRenderManager::SetFog).
    Colour fogColour{0, 0, 0, 0};
    float fogNear = 100000.0f, fogRange = 1.0f;
    // 0x8284f924: Z_BIAS of the billboard groups, from the camera's pitch (0x821fc0a0). It keeps
    // people standing on the board from sinking into it when seen from above.
    float billboardZBias = 0.0f;
    float nearBlurPlaneStart = 0.0f, nearBlurPlaneRange = 1.0f;
    float farBlurPlaneStart = 1000.0f, farBlurPlaneRange = 1000.0f;
    bool allBlurred = false;  // the whole picture is a backdrop: nothing stays in focus
    float time = 0.0f;
};

// Alpha test of the opaque objects in the main pass: GREATER 0xfe (0x821fc4d0), so only solid
// pixels are drawn.
constexpr float kOpaqueAlphaRef = 254.5f / 255.0f;

class CRenderContext3D {
public:
    CRenderContext3D(IRenderDevice& device, CTextureManager& textures, const CCamera& camera, const SScene3D& scene)
        : mDevice(device), mTextures(textures), mCamera(camera), mScene(scene) {}
    IRenderDevice& Device() { return mDevice; }
    CTextureManager& Textures() { return mTextures; }
    const CCamera& Camera() const { return mCamera; }
    const SScene3D& Scene() const { return mScene; }
    ERenderPass3D mePass = ERenderPass3D::Main;

    // Fills the scene-wide constants plus world-dependent matrices.
    void FillConstants(const Mat4& world, ShaderConstants* c) const;

private:
    IRenderDevice& mDevice;
    CTextureManager& mTextures;
    const CCamera& mCamera;
    const SScene3D& mScene;
};

class CRenderTree3D;

class CRenderObject3D : public IRenderObject3D {
public:
    CRenderObject3D() = default;
    ~CRenderObject3D() override;
    CRenderObject3D(const CRenderObject3D&) = delete;
    CRenderObject3D& operator=(const CRenderObject3D&) = delete;

    virtual void Render(CRenderContext3D& ctx) = 0;
    // World-space point used for depth sorting.
    virtual Vec3 RetSortPosition() const { return {mWorld.At(0, 3), mWorld.At(1, 3), mWorld.At(2, 3)}; }
    // Whether the object draws in the given pass (shadow casters, DoF writers).
    virtual bool RetDrawsInPass(ERenderPass3D pass) const { return pass != ERenderPass3D::ShadowMap || mbCastsShadow; }

    void SetWorldMatrix(const Mat4& m) { mWorld = m; }
    // IRenderObject3D (engine core): moves the object, keeping rotation and scale.
    void SetPosition(const CVector3& p) override {
        mWorld.m[3][0] = p.x;
        mWorld.m[3][1] = p.y;
        mWorld.m[3][2] = p.z;
    }
    const Mat4& RetWorldMatrix() const { return mWorld; }
    void SetVisible(bool v) { mbVisible = v; }
    bool RetVisible() const { return mbVisible; }
    void SetColour(Colour c) { mcColour = c; }
    Colour RetColour() const { return mcColour; }
    void SetCastsShadow(bool b) { mbCastsShadow = b; }
    // Transparent objects are drawn after opaque ones, by layer then back to front.
    void SetTransparent(bool t) { mbTransparent = t; }
    bool RetTransparent() const { return mbTransparent; }
    void SetLayer(int layer) { miLayer = layer; }
    int RetLayer() const { return miLayer; }

    float mfViewDepth = 0.0f; // +0x48, refreshed by CRenderTree3D::Sort

protected:
    friend class CRenderTree3D;
    Mat4 mWorld;
    Colour mcColour{1, 1, 1, 1};
    bool mbVisible = true;
    bool mbCastsShadow = true;
    bool mbTransparent = false;
    int miLayer = 0;
    CRenderTree3D* mpcTree = nullptr;
};

class CRenderTree3D : public IRenderTree3D {
public:
    CRenderTree3D() = default;
    ~CRenderTree3D() override;

    // 0x8220a8c0. Logs "You've already added this object" on duplicates.
    bool AddRenderObject(CRenderObject3D* object);
    // 0x8220a5c0
    bool RemoveRenderObject(CRenderObject3D* object);
    // IRenderTree3D (engine core): the flag picks the transparent list.
    void AddRenderObject(IRenderObject3D* object, bool bTransparent) override;
    void RemoveRenderObject(IRenderObject3D* object) override;
    void RemoveAllRenderObjects();

    void SetCamera(CCamera* camera) { mpcCamera = camera; }
    CCamera* RetCamera() const { return mpcCamera; }
    void SetVisible(bool v) { mbVisible = v; }
    bool RetVisible() const { return mbVisible; }

    // 0x8220aa08: refreshes view depths and sorts both lists.
    void Sort(const CCamera& camera);
    // Draws one pass: opaque list then transparent list. The frame draws the glow between the two.
    void Render(CRenderContext3D& ctx);
    void RenderOpaque(CRenderContext3D& ctx) { RenderList(mpcOpaque, ctx); }
    void RenderTransparent(CRenderContext3D& ctx) { RenderList(mpcTransparent, ctx); }

    const std::vector<CRenderObject3D*>& RetOpaqueObjects() const { return mpcOpaque; }
    const std::vector<CRenderObject3D*>& RetTransparentObjects() const { return mpcTransparent; }

private:
    void RenderList(const std::vector<CRenderObject3D*>& list, CRenderContext3D& ctx);
    std::vector<CRenderObject3D*> mpcOpaque;      // +0x120
    std::vector<CRenderObject3D*> mpcTransparent; // +0x130
    CCamera* mpcCamera = nullptr;
    bool mbVisible = true;
};

} // namespace XBJam
