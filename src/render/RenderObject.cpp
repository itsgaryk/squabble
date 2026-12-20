#include "render/RenderObject.h"

#include <SDL3/SDL_log.h>

#include <algorithm>

namespace XBJam {

CRenderObject::CRenderObject() = default;

CRenderObject::~CRenderObject() {
    if (mpcParent) mpcParent->RemoveRenderObject(this);
}

void CRenderObject::SetDepth(int depth) {
    if (depth == miDepth) return;
    miDepth = depth;
    if (mpcParent) mpcParent->ChildDepthChanged();
}

void CRenderObject::SetPosition(const CVector2& p) { mvPosition = {p.x, p.y}; MarkTransformDirty(); }
void CRenderObject::SetScale(Vec2 s) { mvScale = s; MarkTransformDirty(); }
void CRenderObject::SetAnchor(Vec2 a) { mvAnchor = a; MarkTransformDirty(); }
void CRenderObject::SetRotation(float r) { mfRotation = r; MarkTransformDirty(); }

void CRenderObject::MarkTransformDirty() {
    mbTransformDirty = true;
    if (auto* tree = dynamic_cast<CRenderTree*>(this)) tree->MarkChildrenDirty();
}

Mat4 CRenderObject::RetLocalMatrix() const {
    // Column-vector form of Scale * Tanchor * RotZ(-rot) * T(x,-y) (D3DX row order).
    return Mat4::Translation({mvPosition.x, -mvPosition.y, 0.0f}) * Mat4::RotationZ(-mfRotation) *
           Mat4::Translation({-mvAnchor.x * mvScale.x, mvAnchor.y * mvScale.y, 0.0f}) *
           Mat4::Scale({mvScale.x, mvScale.y, 1.0f});
}

const Mat4& CRenderObject::RetWorldMatrix() {
    if (mbTransformDirty) {
        mWorld = mpcParent ? mpcParent->RetWorldMatrix() * RetLocalMatrix() : RetLocalMatrix();
        mbTransformDirty = false;
    }
    return mWorld;
}

Colour CRenderObject::RetWorldColour() const {
    return mpcParent ? mcColour * mpcParent->RetWorldColour() : mcColour;
}

CRenderTree::~CRenderTree() { RemoveAllRenderObjects(); }

bool CRenderTree::AddRenderObject(CRenderObject* object) {
    if (!object) return false;
    if (std::find(mpcRenderObjectsList.begin(), mpcRenderObjectsList.end(), object) != mpcRenderObjectsList.end()) {
        SDL_Log("CRenderTree::AddRenderObject: You've already added this object");
        return false;
    }
    if (object->mpcParent) object->mpcParent->RemoveRenderObject(object);
    mpcRenderObjectsList.push_back(object);
    object->mpcParent = this;
    object->MarkTransformDirty();
    mbNeedsSort = true;
    return true;
}

bool CRenderTree::RemoveRenderObject(CRenderObject* object) {
    auto it = std::find(mpcRenderObjectsList.begin(), mpcRenderObjectsList.end(), object);
    if (it == mpcRenderObjectsList.end()) {
        SDL_Log("CRenderTree::RemoveRenderObject: [INTERNAL] Failed to find render object");
        return false;
    }
    mpcRenderObjectsList.erase(it);
    object->mpcParent = nullptr;
    object->MarkTransformDirty();
    return true;
}

// 0x82200778 IRenderTree::AddRenderObject -> CRenderTree::AddRenderObject
void CRenderTree::AddRenderObject(IRenderObject* object) {
    if (auto* o = dynamic_cast<CRenderObject*>(object)) AddRenderObject(o);
}

// 0x822007c0 IRenderTree::RemoveRenderObject -> CRenderTree::RemoveRenderObject
void CRenderTree::RemoveRenderObject(IRenderObject* object) {
    if (auto* o = dynamic_cast<CRenderObject*>(object)) RemoveRenderObject(o);
}

void CRenderTree::RemoveAllRenderObjects() {
    for (CRenderObject* o : mpcRenderObjectsList) {
        o->mpcParent = nullptr;
        o->MarkTransformDirty();
    }
    mpcRenderObjectsList.clear();
}

void CRenderTree::MarkChildrenDirty() {
    for (CRenderObject* o : mpcRenderObjectsList) o->MarkTransformDirty();
}

void CRenderTree::SortRenderObjects() {
    std::stable_sort(mpcRenderObjectsList.begin(), mpcRenderObjectsList.end(),
                     [](const CRenderObject* a, const CRenderObject* b) { return a->RetDepth() > b->RetDepth(); });
    mbNeedsSort = false;
}

void CRenderTree::Render(CRenderContext& ctx) {
    if (mbNeedsSort) SortRenderObjects();
    // Index loop: a child's Render may add objects to this tree.
    for (size_t i = 0; i < mpcRenderObjectsList.size(); ++i) {
        CRenderObject* o = mpcRenderObjectsList[i];
        if (o->RetVisible()) o->Render(ctx);
    }
}

} // namespace XBJam
