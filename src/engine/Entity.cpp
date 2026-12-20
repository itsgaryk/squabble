#include "engine/Entity.h"

#include "engine/Debug.h"

namespace {
XBJam::IRenderTree* g_defaultTree2D = nullptr;
XBJam::IRenderTree3D* g_defaultTree3D = nullptr;
} // namespace

// ---------------------------------------------------------------- CEntity

void CEntity::SetDefaultRenderTree(XBJam::IRenderTree* pcTree) { g_defaultTree2D = pcTree; }
XBJam::IRenderTree* CEntity::DefaultRenderTree() { return g_defaultTree2D; }

// 0x8216b248
CEntity::CEntity(int iType, const XBJam::CVector2& vPosition, XBJam::IRenderObject* pcRenderObject,
                 bool bApplyPosition)
    : mpcRenderObject(pcRenderObject), miType(iType), mvPosition(vPosition), mpcSelf(this) {
    if (bApplyPosition && mpcRenderObject) mpcRenderObject->SetPosition(vPosition);
    SetRenderTree(DefaultRenderTree());
}

// 0x8216ae20
CEntity::~CEntity() {
    CheckExists();
    mpcSelf = nullptr;
}

// 0x8216b1b8
void CEntity::CheckExists() const {
    if (mpcSelf != this)
        XBJam::Assert("mpcSelf == this", "CEntity.cpp", 206, "CEntity::CheckExists", "");
}

// 0x8216b1f0
bool CEntity::Update(float) {
    CheckExists();
    return true;
}

void CEntity::HandleMessage(void*) { CheckExists(); }

// 0x8216b030
void CEntity::Kill() {
    CheckExists();
    mbKill = true;
}

// 0x8216aeb0
void CEntity::SetPosition(const XBJam::CVector2& vPos) {
    CheckExists();
    mvPosition = vPos; // Squabble keeps the position the render object was given
    if (mpcRenderObject) mpcRenderObject->SetPosition(vPos);
}

// 0x8216afa8
void CEntity::SetScale(float fX, float fY) {
    CheckExists();
    if (mpcRenderObject) mpcRenderObject->SetScale(fX, fY);
}

// 0x8216b0b0
void CEntity::SetRenderTree(XBJam::IRenderTree* pcTree) {
    CheckExists();
    if (mpcRenderTree && mpcRenderObject) mpcRenderTree->RemoveRenderObject(mpcRenderObject);
    mpcRenderTree = pcTree;
    if (mpcRenderTree && mpcRenderObject) mpcRenderTree->AddRenderObject(mpcRenderObject);
}

// 0x8216b140
void CEntity::RemoveFromRenderTree() {
    CheckExists();
    if (mpcRenderTree) {
        if (mpcRenderObject) mpcRenderTree->RemoveRenderObject(mpcRenderObject);
        mpcRenderTree = nullptr;
    }
}

// -------------------------------------------------------------- CEntity3D

void CEntity3D::SetDefaultRenderTree(XBJam::IRenderTree3D* pcTree) { g_defaultTree3D = pcTree; }
XBJam::IRenderTree3D* CEntity3D::DefaultRenderTree() { return g_defaultTree3D; }

// 0x82163d50
CEntity3D::CEntity3D(int iType, const XBJam::CVector3& vPosition,
                     XBJam::IRenderObject3D* pcRenderObject, bool bAddToRenderTree,
                     bool bApplyPosition)
    : mpcRenderObject(pcRenderObject), mvPosition(vPosition), miType(iType), mpcSelf(this) {
    if (bApplyPosition && mpcRenderObject) mpcRenderObject->SetPosition(vPosition);
    if (bAddToRenderTree && mpcRenderObject && DefaultRenderTree())
        DefaultRenderTree()->AddRenderObject(mpcRenderObject, true);
}

// 0x82163e00
CEntity3D::~CEntity3D() {
    CheckExists();
    mpcSelf = nullptr;
}

// 0x82163e90
void CEntity3D::CheckExists() const {
    if (mpcSelf != this)
        XBJam::Assert("mpcSelf == this", "CEntity3D.cpp", 178, "CEntity3D::CheckExists", "");
}

// 0x82163ec8
bool CEntity3D::Update(float) {
    CheckExists();
    return true;
}

void CEntity3D::HandleMessage(void*) { CheckExists(); }

// 0x82163fc0
void CEntity3D::AddToRenderTree(bool bFlag) {
    CheckExists();
    if (mpcRenderObject && DefaultRenderTree()) DefaultRenderTree()->AddRenderObject(mpcRenderObject, bFlag);
}

void CEntity3D::SetPosition(const XBJam::CVector3& vPos) {
    CheckExists();
    mvPosition = vPos;
    if (mpcRenderObject) mpcRenderObject->SetPosition(vPos);
}
