// XBJam::CLuaManager: owns the master Lua state, the script threads and the
// XBJam system bindings (print, require, StartThread, ..., the Script table).
// Reconstructed from ..\Source\Lua\CLuaManager.cpp (0x822177a8-0x822197f8).
#pragma once

#include "script/CLuaThread.h"
#include "script/Lua.h"
#include "script/ScriptServices.h"

#include <cstddef>
#include <list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace XBJam {

class CLuaManager {
public:
    struct Services {
        script::IScriptFileSystem* files = nullptr;
        script::IScriptRenderer* renderer = nullptr;  // null: a no-op renderer is used
        script::IScriptAudio* audio = nullptr;        // null: cues are only logged
        script::LogSink log;                          // null: lines are dropped
    };

    // 0x82219540: creates the master state (custom allocator that counts
    // RetMemUsed), opens base (with coroutine), math, table and string, and
    // registers the XBJam globals and the Script table.
    explicit CLuaManager(Services services);
    ~CLuaManager();

    CLuaManager(const CLuaManager&) = delete;
    CLuaManager& operator=(const CLuaManager&) = delete;

    // The manager that owns L (any coroutine of the master state).
    static CLuaManager* FromState(lua_State* L);

    lua_State* RetMasterState() const { return mMasterState; }
    script::IScriptRenderer& RetRenderer() const { return *mRenderer; }

    // 0x82219110 (wrapper 0x82200210): runs a script file once; later calls
    // with the same path (any case) do nothing. This is also Lua `require`.
    // Returns false when the file is missing or fails (the original returns
    // nothing and only logs).
    bool RunScript(std::string_view path);

    // 0x82219668 (wrapper 0x82200218): starts global function `function` as a
    // thread and returns its id.
    int StartThread(std::string_view function, int userData = 0, std::span<const int> arguments = {});

    // 0x82218d88 (wrapper 0x82200220)
    bool RetIsThreadRunning(int threadId) const;

    // 0x822193d0: updates every thread and deletes the finished ones.
    void Update(float dt);

    // 0x82218d60 (wrapper 0x82200250): pauses or resumes every script; the
    // original does this while its pause screen is up (0x821a2740).
    void SetPaused(bool paused);
    // 0x82219468 (wrapper 0x82200240): deletes every thread.
    void KillAllThreads();

    // 0x822186e8 (wrapper 0x82200208): registers a global table of C
    // functions. `upvalue`, when not null, is passed to every function as
    // upvalue 1 (light userdata); squabble uses it for the host interface.
    void RegisterTable(const char* tableName, const luaL_Reg* functions, void* upvalue = nullptr);

    // 0x822187c0 GetLuaThread: the CLuaThread running L. Null (and a log
    // line) for the master state or an unknown coroutine.
    CLuaThread* GetLuaThread(lua_State* L);

    // 0x82218ec8 / 0x82218c68: bitmap fonts created by CreateFont.
    int CreateBitmapFont(std::string_view textureName, float size);
    int RetBitmapFont(int handle) const;

    // Sound bank used by Script.PlaySound (CLuaManager+0x34, set by 0x82200230).
    void PlayCue(std::string_view cue);

    // Bytes allocated by Lua (global 0x82851050 on the original).
    size_t RetMemUsed() const { return mMemUsed; }

    size_t RetNumThreads() const { return mThreads.size(); }
    CLuaThread* RetThread(int threadId) const;

    // "Lua" log category.
    void Log(std::string_view line) const;
    // 0x82218868 DumpStack: logs every value on the stack (after a usage error).
    void DumpStack(lua_State* L) const;

private:
    struct ThreadEntry {
        CLuaThread* thread;
        int id;
        bool paused;  // +0x10: skipped by Update (set by SetPaused)
    };

    static void* Allocate(void* userData, void* block, size_t oldSize, size_t newSize);
    void RegisterSystemFunctions();

    lua_State* mMasterState = nullptr;                   // +0x00
    std::list<ThreadEntry> mThreads;                     // +0x04
    int mNextThreadId = 0;                               // +0x10
    std::vector<std::string> mLoadedScripts;             // +0x14
    std::vector<int> mBitmapFonts;                       // +0x20
    size_t mMemUsed = 0;
    script::IScriptFileSystem* mFiles = nullptr;
    script::IScriptRenderer* mRenderer = nullptr;
    script::IScriptAudio* mAudio = nullptr;
    script::LogSink mLog;
};

}  // namespace XBJam
