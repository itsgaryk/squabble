// The Lua host plugged into the engine core: ISystem creates it through the
// factory, runs XBJam/init.lua from the asset folder and updates it per frame.
#include "ScriptTestSupport.h"

#include "engine/File.h"
#include "engine/System.h"
#include "script/EngineLuaManager.h"

#include <filesystem>
#include <fstream>

namespace {

TEST(EngineSystemCreatesTheLuaManagerAndRunsInitLua) {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "squabble_script_engine_test";
    fs::remove_all(root);
    fs::create_directories(root / "xbjam");
    {
        std::ofstream(root / "xbjam" / "init.lua") << "booted = true\n"
                                                      "function Tick() while true do ticks = (ticks or 0) + 1 Script.WaitSeconds(0) end end\n";
    }
    XBJam::CFile::SetAssetRoot(root);

    std::vector<std::string> log;
    script::InstallLuaManagerFactory([&log] {
        XBJam::CLuaManager::Services services;
        services.log = [&log](std::string_view line) { log.emplace_back(line); };
        return services;
    });
    XBJam::ISystem* system = XBJam::ISystem::CreateSystem({});
    CHECK(system != nullptr);
    XBJam::CLuaManager* lua = script::RetEngineLuaManager();
    CHECK(lua != nullptr);
    if (lua) {
        lua_State* L = lua->RetMasterState();
        lua_getglobal(L, "booted");
        CHECK(lua_toboolean(L, -1));
        lua_pop(L, 1);

        lua->StartThread("Tick");
        system->Update();
        system->Update();
        lua_getglobal(L, "ticks");
        CHECK_EQ(lua_tonumber(L, -1), 3.0);  // once at start, then once per frame
        lua_pop(L, 1);
    }
    XBJam::ISystem::DestroySystem();
    XBJam::ISystem::Factories().lua = nullptr;
    fs::remove_all(root);
}

}  // namespace
