#pragma once
// The slice of the XBJam render interfaces that the engine core calls.
//
// CEntity and CEntity3D drive a render object (XBJam::IRenderObject /
// XBJam::IRenderObject3D) that sits in a render tree (XBJam::CRenderTree /
// XBJam::CRenderTree3D). The draw lane (DECOMP-22) implements these; the
// engine only needs the calls below, so they are declared here with no-op
// defaults and the engine never depends on the render module.
namespace XBJam {

struct CVector2 {
    float x = 0.0f;
    float y = 0.0f;
};

struct CVector3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

class IRenderObject {
public:
    virtual ~IRenderObject() = default;
    virtual void SetPosition(const CVector2&) {} // 0x82200380
    virtual void SetScale(float, float) {}       // 0x82200420
};

class IRenderTree {
public:
    virtual ~IRenderTree() = default;
    virtual void AddRenderObject(IRenderObject*) {}    // 0x82200778 -> XBJam::CRenderTree::AddRenderObject
    virtual void RemoveRenderObject(IRenderObject*) {} // 0x822007c0 -> XBJam::CRenderTree::RemoveRenderObject
};

class IRenderObject3D {
public:
    virtual ~IRenderObject3D() = default;
    virtual void SetPosition(const CVector3&) {} // 0x82203360
};

class IRenderTree3D {
public:
    virtual ~IRenderTree3D() = default;
    // 0x82203b00 -> XBJam::CRenderTree3D::AddRenderObject
    virtual void AddRenderObject(IRenderObject3D*, bool) {}
    virtual void RemoveRenderObject(IRenderObject3D*) {}
};

} // namespace XBJam
