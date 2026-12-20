#include "script/EngineLuaManager.h"

#include "engine/Debug.h"
#include "engine/File.h"
#include "engine/System.h"

#include <memory>

namespace script {

std::optional<std::string> EngineFileSystem::ReadFile(std::string_view path) {
    bool ok = false;
    const std::vector<std::uint8_t> data = XBJam::CFile::ReadAll(path, &ok);
    if (!ok) return std::nullopt;
    return std::string(data.begin(), data.end());
}

CEngineLuaManager::CEngineLuaManager(XBJam::CLuaManager::Services services) : mManager(std::move(services)) {}

void InstallLuaManagerFactory(std::function<XBJam::CLuaManager::Services()> services) {
    XBJam::ISystem::Factories().lua = [services](const XBJam::SSystemDesc&) -> std::unique_ptr<XBJam::ILuaManager> {
        static EngineFileSystem engineFiles;
        XBJam::CLuaManager::Services s = services ? services() : XBJam::CLuaManager::Services{};
        if (!s.files) s.files = &engineFiles;
        if (!s.log) {
            s.log = [](std::string_view line) {
                XBJam::Debug_SetChannel("Lua");
                XBJam::Debug_Printf("%.*s", static_cast<int>(line.size()), line.data());
            };
        }
        return std::make_unique<CEngineLuaManager>(std::move(s));
    };
}

XBJam::CLuaManager* RetEngineLuaManager() {
    XBJam::ISystem* system = XBJam::ISystem::Get();
    if (!system) return nullptr;
    auto* lua = dynamic_cast<CEngineLuaManager*>(&system->RetLuaManager());
    return lua ? &lua->RetManager() : nullptr;
}

}  // namespace script
