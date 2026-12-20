#include "render/RenderObject.h"

#include <SDL3/SDL_log.h>

#include <algorithm>

namespace XBJam {

IRenderObject::IRenderObject() = default;

IRenderObject::~IRenderObject() {
    if (mpcParent) mpcParent->RemoveRenderObject(this);
}

void IRenderObject::SetDepth(int depth) {
    if (depth == miDepth) return;
    miDepth = depth;
    if (mpcParent) mpcParent->ChildDepthChanged();
}

void IRenderObject::SetPosition(Vec2 p) { mvPosition = p; MarkTransformDirty(); }
void IRenderObject::SetScale(Vec2 s) { mvScale = s; MarkTransformDirty(); }
void IRenderObject::SetAnchor(Vec2 a) { mvAnchor = a; MarkTransformDirty(); }
void IRenderObject::SetRotation(float r) { mfRotation = r; MarkTransformDirty(); }

void IRenderObject::MarkTransformDirty() {
    mbTransformDirty = true;
    if (auto* tree = dynamic_cast<CRenderTree*>(this)) tree->MarkChildrenDirty();
}

Mat4 IRenderObject::RetLocalMatrix() const {
    // Column-vector form of Scale * Tanchor * RotZ(-rot) * T(x,-y) (D3DX row order).
    return Mat4::Translation({mvPosition.x, -mvPosition.y, 0.0f}) * Mat4::RotationZ(-mfRotation) *
           Mat4::Translation({-mvAnchor.x * mvScale.x, mvAnchor.y * mvScale.y, 0.0f}) *
           Mat4::Scale({mvScale.x, mvScale.y, 1.0f});
}

const Mat4& IRenderObject::RetWorldMatrix() {
    if (mbTransformDirty) {
        mWorld = mpcParent ? mpcParent->RetWorldMatrix() * RetLocalMatrix() : RetLocalMatrix();
        mbTransformDirty = false;
    }
    return mWorld;
}

Colour IRenderObject::RetWorldColour() const {
    return mpcParent ? mcColour * mpcParent->RetWorldColour() : mcColour;
}

CRenderTree::~CRenderTree() { RemoveAllRenderObjects(); }

bool CRenderTree::AddRenderObject(IRenderObject* object) {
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

bool CRenderTree::RemoveRenderObject(IRenderObject* object) {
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

void CRenderTree::RemoveAllRenderObjects() {
    for (IRenderObject* o : mpcRenderObjectsList) {
        o->mpcParent = nullptr;
        o->MarkTransformDirty();
    }
    mpcRenderObjectsList.clear();
}

void CRenderTree::MarkChildrenDirty() {
    for (IRenderObject* o : mpcRenderObjectsList) o->MarkTransformDirty();
}

void CRenderTree::SortRenderObjects() {
    std::stable_sort(mpcRenderObjectsList.begin(), mpcRenderObjectsList.end(),
                     [](const IRenderObject* a, const IRenderObject* b) { return a->RetDepth() > b->RetDepth(); });
    mbNeedsSort = false;
}

void CRenderTree::Render(CRenderContext& ctx) {
    if (mbNeedsSort) SortRenderObjects();
    // Index loop: a child's Render may add objects to this tree.
    for (size_t i = 0; i < mpcRenderObjectsList.size(); ++i) {
        IRenderObject* o = mpcRenderObjectsList[i];
        if (o->RetVisible()) o->Render(ctx);
    }
}

} // namespace XBJam
