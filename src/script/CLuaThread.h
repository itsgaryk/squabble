// XBJam::CLuaThread: one script coroutine started with StartThread.
// Reconstructed from ..\Source\Lua\CLuaThread.cpp (0x82226a30-0x822277d0).
#pragma once

#include "script/CLuaObject.h"
#include "script/Lua.h"

#include <list>
#include <span>
#include <string_view>
#include <vector>

namespace XBJam {

class CLuaManager;

class CLuaThread {
public:
    // Why the coroutine yielded (CLuaThread+0x00). The original only knows
    // WaitSeconds; any other yield asserts in Update.
    enum class YieldCondition { None = 0, WaitSeconds = 1 };

    // 0x82227458: creates a coroutine of the master state, registers
    // registry[lightuserdata(thread)] = this, then resumes the global function
    // `function` once (it runs until its first yield).
    CLuaThread(CLuaManager& manager, std::string_view function, int userData, std::span<const int> arguments);
    ~CLuaThread();  // 0x82227588

    CLuaThread(const CLuaThread&) = delete;
    CLuaThread& operator=(const CLuaThread&) = delete;

    // 0x82226d48: updates the thread objects, counts the wait down and resumes
    // the coroutine when it has run out. Returns false once the thread ended.
    bool Update(float dt);

    // 0x82226a30: arms the wait; the caller then yields.
    void WaitSeconds(float seconds);

    bool RetIsFinished() const { return mFinished; }
    lua_State* RetLuaState() const { return mThreadState; }
    int RetUserData() const { return mUserData; }
    void SetUserData(int userData) { mUserData = userData; }
    float RetWaitSeconds() const { return mWaitSeconds; }

    // Engine arguments (fixed point 16.16 when read as floats).
    int RetArgument(int index) const;

    // Script objects (handles count up from 0 per thread).
    int CreateSprite(float x, float y, std::string_view texture);                // 0x82227630
    int CreateText(float x, float y, int font, std::string_view text);          // 0x822276b0
    CLuaObject* RetObject(lua_State* L);                                         // 0x82226e80
    void Destroy(int handle);                                                    // 0x82226f98
    size_t RetNumObjects() const { return mObjects.size(); }

private:
    struct ObjectEntry {
        CLuaObject* object;
        int handle;
    };

    bool Resume(int numArgs);
    int AddObject(CLuaObject* object);

    CLuaManager& mManager;
    YieldCondition mCondition = YieldCondition::None;  // +0x00
    float mWaitSeconds = 0.0f;                         // +0x04
    lua_State* mThreadState = nullptr;                 // +0x08
    int mThreadRef = LUA_NOREF;                        // +0x10 (luaL_ref in the registry)
    bool mFinished = false;                            // +0x14
    std::list<ObjectEntry> mObjects;                   // +0x18
    int mNextHandle = 0;                               // +0x24
    int mUserData = 0;                                 // +0x2c
    std::vector<int> mArguments;                       // +0x30 count, +0x34 data
};

}  // namespace XBJam
