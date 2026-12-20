#pragma once
// CEntityManager (..\Source\CEntityManager.cpp): owns and updates every
// CEntity and CEntity3D. One instance, created by CGlobals::Init
// (global 0x8284b5f4, accessor 0x821a22b8).
//
// Layout (0x4c bytes, vtable 0x82008dbc):
//   +0x04 vector<CEntity*>   mcEntities
//   +0x14 vector<CEntity3D*> mcEntities3D
//   +0x24 vector<CEntity*>   mcNewEntities
//   +0x34 vector<CEntity3D*> mcNewEntities3D
//   +0x44 bool               mbPaused   (stops Update; set when a network game
//                                        is torn down, 0x82162910)
//   +0x45 bool               mbFlag45   (set from Lua, 0x821629f0; meaning unknown)
//   +0x48 DWORD              miThreadID (creating thread; Add/Remove assert on it)
//
// Entities added during a frame wait in the "new" lists and join the live
// lists at the start of the next Update, so an entity never updates in the
// frame it was created. An entity whose Update returns false is deleted.
#include <thread>
#include <vector>

#include "engine/Entity.h"

class CEntityManager {
public:
    CEntityManager();          // 0x82162a30
    virtual ~CEntityManager(); // 0x82162ab0 (does not delete the entities)

    void AddEntity(CEntity* pcEntity);   // 0x82163320
    void AddEntity(CEntity3D* pcEntity); // 0x82163478
    // Removes a live entity; deletes it when bDelete is set.
    void RemoveEntity(CEntity* pcEntity, bool bDelete);   // 0x82162c40
    void RemoveEntity(CEntity3D* pcEntity, bool bDelete); // 0x82162d20

    void RemoveAllNew2D();         // 0x82162e00
    void RemoveAllNew3D();         // 0x82162ed8
    void RemoveAll2D();            // 0x82162fb0
    void RemoveAll3D();            // 0x82163050
    void RemoveAllScriptCreated(); // 0x821630f0
    void RemoveAll();              // 0x82163268

    // 0x821635d0
    void Update(float dt);
    // 0x82162b60: calls HandleMessage on every live 2D entity, then every
    // live 3D entity. Original name unknown.
    void BroadcastMessage(void* pMessage);

    void SetPaused(bool b) { mbPaused = b; } // 0x82162910
    bool RetPaused() const { return mbPaused; }
    void SetFlag45(bool b) { mbFlag45 = b; }
    bool RetFlag45() const { return mbFlag45; } // 0x82162918

    const std::vector<CEntity*>& RetEntities() const { return mcEntities; }
    const std::vector<CEntity3D*>& RetEntities3D() const { return mcEntities3D; }
    const std::vector<CEntity*>& RetNewEntities() const { return mcNewEntities; }
    const std::vector<CEntity3D*>& RetNewEntities3D() const { return mcNewEntities3D; }

private:
    bool CheckThread(const char* function, const char* message) const;

    std::vector<CEntity*> mcEntities;
    std::vector<CEntity3D*> mcEntities3D;
    std::vector<CEntity*> mcNewEntities;
    std::vector<CEntity3D*> mcNewEntities3D;
    bool mbPaused = false;
    bool mbFlag45 = false;
    std::thread::id miThreadID;
};
