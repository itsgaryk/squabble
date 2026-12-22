#include "render/RenderTree3D.h"

#include <SDL3/SDL_log.h>

#include <algorithm>

#include "render/Camera.h"

namespace XBJam {

void CRenderContext3D::FillConstants(const Mat4& world, ShaderConstants* c) const {
    const SScene3D& s = mScene;
    c->worldViewProj = s.viewProj * world;
    c->worldViewProjShadow = s.shadowViewProj * world;
    c->lightColour = s.lightColour;
    c->lightDirection = s.lightDirection;
    c->ambientColour = s.ambientColour;
    c->fogColour = s.fogColour;
    c->fogNear = s.fogNear;
    c->fogRange = s.fogRange;
    c->nearBlurPlaneStart = s.nearBlurPlaneStart;
    c->nearBlurPlaneRange = s.nearBlurPlaneRange;
    c->farBlurPlaneStart = s.farBlurPlaneStart;
    c->farBlurPlaneRange = s.farBlurPlaneRange;
    c->time = s.time;
}

CRenderObject3D::~CRenderObject3D() {
    if (mpcTree) mpcTree->RemoveRenderObject(this);
}

CRenderTree3D::~CRenderTree3D() { RemoveAllRenderObjects(); }

bool CRenderTree3D::AddRenderObject(CRenderObject3D* o) {
    if (!o) return false;
    if (o->mpcTree == this) {
        SDL_Log("CRenderTree3D::AddRenderObject: You've already added this object");
        return false;
    }
    if (o->mpcTree) o->mpcTree->RemoveRenderObject(o);
    (o->mbTransparent ? mpcTransparent : mpcOpaque).push_back(o);
    o->mpcTree = this;
    return true;
}

bool CRenderTree3D::RemoveRenderObject(CRenderObject3D* o) {
    for (auto* list : {&mpcOpaque, &mpcTransparent}) {
        auto it = std::find(list->begin(), list->end(), o);
        if (it != list->end()) {
            list->erase(it);
            o->mpcTree = nullptr;
            return true;
        }
    }
    SDL_Log("CRenderTree3D::RemoveRenderObject: [INTERNAL] Failed to find render object");
    return false;
}

// 0x8220a8c0 CRenderTree3D::AddRenderObject (interface form, as the engine core calls it)
void CRenderTree3D::AddRenderObject(IRenderObject3D* object, bool bTransparent) {
    auto* o = dynamic_cast<CRenderObject3D*>(object);
    if (!o) return;
    o->SetTransparent(bTransparent);
    AddRenderObject(o);
}

void CRenderTree3D::RemoveRenderObject(IRenderObject3D* object) {
    if (auto* o = dynamic_cast<CRenderObject3D*>(object)) RemoveRenderObject(o);
}

void CRenderTree3D::RemoveAllRenderObjects() {
    for (auto* list : {&mpcOpaque, &mpcTransparent}) {
        for (CRenderObject3D* o : *list) o->mpcTree = nullptr;
        list->clear();
    }
}

void CRenderTree3D::Sort(const CCamera& camera) {
    // Objects may have changed transparency since they were added.
    for (auto it = mpcOpaque.begin(); it != mpcOpaque.end();) {
        if ((*it)->mbTransparent) { mpcTransparent.push_back(*it); it = mpcOpaque.erase(it); } else ++it;
    }
    for (auto it = mpcTransparent.begin(); it != mpcTransparent.end();) {
        if (!(*it)->mbTransparent) { mpcOpaque.push_back(*it); it = mpcTransparent.erase(it); } else ++it;
    }
    for (auto* list : {&mpcOpaque, &mpcTransparent})
        for (CRenderObject3D* o : *list) o->mfViewDepth = camera.RetViewDepth(o->RetSortPosition());
    // 0x82209c00: the nearest first
    std::stable_sort(mpcOpaque.begin(), mpcOpaque.end(),
                     [](const CRenderObject3D* a, const CRenderObject3D* b) { return a->mfViewDepth < b->mfViewDepth; });
    // 0x82209b70: by layer, then the furthest first
    std::stable_sort(mpcTransparent.begin(), mpcTransparent.end(), [](const CRenderObject3D* a, const CRenderObject3D* b) {
        if (a->miLayer != b->miLayer) return a->miLayer < b->miLayer;
        return a->mfViewDepth > b->mfViewDepth;
    });
}

// 0x8220a3f8: one of the two lists
void CRenderTree3D::RenderList(const std::vector<CRenderObject3D*>& list, CRenderContext3D& ctx) {
    if (!mbVisible) return;
    for (CRenderObject3D* o : list)
        if (o->mbVisible && o->RetDrawsInPass(ctx.mePass)) o->Render(ctx);
}

void CRenderTree3D::Render(CRenderContext3D& ctx) {
    RenderOpaque(ctx);
    if (ctx.mePass != ERenderPass3D::ShadowMap) RenderTransparent(ctx); // 0x821fb800 draws one list
}

} // namespace XBJam
