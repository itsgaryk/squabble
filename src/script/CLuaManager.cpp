#include "script/CLuaManager.h"

#include "script/SystemBindings.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace XBJam {
namespace {

// Used when the engine gives no renderer (tools, tests, headless runs).
class NullRenderer final : public script::IScriptRenderer {
public:
    int CreateBitmapFont(std::string_view, float) override { return mNextId++; }
    NodeId CreateSprite(std::string_view) override { return mNextId++; }
    NodeId CreateText(int, std::string_view) override { return mNextId++; }
    void DestroyNode(NodeId) override {}
    void SetSpriteTexture(NodeId, std::string_view, int) override {}
    void SetText(NodeId, std::string_view) override {}
    void SetPosition(NodeId, float, float) override {}
    void SetScale(NodeId, float, float) override {}
    void SetRotation(NodeId, float) override {}
    void SetColour(NodeId, float, float, float, float) override {}
    void SetAnchor(NodeId, int) override {}
    void SetDepth(NodeId, int) override {}

private:
    int mNextId = 0;
};

bool EqualsNoCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

NullRenderer& SharedNullRenderer() {
    static NullRenderer renderer;
    return renderer;
}

}  // namespace

// 0x82218b50: lua_Alloc that keeps the RetMemUsed counter.
void* CLuaManager::Allocate(void* userData, void* block, size_t oldSize, size_t newSize) {
    auto* manager = static_cast<CLuaManager*>(userData);
    if (newSize == 0) {
        manager->mMemUsed -= oldSize;
        std::free(block);
        return nullptr;
    }
    void* result = std::realloc(block, newSize);
    if (result) manager->mMemUsed += newSize - oldSize;
    return result;
}

// 0x82219540 CLuaManager::CLuaManager
CLuaManager::CLuaManager(Services services)
    : mFiles(services.files),
      mRenderer(services.renderer ? services.renderer : &SharedNullRenderer()),
      mAudio(services.audio),
      mLog(std::move(services.log)) {
    mMasterState = lua_newstate(&CLuaManager::Allocate, this);
    if (!mMasterState) {
        Log("[INTERNAL] Failed to create master Lua state");
        std::abort();
    }
    Log("Created Lua interpreter (" LUA_RELEASE ")");

    // The original opens exactly these four libraries (0x8222d7d0, 0x8222be80,
    // 0x8222b510, 0x8222aa08): no io, os, package or debug.
    const lua_CFunction libraries[] = {luaopen_base, luaopen_math, luaopen_table, luaopen_string};
    for (lua_CFunction open : libraries) {
        lua_pushcfunction(mMasterState, open);
        lua_call(mMasterState, 0, 0);
    }
    RegisterSystemFunctions();
}

CLuaManager::~CLuaManager() {
    KillAllThreads();
    lua_close(mMasterState);
}

CLuaManager* CLuaManager::FromState(lua_State* L) {
    void* userData = nullptr;
    lua_Alloc allocator = lua_getallocf(L, &userData);
    if (allocator != &CLuaManager::Allocate) return nullptr;
    return static_cast<CLuaManager*>(userData);
}

void CLuaManager::RegisterSystemFunctions() {
    // Globals from the luaL_Reg at 0x827e7068 (7 entries) set one by one with
    // lua_setfield(LUA_GLOBALSINDEX), then the Script table (0x827e70a0, 20).
    for (const luaL_Reg* reg = script::SystemGlobals(); reg->name; ++reg) {
        lua_pushcfunction(mMasterState, reg->func);
        lua_setfield(mMasterState, LUA_GLOBALSINDEX, reg->name);
    }
    RegisterTable("Script", script::ScriptTable());
}

// 0x822186e8
void CLuaManager::RegisterTable(const char* tableName, const luaL_Reg* functions, void* upvalue) {
    lua_State* L = mMasterState;
    lua_getfield(L, LUA_GLOBALSINDEX, tableName);
    if (!lua_istable(L, -1)) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_GLOBALSINDEX, tableName);
    }
    for (const luaL_Reg* reg = functions; reg->name; ++reg) {
        if (upvalue) {
            lua_pushlightuserdata(L, upvalue);
            lua_pushcclosure(L, reg->func, 1);
        } else {
            lua_pushcfunction(L, reg->func);
        }
        lua_setfield(L, -2, reg->name);
    }
    lua_pop(L, 1);
}

// 0x82219110 CLuaManager::RunScript
bool CLuaManager::RunScript(std::string_view path) {
    for (const std::string& loaded : mLoadedScripts) {
        if (EqualsNoCase(loaded, path)) return true;
    }
    mLoadedScripts.emplace_back(path);

    std::optional<std::string> source = mFiles ? mFiles->ReadFile(path) : std::nullopt;
    if (!source) {
        Log("Failed to find script file '" + std::string(path) + "'");
        return false;
    }
    const std::string chunkName(path);
    if (luaL_loadbuffer(mMasterState, source->data(), source->size(), chunkName.c_str()) != 0 ||
        lua_pcall(mMasterState, 0, 0, 0) != 0) {
        const char* message = lua_tostring(mMasterState, -1);
        Log(message ? message : "(error object is not a string)");
        lua_pop(mMasterState, 1);
        return false;
    }
    return true;
}

