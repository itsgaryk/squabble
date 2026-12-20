#include "engine/EntityManager.h"

#include <algorithm>

#include "engine/Debug.h"

namespace {
constexpr const char* kFile = "CEntityManager.cpp";

template <typename T>
void DeleteAll(std::vector<T*>& list) {
    while (!list.empty()) {
        T* entity = list.front();
        list.erase(list.begin());
        delete entity;
    }
}

template <typename T>
void UpdateList(std::vector<T*>& list, float dt) {
    for (size_t i = 0; i < list.size();) {
        T* entity = list[i];
        if (entity->Update(dt)) {
            ++i;
        } else {
            delete entity;
            list.erase(list.begin() + static_cast<std::ptrdiff_t>(i));
        }
    }
}
} // namespace

// 0x82162a30
CEntityManager::CEntityManager() : miThreadID(std::this_thread::get_id()) {}

// 0x82162ab0: frees the lists only; RemoveAll deletes entities.
CEntityManager::~CEntityManager() = default;

bool CEntityManager::CheckThread(const char* function, const char* message) const {
    if (miThreadID == std::this_thread::get_id()) return true;
    XBJam::Assert("miThreadID == GetCurrentThreadId()", kFile, 0, function, message);
    return false;
}

// 0x82163320
void CEntityManager::AddEntity(CEntity* pcEntity) {
    CheckThread("CEntityManager::AddEntity", "We're not in the right thread to add");
    for (CEntity* e : mcNewEntities)
        if (e == pcEntity) XBJam::Assert("mcNewEntities[i] != pcEntity", kFile, 93, "CEntityManager::AddEntity", "");
    for (CEntity* e : mcEntities)
        if (e == pcEntity) XBJam::Assert("mcEntities[i] != pcEntity", kFile, 97, "CEntityManager::AddEntity", "");
    mcNewEntities.push_back(pcEntity);
}

// 0x82163478
void CEntityManager::AddEntity(CEntity3D* pcEntity) {
    CheckThread("CEntityManager::AddEntity", "We're not in the right thread to add");
    for (CEntity3D* e : mcNewEntities3D)
        if (e == pcEntity) XBJam::Assert("mcNewEntities3D[i] != pcEntity", kFile, 146, "CEntityManager::AddEntity", "");
    for (CEntity3D* e : mcEntities3D)
        if (e == pcEntity) XBJam::Assert("mcEntities3D[i] != pcEntity", kFile, 150, "CEntityManager::AddEntity", "");
    mcNewEntities3D.push_back(pcEntity);
}

// 0x82162c40: only the live list is searched.
void CEntityManager::RemoveEntity(CEntity* pcEntity, bool bDelete) {
    CheckThread("CEntityManager::RemoveEntity", "We're not in the right thread to remove");
    auto it = std::find(mcEntities.begin(), mcEntities.end(), pcEntity);
    if (it == mcEntities.end()) return;
    if (bDelete) delete pcEntity;
    mcEntities.erase(it);
}

// 0x82162d20
void CEntityManager::RemoveEntity(CEntity3D* pcEntity, bool bDelete) {
    CheckThread("CEntityManager::RemoveEntity", "We're not in the right thread to remove");
    auto it = std::find(mcEntities3D.begin(), mcEntities3D.end(), pcEntity);
    if (it == mcEntities3D.end()) return;
    if (bDelete) delete pcEntity;
    mcEntities3D.erase(it);
}

// 0x82162e00
void CEntityManager::RemoveAllNew2D() {
    XBJam::Debug_SetChannel("CEntityManager");
    XBJam::Debug_Printf("RemoveAllNew2D");
    CheckThread("CEntityManager::RemoveAllNew2D", "We're not in the right thread to RemoveAllNew2D");
    DeleteAll(mcNewEntities);
}

// 0x82162ed8
void CEntityManager::RemoveAllNew3D() {
    XBJam::Debug_SetChannel("CEntityManager");
    XBJam::Debug_Printf("RemoveAllNew3D");
    CheckThread("CEntityManager::RemoveAllNew3D", "We're not in the right thread to RemoveAllNew3D");
    DeleteAll(mcNewEntities3D);
}

// 0x82162fb0
void CEntityManager::RemoveAll2D() {
    RemoveAllNew2D();
    XBJam::Debug_SetChannel("CEntityManager");
    XBJam::Debug_Printf("RemoveAll2D");
    DeleteAll(mcEntities);
}

// 0x82163050
void CEntityManager::RemoveAll3D() {
    RemoveAllNew3D();
    XBJam::Debug_SetChannel("CEntityManager");
    XBJam::Debug_Printf("RemoveAll3D");
    DeleteAll(mcEntities3D);
}

// 0x821630f0: deletes the 2D entities created from Lua, new ones first.
void CEntityManager::RemoveAllScriptCreated() {
    XBJam::Debug_SetChannel("CEntityManager");
    XBJam::Debug_Printf("RemoveAllScriptCreated");
    CheckThread("CEntityManager::RemoveAllScriptCreated",
                "We're not in the right thread to RemoveAllScriptCreated");
    for (std::vector<CEntity*>* list : {&mcNewEntities, &mcEntities}) {
        for (size_t i = 0; i < list->size();) {
            CEntity* e = (*list)[i];
            e->CheckExists();
            if (e->RetScriptCreated()) {
                delete e;
                list->erase(list->begin() + static_cast<std::ptrdiff_t>(i));
            } else {
                ++i;
            }
        }
    }
}

// 0x82163268
void CEntityManager::RemoveAll() {
    XBJam::Debug_SetChannel("CEntityManager");
    XBJam::Debug_Printf("RemoveAll");
    RemoveAll2D();
    RemoveAll3D();
    XBJam::Debug_SetChannel("CEntityManager");
    XBJam::Debug_Printf("RemoveAll Done");
}

// 0x821635d0
void CEntityManager::Update(float dt) {
    if (mbPaused) return;
    // New entities join the live lists (2D, then 3D) ...
    for (CEntity* e : mcNewEntities) mcEntities.push_back(e);
    mcNewEntities.clear();
    for (CEntity3D* e : mcNewEntities3D) mcEntities3D.push_back(e);
    mcNewEntities3D.clear();
    // ... then every live entity updates; false means delete.
    UpdateList(mcEntities, dt);
    UpdateList(mcEntities3D, dt);
}

// 0x82162b60
void CEntityManager::BroadcastMessage(void* pMessage) {
    for (CEntity* e : mcEntities) e->HandleMessage(pMessage);
    for (CEntity3D* e : mcEntities3D) e->HandleMessage(pMessage);
}
