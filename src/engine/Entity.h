#pragma once
// CEntity (..\Source\CEntity.cpp) and CEntity3D (..\Source\CEntity3D.cpp):
// the base classes of everything the CEntityManager updates.
//
// The two are separate hierarchies (CEntity3D does not derive from CEntity)
// with the same shape: a render object, a type id, and mpcSelf, a pointer to
// the object itself that CheckExists compares against `this` to catch use of
// deleted entities ("mpcSelf == this").
//
// CEntity layout (vtable 0x82009618):
//   +0x00 vtable  {0 scalar deleting dtor, 1 Update, 2 HandleMessage}
//   +0x04 IRenderObject* mpcRenderObject
//   +0x08 IRenderTree*   mpcRenderTree
//   +0x10 int            miType
//   +0x14 bool           mbKill
//   +0x15 bool           mbScriptCreated   (set for entities made from Lua)
//   +0x18 CVector2       mvPosition
//   +0x20 CVector2       mvVelocity        (zeroed by the constructor)
//   +0x28 CEntity*       mpcSelf
//
// CEntity3D layout (vtable 0x820090e8):
//   +0x00 vtable  {0 dtor, 1 Update, 2 HandleMessage, 3 AddToRenderTree}
//   +0x04 IRenderObject3D* mpcRenderObject
//   +0x08 CVector3         mvPosition
//   +0x14 float[4]         mvRotation       (zeroed by the constructor)
//   +0x24 int              miType
//   +0x28 CEntity3D*       mpcSelf
#include "engine/RenderObject.h"

class CEntity {
public:
    // 0x8216b248. Joins the default 2D render tree (CEntity::DefaultRenderTree)
    // and, when bApplyPosition is set, moves the render object to vPosition.
    CEntity(int iType, const XBJam::CVector2& vPosition, XBJam::IRenderObject* pcRenderObject,
            bool bApplyPosition);
    // 0x8216ae20
    virtual ~CEntity();

    // vtable[1], base 0x8216b1f0. Returning false makes the entity manager
    // delete the entity.
    virtual bool Update(float dt);
    // vtable[2], base is a no-op (the body is CheckExists, 0x8216b1b8).
    // CEntityManager::BroadcastMessage (0x82162b60) sends it to every live
    // entity. Original name unknown.
    virtual void HandleMessage(void* pMessage);

    void CheckExists() const;                          // 0x8216b1b8
    void Kill();                                       // 0x8216b030
    bool RetKill() const { return mbKill; }
    void SetPosition(const XBJam::CVector2& vPos);     // 0x8216aeb0
    void SetScale(float fX, float fY);                 // 0x8216afa8
    void SetRenderTree(XBJam::IRenderTree* pcTree);    // 0x8216b0b0
    void RemoveFromRenderTree();                       // 0x8216b140

    int RetType() const { return miType; }
    bool RetScriptCreated() const { return mbScriptCreated; }
    void SetScriptCreated(bool b) { mbScriptCreated = b; }
    XBJam::IRenderObject* RetRenderObject() const { return mpcRenderObject; }
    XBJam::IRenderTree* RetRenderTree() const { return mpcRenderTree; }
    const XBJam::CVector2& RetPosition() const { return mvPosition; }

    // The tree the constructor joins (0x821f35d8, the game's 2D tree).
    static void SetDefaultRenderTree(XBJam::IRenderTree* pcTree);
    static XBJam::IRenderTree* DefaultRenderTree();

protected:
    XBJam::IRenderObject* mpcRenderObject = nullptr;
    XBJam::IRenderTree* mpcRenderTree = nullptr;
    int miType = 0;
    bool mbKill = false;
    bool mbScriptCreated = false;
    XBJam::CVector2 mvPosition;
    XBJam::CVector2 mvVelocity;

private:
    const CEntity* mpcSelf;
};

class CEntity3D {
public:
    // 0x82163d50
    CEntity3D(int iType, const XBJam::CVector3& vPosition, XBJam::IRenderObject3D* pcRenderObject,
              bool bAddToRenderTree, bool bApplyPosition);
    // 0x82163e00
    virtual ~CEntity3D();

    virtual bool Update(float dt);              // vtable[1], base 0x82163ec8
    virtual void HandleMessage(void* pMessage); // vtable[2], base no-op (0x82163e90)
    virtual void AddToRenderTree(bool bFlag);   // vtable[3], 0x82163fc0

    void CheckExists() const; // 0x82163e90
    void SetPosition(const XBJam::CVector3& vPos);

    int RetType() const { return miType; }
    XBJam::IRenderObject3D* RetRenderObject() const { return mpcRenderObject; }
    const XBJam::CVector3& RetPosition() const { return mvPosition; }

    // The tree used by AddToRenderTree (0x821f35e8, the game's 3D tree).
    static void SetDefaultRenderTree(XBJam::IRenderTree3D* pcTree);
    static XBJam::IRenderTree3D* DefaultRenderTree();

protected:
    XBJam::IRenderObject3D* mpcRenderObject = nullptr;
    XBJam::CVector3 mvPosition;
    float mvRotation[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    int miType = 0;

private:
    const CEntity3D* mpcSelf;
};
