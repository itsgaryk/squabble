#include "engine/Globals.h"

#include "engine/Debug.h"
#include "engine/Timer.h"

namespace {
bool g_initialised = false;                     // 0x8284b696
std::unique_ptr<CEntityManager> g_entityManager; // 0x8284b5f4
} // namespace

CGlobals::Hooks& CGlobals::RetHooks() {
    static Hooks hooks;
    return hooks;
}

bool CGlobals::Init(const XBJam::SSystemDesc& desc) {
    if (g_initialised) return false;
    const double start = XBJam::CTimer::Now();
    XBJam::ISystem::CreateSystem(desc);
    Hooks& hooks = RetHooks();
    if (hooks.registerLuaBindings) hooks.registerLuaBindings();
    g_entityManager = std::make_unique<CEntityManager>();
    if (hooks.createGameObjects) hooks.createGameObjects();
    g_initialised = true;
    XBJam::Debug_SetChannel("Game");
    XBJam::Debug_Printf("CGlobals::Init time");
    XBJam::Debug_Printf("Microseconds: %f", (XBJam::CTimer::Now() - start) * 1e6);
    return true;
}

// 0x821a7ed8
void CGlobals::Update(float dt) {
    if (!g_initialised) return;
    Hooks& hooks = RetHooks();
    if (hooks.updateBeforeEntities) hooks.updateBeforeEntities(dt);
    g_entityManager->Update(dt); // 0x821635d0
    if (hooks.updateAfterEntities) hooks.updateAfterEntities(dt);
}

void CGlobals::Shutdown() {
    if (!g_initialised) return;
    Hooks& hooks = RetHooks();
    if (hooks.destroyGameObjects) hooks.destroyGameObjects();
    g_entityManager->RemoveAll();
    g_entityManager.reset();
    XBJam::ISystem::DestroySystem();
    g_initialised = false;
}

bool CGlobals::RetInitialised() { return g_initialised; }
XBJam::ISystem* CGlobals::RetSystem() { return XBJam::ISystem::Get(); }
CEntityManager* CGlobals::RetEntityManager() { return g_entityManager.get(); }
