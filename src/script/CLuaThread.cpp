#include "script/CLuaThread.h"

#include "script/CLuaManager.h"

namespace XBJam {

// 0x82227458 CLuaThread::CLuaThread
CLuaThread::CLuaThread(CLuaManager& manager, std::string_view function, int userData, std::span<const int> arguments)
    : mManager(manager), mUserData(userData), mArguments(arguments.begin(), arguments.end()) {
    lua_State* master = manager.RetMasterState();
    mThreadState = lua_newthread(master);
    mThreadRef = luaL_ref(master, LUA_REGISTRYINDEX);  // keeps the coroutine alive

    // registry[thread] = this, so bindings can find their CLuaThread from L.
    lua_pushlightuserdata(master, mThreadState);
    lua_pushlightuserdata(master, this);
    lua_settable(master, LUA_REGISTRYINDEX);

    const std::string name(function);
    lua_getfield(mThreadState, LUA_GLOBALSINDEX, name.c_str());
    Resume(0);
}

// 0x82227588 CLuaThread::~CLuaThread
CLuaThread::~CLuaThread() {
    for (ObjectEntry& entry : mObjects) delete entry.object;
    mObjects.clear();
    lua_State* master = mManager.RetMasterState();
    lua_pushlightuserdata(master, mThreadState);
    lua_pushnil(master);
    lua_settable(master, LUA_REGISTRYINDEX);
    luaL_unref(master, LUA_REGISTRYINDEX, mThreadRef);
}

// Shared tail of the constructor and Update: resume, log errors, set finished.
bool CLuaThread::Resume(int numArgs) {
    const int status = lua_resume(mThreadState, numArgs);
    if (status == LUA_YIELD) {
        mFinished = false;
        return true;
    }
    if (status != 0) {
        const char* message = lua_tostring(mThreadState, -1);
        mManager.Log(message ? message : "(error object is not a string)");
        lua_pop(mThreadState, 1);
    }
    mFinished = true;
    return false;
}

// 0x82226a30 CLuaThread::WaitSeconds
void CLuaThread::WaitSeconds(float seconds) {
    if (mWaitSeconds != 0.0f) {
        mManager.Log("[INTERNAL] Trying to get a script to wait when it already has a time set");
    }
    mWaitSeconds = seconds;
    mCondition = YieldCondition::WaitSeconds;
}

// 0x82226d48 CLuaThread::Update
bool CLuaThread::Update(float dt) {
    if (mFinished) return false;

    for (ObjectEntry& entry : mObjects) entry.object->Update(dt);

    if (mCondition != YieldCondition::WaitSeconds) {
        // The original asserts and keeps the thread parked (it never resumes).
        mManager.Log("[INTERNAL] Unknown yield condition for script");
        return !mFinished;
    }

    const float remaining = mWaitSeconds - dt;
    if (remaining > 0.0f) {
        mWaitSeconds = remaining;
        return true;
    }
    // The condition stays WaitSeconds: a later plain coroutine.yield() resumes
    // on the next frame, as on the original.
    mWaitSeconds = 0.0f;
    lua_pushnumber(mThreadState, 0.0);
    Resume(1);
    return !mFinished;
}

int CLuaThread::RetArgument(int index) const {
    if (index < 0 || index >= static_cast<int>(mArguments.size())) return 0;
    return mArguments[static_cast<size_t>(index)];
}

int CLuaThread::AddObject(CLuaObject* object) {
    const int handle = mNextHandle++;
    mObjects.push_back({object, handle});
    return handle;
}

// 0x82227630
int CLuaThread::CreateSprite(float x, float y, std::string_view texture) {
    return AddObject(CLuaObject::CreateSprite(mManager.RetRenderer(), x, y, texture));
}

// 0x822276b0 (and 0x82227738, the C++ entry used by GameText.CreateText)
int CLuaThread::CreateText(float x, float y, int font, std::string_view text) {
    return AddObject(CLuaObject::CreateText(mManager.RetRenderer(), x, y, mManager.RetBitmapFont(font), text));
}

// 0x82226e80 CLuaThread::RetObject: reads the handle from argument 1 and
// removes it, so the CLuaObject method sees its own arguments from index 1.
CLuaObject* CLuaThread::RetObject(lua_State* L) {
    const int handle = static_cast<int>(lua_tonumber(L, 1));
    lua_remove(L, 1);
    for (ObjectEntry& entry : mObjects) {
        if (entry.handle == handle) return entry.object;
    }
    mManager.Log("Couldn't find object using supplied script handle");
    return nullptr;
}

// 0x82226f98 CLuaThread::Destroy
void CLuaThread::Destroy(int handle) {
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it) {
        if (it->handle == handle) {
            delete it->object;
            mObjects.erase(it);
            return;
        }
    }
    mManager.Log("Couldn't find object to destroy using supplied script handle");
}

}  // namespace XBJam