// 0x82219668 CLuaManager::StartThread
int CLuaManager::StartThread(std::string_view function, int userData, std::span<const int> arguments) {
    // The thread runs to its first yield inside the constructor; it is added
    // to the list (and gets its id) afterwards, as on the original.
    auto* thread = new CLuaThread(*this, function, userData, arguments);
    const int id = mNextThreadId++;
    mThreads.push_back(ThreadEntry{thread, id, false});
    return id;
}

bool CLuaManager::RetIsThreadRunning(int threadId) const { return RetThread(threadId) != nullptr; }

CLuaThread* CLuaManager::RetThread(int threadId) const {
    for (const ThreadEntry& entry : mThreads) {
        if (entry.id == threadId) return entry.thread;
    }
    return nullptr;
}

// 0x822193d0 CLuaManager::Update
void CLuaManager::Update(float dt) {
    // std::list iterators stay valid while threads started during the loop are
    // appended; those are updated in the same pass, as on the original.
    for (auto it = mThreads.begin(); it != mThreads.end();) {
        if (it->paused || !it->thread || it->thread->Update(dt)) {
            ++it;
            continue;
        }
        delete it->thread;
        it = mThreads.erase(it);
    }
}

// 0x82218d60
void CLuaManager::SetPaused(bool paused) {
    for (ThreadEntry& entry : mThreads) entry.paused = paused;
}

// 0x82219468
void CLuaManager::KillAllThreads() {
    while (!mThreads.empty()) {
        CLuaThread* thread = mThreads.front().thread;
        mThreads.pop_front();
        delete thread;
    }
}

// 0x822187c0 CLuaManager::GetLuaThread
CLuaThread* CLuaManager::GetLuaThread(lua_State* L) {
    if (L == mMasterState) {
        Log("Can't use main Lua state as a thread");
        return nullptr;
    }
    lua_pushlightuserdata(L, L);
    lua_gettable(L, LUA_REGISTRYINDEX);
    auto* thread = static_cast<CLuaThread*>(lua_touserdata(L, -1));
    lua_pop(L, 1);
    if (!thread) Log("Couldn't find the associated Lua thread");
    return thread;
}

// 0x82218ec8
int CLuaManager::CreateBitmapFont(std::string_view textureName, float size) {
    mBitmapFonts.push_back(mRenderer->CreateBitmapFont(textureName, size));
    return static_cast<int>(mBitmapFonts.size()) - 1;
}

// 0x82218c68 RetBitmapFont
int CLuaManager::RetBitmapFont(int handle) const {
    if (handle < 0 || handle >= static_cast<int>(mBitmapFonts.size())) {
        Log("[INTERNAL] Trying to get out of range font");
        return -1;
    }
    return mBitmapFonts[static_cast<size_t>(handle)];
}

void CLuaManager::PlayCue(std::string_view cue) {
    if (mAudio) {
        mAudio->PlayCue(cue);
    } else {
        Log("PlayCue " + std::string(cue));
    }
}

void CLuaManager::Log(std::string_view line) const {
    if (mLog) mLog(line);
}

// 0x82218868 CLuaManager::DumpStack
void CLuaManager::DumpStack(lua_State* L) const {
    const int top = lua_gettop(L);
    char line[256];
    std::snprintf(line, sizeof(line), "Dump Lua stack, %d arguments", top);
    Log(line);
    for (int i = 1; i <= top; ++i) {
        switch (lua_type(L, i)) {
        case LUA_TNIL: std::snprintf(line, sizeof(line), " %d = NIL", i); break;
        case LUA_TBOOLEAN: std::snprintf(line, sizeof(line), " %d = BOOLEAN:%s", i, lua_toboolean(L, i) ? "true" : "false"); break;
        case LUA_TLIGHTUSERDATA: std::snprintf(line, sizeof(line), " %d = LIGHTUSERDATA:%p", i, lua_touserdata(L, i)); break;
        case LUA_TNUMBER: std::snprintf(line, sizeof(line), " %d = NUMBER:%f", i, lua_tonumber(L, i)); break;
        case LUA_TSTRING: std::snprintf(line, sizeof(line), " %d = STRING:%s", i, lua_tostring(L, i)); break;
        case LUA_TTABLE: std::snprintf(line, sizeof(line), " %d = TABLE", i); break;
        case LUA_TFUNCTION: std::snprintf(line, sizeof(line), " %d = FUNCTION", i); break;
        case LUA_TUSERDATA: std::snprintf(line, sizeof(line), " %d = USERDATA:%p", i, lua_touserdata(L, i)); break;
        case LUA_TTHREAD: std::snprintf(line, sizeof(line), " %d = THREAD:%p", i, static_cast<const void*>(lua_tothread(L, i))); break;
        default: std::snprintf(line, sizeof(line), " %d = NONE", i); break;
        }
        Log(line);
    }
}

}  // namespace XBJam
