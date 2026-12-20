// Tests against the real game scripts. They read the scripts from the user's
// imported assets ($SQUABBLE_ASSETS) or the extracted package
// ($QUARREL_PACKAGE) and skip when neither is set: no game data is in this
// repository.
#include "Test.h"

#include "script/CLuaManager.h"
#include "script/EngineBindings.h"
#include "script/hosts/LoggingHosts.h"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>

namespace {

namespace fs = std::filesystem;

// The folder that holds XBJam/init.lua and Scripts/ (the package "media" folder).
std::optional<fs::path> FindMediaFolder() {
    for (const char* variable : {"SQUABBLE_ASSETS", "QUARREL_PACKAGE"}) {
        const char* value = std::getenv(variable);
        if (!value || !*value) continue;
        const fs::path root(value);
        for (const fs::path& candidate : {root, root / "media", root / "package" / "media"}) {
            std::error_code ec;
            if (fs::exists(candidate / "XBJam" / "init.lua", ec)) return candidate;
        }
    }
    return std::nullopt;
}

std::string ReadAll(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream data;
    data << in.rdbuf();
    return data.str();
}

// Calls the shipped scripts make that the retail executable never bound
// either (dead code: gametest.lua is never loaded, and the ceremonies that
// call these are never started).
const std::set<std::string> kUnboundInRetail = {
    "Console.Bind", "Game.TestFunction", "Quarrel.RetAnagramSolverNames", "Quarrel.RetCeremonyName",
    "Quarrel.RetWinnerName"};

TEST_CASE("every Table.Function the game scripts call is bound") {
    auto media = FindMediaFolder();
    if (!media) {
        script_test::Skip("set SQUABBLE_ASSETS or QUARREL_PACKAGE to run");
        return;
    }
    XBJam::CLuaManager::Services services;
    XBJam::CLuaManager manager(services);
    script::LoggingHosts stubs(nullptr);
    script::RegisterEngineBindings(manager, stubs.Hosts());
    lua_State* L = manager.RetMasterState();

    const std::regex call(R"(([A-Za-z_]\w*)\s*\.\s*([A-Za-z_]\w*)\s*\()");
    const std::regex comment(R"(--[^\n]*)");
    int checked = 0;
    for (const char* folder : {"Scripts", "XBJam"}) {
        for (const auto& entry : fs::directory_iterator(*media / folder)) {
            if (entry.path().extension() != ".lua") continue;
            const std::string source = std::regex_replace(ReadAll(entry.path()), comment, "");
            for (std::sregex_iterator it(source.begin(), source.end(), call), end; it != end; ++it) {
                const std::string table = (*it)[1], function = (*it)[2];
                if (table == "string" || table == "table" || table == "math" || table == "coroutine") continue;
                lua_getglobal(L, table.c_str());
                const bool isTable = lua_istable(L, -1);
                bool bound = false;
                if (isTable) {
                    lua_getfield(L, -1, function.c_str());
                    bound = lua_isfunction(L, -1);
                    lua_pop(L, 1);
                }
                lua_pop(L, 1);
                const std::string name = table + "." + function;
                if (!isTable && !kUnboundInRetail.count(name)) continue;  // a Lua table of the scripts
                ++checked;
                if (!bound && !kUnboundInRetail.count(name)) {
                    script_test::Fail(__FILE__, __LINE__, entry.path().filename().string() + " calls unbound " + name);
                }
            }
        }
    }
    CHECK(checked > 100);
}

TEST_CASE("the start-up scripts load and the ceremonies run against the stubs") {
    auto media = FindMediaFolder();
    if (!media) {
        script_test::Skip("set SQUABBLE_ASSETS or QUARREL_PACKAGE to run");
        return;
    }
    script::FolderFileSystem files(*media);
    std::vector<std::string> log;
    XBJam::CLuaManager::Services services;
    services.files = &files;
    services.log = [&log](std::string_view line) { log.emplace_back(line); };
    XBJam::CLuaManager manager(services);
    script::LoggingHosts stubs(nullptr);
    script::RegisterEngineBindings(manager, stubs.Hosts());

    // Order of the original: init.lua when the Lua manager is created
    // (0x82207148), gameinit.lua in CGlobals::Init (0x821a8f3c), then the
    // ceremonies and the tutorial (0x821a5ccc).
    for (const char* script : {"XBJam/init.lua", "Scripts/gameinit.lua", "Scripts/ceremonies.lua", "Scripts/Tutorial.lua"}) {
        const size_t before = log.size();
        manager.RunScript(script);
        for (size_t i = before; i < log.size(); ++i) {
            if (log[i].find("Failed") != std::string::npos || log[i].find(".lua:") != std::string::npos)
                script_test::Fail(__FILE__, __LINE__, std::string(script) + ": " + log[i]);
        }
    }

    lua_State* L = manager.RetMasterState();
    for (const char* function : {"ReadOnly", "ArtificialPlayers_SetData", "Scene_Assemble", "Ceremony_StartGame"}) {
        lua_getglobal(L, function);
        if (!lua_isfunction(L, -1)) script_test::Fail(__FILE__, __LINE__, std::string(function) + " was not defined");
        lua_pop(L, 1);
    }

    // A ceremony thread runs to completion against the logging stubs.
    const size_t before = log.size();
    manager.StartThread("Ceremony_StartGame");
    for (int frame = 0; frame < 60 * 30 && manager.RetNumThreads() > 0; ++frame) manager.Update(1.0f / 60.0f);
    CHECK_EQ(manager.RetNumThreads(), size_t{0});
    for (size_t i = before; i < log.size(); ++i) {
        if (log[i].find(".lua:") != std::string::npos) script_test::Fail(__FILE__, __LINE__, log[i]);
    }
}

}  // namespace
