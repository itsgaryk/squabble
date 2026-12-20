#pragma once
// 2D scene graph: XBJam::IRenderObject and XBJam::CRenderTree
// (..\Source\Render\IRenderObject.cpp, CRenderTree.cpp).
//
// Original layout of the shared node base (constructor 0x82219800, 0x15c+ bytes):
//   +0x04 u8  visible            +0x08 s32 depth (sort key)
//   +0x0c CRenderTree* parent    +0x14 f32 x, +0x18 f32 y
//   +0x1c f32 scaleX, +0x20 scaleY
//   +0x28 f32 anchorX, +0x2c anchorY (fractions of the scaled size)
//   +0x30 f32 rotation           +0x48 float4 diffuse colour (COLOUR_DIFFUSE)
//   +0x9c parent world matrix    +0xdc world matrix
//   +0x11c u8 transform dirty
// CRenderTree (ctor 0x82207840) adds +0x120 std::vector<{object, node}> children
// and +0x130 u8 "needs sort".
//
// Transform (0x82207608), in D3DX row-vector order:
//   World = Scale(sx, sy) * Translate(-ax*sx, ay*sy) * RotZ(-rot) * Translate(x, -y) * ParentWorld
// The 2D layer is y-up internally (screen y is negated), with a unit quad
// spanning (0,0)-(1,-1); Projection2D() maps that to the 1280x720 screen.
//
// Children are drawn in descending depth order (0x822072f8: a.depth > b.depth),
// so a larger depth is further back. Equal depths keep insertion order here
// (the original used an unstable quicksort).
#include <cstdint>
#include <vector>

#include "render/RenderMath.h"

namespace XBJam {

class CRenderTree;
class CRenderContext;

class IRenderObject {
public:
    IRenderObject();
    virtual ~IRenderObject();
    IRenderObject(const IRenderObject&) = delete;
    IRenderObject& operator=(const IRenderObject&) = delete;

    // Draws the object (and children, for trees). Only called when visible.
    virtual void Render(CRenderContext& ctx) = 0;

    void SetVisible(bool visible) { mbVisible = visible; }
    bool RetVisible() const { return mbVisible; }

    // CLuaObject::SetDepth: larger = further back.
    void SetDepth(int depth);
    int RetDepth() const { return miDepth; }

    void SetPosition(Vec2 p);
    Vec2 RetPosition() const { return mvPosition; }
    void SetScale(Vec2 s);
    Vec2 RetScale() const { return mvScale; }
    // Pivot as a fraction of the object's size: (0,0) top-left, (0.5,0.5) centre.
    void SetAnchor(Vec2 a);
    Vec2 RetAnchor() const { return mvAnchor; }
    // Radians, clockwise on screen.
    void SetRotation(float radians);
    float RetRotation() const { return mfRotation; }

    void SetColour(Colour c) { mcColour = c; }
    Colour RetColour() const { return mcColour; }
    void SetOpacity(float a) { mcColour.w = a; }
    float RetOpacity() const { return mcColour.w; }

    CRenderTree* RetParent() const { return mpcParent; }

    // Local transform built from position/scale/anchor/rotation.
    Mat4 RetLocalMatrix() const;
    // World transform (local * parents). Updated lazily.
    const Mat4& RetWorldMatrix();
    // Opacity/colour multiplied down the tree.
    Colour RetWorldColour() const;

protected:
    friend class CRenderTree;
    void MarkTransformDirty();

    bool mbVisible = true;
    int miDepth = 0;
    CRenderTree* mpcParent = nullptr;
    Vec2 mvPosition{0, 0};
    Vec2 mvScale{1, 1};
    Vec2 mvAnchor{0, 0};
    float mfRotation = 0.0f;
    Colour mcColour{1, 1, 1, 1};
    Mat4 mWorld;
    bool mbTransformDirty = true;
};

class CRenderTree : public IRenderObject {
public:
    CRenderTree() = default;
    ~CRenderTree() override;

    // 0x82207da0. Asserts (logs) if the object was already added.
    bool AddRenderObject(IRenderObject* object);
    // 0x82207900
    bool RemoveRenderObject(IRenderObject* object);
    // 0x82207a20
    void RemoveAllRenderObjects();

    // 0x822080a0: sorts if needed, then renders visible children back to front.
    void Render(CRenderContext& ctx) override;

    // 0x82208050
    void SortRenderObjects();
    const std::vector<IRenderObject*>& RetRenderObjects() const { return mpcRenderObjectsList; }
    size_t RetNumRenderObjects() const { return mpcRenderObjectsList.size(); }

private:
    friend class IRenderObject;
    void ChildDepthChanged() { mbNeedsSort = true; }
    void MarkChildrenDirty();

    std::vector<IRenderObject*> mpcRenderObjectsList;
    bool mbNeedsSort = false;
};

} // namespace XBJam
