// Plugs the XBJam Lua host into the engine core (DECOMP-21): ISystem creates
// its Lua manager through ISystem::Factories().lua, runs "XBJam/init.lua"
// with RunFile and calls Update(dt) every frame.
#pragma once

#include "engine/Managers.h"
#include "script/CLuaManager.h"

#include <functional>
#include <string>

namespace script {

// Reads scripts through XBJam::CFile (the imported asset folder, which mirrors
// game:\media\; lookups ignore case).
class EngineFileSystem final : public IScriptFileSystem {
public:
    std::optional<std::string> ReadFile(std::string_view path) override;
};

// XBJam::ILuaManager backed by XBJam::CLuaManager.
class CEngineLuaManager final : public XBJam::ILuaManager {
public:
    explicit CEngineLuaManager(XBJam::CLuaManager::Services services);

    bool RunFile(const std::string& path) override { return mManager.RunScript(path); }  // 0x82219110
    void Update(float dt) override { mManager.Update(dt); }                             // 0x822193d0

    XBJam::CLuaManager& RetManager() { return mManager; }

private:
    XBJam::CLuaManager mManager;
};

// Installs a factory in XBJam::ISystem::Factories().lua. `services` is called
// when the system is created; a null `files` defaults to EngineFileSystem and
// a null log to the engine debug log.
void InstallLuaManagerFactory(std::function<XBJam::CLuaManager::Services()> services = {});

// The CLuaManager inside the running system's Lua manager, or null when the
// system has no CEngineLuaManager (for example the no-op default).
XBJam::CLuaManager* RetEngineLuaManager();

}  // namespace script
