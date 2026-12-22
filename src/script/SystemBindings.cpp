#include "script/SystemBindings.h"

#include "script/CLuaManager.h"

#include <string>

namespace script {
namespace {

using XBJam::CLuaManager;
using XBJam::CLuaObject;
using XBJam::CLuaThread;

CLuaManager& Manager(lua_State* L) { return *CLuaManager::FromState(L); }

int ToInt(lua_State* L, int index) { return static_cast<int>(lua_tonumber(L, index)); }

int Usage(lua_State* L, const char* line) {
    Manager(L).Log(line);
    Manager(L).DumpStack(L);
    return 0;
}

// ---------------------------------------------------------------- globals

// 0x824d75e0: print is compiled out of the retail build (the shared
// `return 0` stub). Squabble sends it to the "Lua" log instead.
int Print(lua_State* L) {
    std::string line;
    const int top = lua_gettop(L);
    lua_getglobal(L, "tostring");
    for (int i = 1; i <= top; ++i) {
        lua_pushvalue(L, -1);
        lua_pushvalue(L, i);
        lua_call(L, 1, 1);
        const char* text = lua_tostring(L, -1);
        if (i > 1) line += '\t';
        line += text ? text : "";
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
    Manager(L).Log(line);
    return 0;
}

// 0x82219260
int Require(lua_State* L) {
    if (lua_gettop(L) == 1 && lua_isstring(L, 1)) {
        Manager(L).RunScript(lua_tostring(L, 1));
        return 0;
    }
    return Usage(L, "require usage: require [filename]");
}

// 0x82219710
int StartThread(lua_State* L) {
    const int top = lua_gettop(L);
    if ((top == 1 || top == 2) && lua_isstring(L, 1)) {
        const std::string function = lua_tostring(L, 1);
        const int userData = top == 2 ? ToInt(L, 2) : 0;
        const int id = Manager(L).StartThread(function, userData);
        lua_pushinteger(L, id);
        return 1;
    }
    return Usage(L, "startthread usage: startthread [function]");
}

// 0x82218dc8: stores lua_topointer(2) (NULL for numbers) as the user data.
int SetThreadUserData(lua_State* L) {
    const auto value = reinterpret_cast<intptr_t>(lua_topointer(L, 2));
    if (CLuaThread* thread = Manager(L).RetThread(ToInt(L, 1))) {
        thread->SetUserData(static_cast<int>(value));
    }
    return 0;
}

// 0x82218e40
int RetIsThreadRunning(lua_State* L) {
    lua_pushboolean(L, Manager(L).RetIsThreadRunning(ToInt(L, 1)));
    return 1;
}

// 0x82218ad0
int RetMemUsed(lua_State* L) {
    if (lua_gettop(L) == 0) {
        lua_pushnumber(L, static_cast<lua_Number>(Manager(L).RetMemUsed()));
        return 1;
    }
    return Usage(L, "RetMemUsed usage: RetMemUsed");
}

// 0x82218fc8
int LuaCreateFont(lua_State* L) {
    if (lua_gettop(L) == 2 && lua_isstring(L, 1) && lua_isnumber(L, 2)) {
        const float size = static_cast<float>(lua_tonumber(L, 2));
        lua_pushnumber(L, Manager(L).CreateBitmapFont(lua_tostring(L, 1), size));
        return 1;
    }
    return Usage(L, "CreateFont usage: CreateFont [texturename]");
}

// ---------------------------------------------------------------- Script

// 0x82226ab0
int WaitSeconds(lua_State* L) {
    if (lua_gettop(L) == 1 && lua_isnumber(L, 1)) {
        CLuaThread* thread = Manager(L).GetLuaThread(L);
        if (!thread) return 0;
        thread->WaitSeconds(static_cast<float>(lua_tonumber(L, 1)));
        return lua_yield(L, 0);
    }
    return Usage(L, "WaitSeconds usage: WaitSeconds [seconds]");
}

// 0x822277d0
int CreateSprite(lua_State* L) {
    if (lua_gettop(L) == 3 && lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isstring(L, 3)) {
        CLuaThread* thread = Manager(L).GetLuaThread(L);
        if (!thread) return 0;
        const float x = static_cast<float>(lua_tonumber(L, 1));
        const float y = static_cast<float>(lua_tonumber(L, 2));
        lua_pushnumber(L, thread->CreateSprite(x, y, lua_tostring(L, 3)));
        return 1;
    }
    return Usage(L, "CreateSprite usage: CreateSprite [x] [y] [texture]");
}

// 0x82227928
int CreateText(lua_State* L) {
    if (lua_gettop(L) == 4 && lua_isnumber(L, 1) && lua_isnumber(L, 2) && lua_isnumber(L, 3) && lua_isstring(L, 4)) {
        CLuaThread* thread = Manager(L).GetLuaThread(L);
        if (!thread) return 0;
        const float x = static_cast<float>(lua_tonumber(L, 1));
        const float y = static_cast<float>(lua_tonumber(L, 2));
        lua_pushnumber(L, thread->CreateText(x, y, ToInt(L, 3), lua_tostring(L, 4)));
        return 1;
    }
    return Usage(L, "CreateText usage: CreateText [x] [y] [fonthandle] [text]");
}

// 0x82227038
int Destroy(lua_State* L) {
    if (lua_gettop(L) == 1 && lua_isnumber(L, 1)) {
        if (CLuaThread* thread = Manager(L).GetLuaThread(L)) thread->Destroy(ToInt(L, 1));
        return 0;
    }
    return Usage(L, "Destroy usage: Destroy [handle]");
}

// 0x822270e8 .. 0x82227408: Script.<Method>(handle, ...) ->
// CLuaThread::RetObject(L) -> CLuaObject::<Method>(L).
template <void (CLuaObject::*Method)(lua_State*)>
int ObjectMethod(lua_State* L) {
    CLuaThread* thread = Manager(L).GetLuaThread(L);
    if (!thread) return 0;
    if (CLuaObject* object = thread->RetObject(L)) (object->*Method)(L);
    return 0;
}

// 0x82226bb0 (the cue is played through 0x82226b60): the bank name (argument 1) is ignored.
int LuaPlaySound(lua_State* L) {
    if (const char* cue = lua_tostring(L, 2)) Manager(L).PlayCue(cue);
    return 0;
}

// 0x82226890
int SetUserData(lua_State* L) {
    if (CLuaThread* thread = Manager(L).GetLuaThread(L)) thread->SetUserData(ToInt(L, 1));
    return 0;
}

// 0x822268e8
int RetUserData(lua_State* L) {
    CLuaThread* thread = Manager(L).GetLuaThread(L);
    lua_pushinteger(L, thread ? thread->RetUserData() : 0);
    return 1;
}

// 0x82226938
int RetArgumentInteger(lua_State* L) {
    CLuaThread* thread = Manager(L).GetLuaThread(L);
    lua_pushinteger(L, thread ? thread->RetArgument(ToInt(L, 1)) : 0);
    return 1;
}

// 0x822269a8: arguments are 16.16 fixed point.
int RetArgumentFloat(lua_State* L) {
    CLuaThread* thread = Manager(L).GetLuaThread(L);
    const int value = thread ? thread->RetArgument(ToInt(L, 1)) : 0;
    // The original reads the value back as unsigned before converting.
    lua_pushnumber(L, static_cast<float>(static_cast<uint32_t>(value)) * (1.0f / 65536.0f));
    return 1;
}

const luaL_Reg kGlobals[] = {
    {"print", Print},                            // 0x824d75e0
    {"require", Require},                        // 0x82219260
    {"StartThread", StartThread},                // 0x82219710
    {"SetThreadUserData", SetThreadUserData},    // 0x82218dc8
    {"RetIsThreadRunning", RetIsThreadRunning},  // 0x82218e40
    {"RetMemUsed", RetMemUsed},                  // 0x82218ad0
    {"CreateFont", LuaCreateFont},                  // 0x82218fc8
    {nullptr, nullptr},
};

const luaL_Reg kScript[] = {
    {"WaitSeconds", WaitSeconds},                                    // 0x82226ab0
    {"CreateSprite", CreateSprite},                                  // 0x822277d0
    {"CreateText", CreateText},                                      // 0x82227928
    {"Destroy", Destroy},                                            // 0x82227038
    {"SetData", ObjectMethod<&CLuaObject::SetData>},                 // 0x822270e8
    {"SetPosition", ObjectMethod<&CLuaObject::SetPosition>},         // 0x82227138
    {"MovePosition", ObjectMethod<&CLuaObject::MovePosition>},       // 0x82227188
    {"SetScale", ObjectMethod<&CLuaObject::SetScale>},               // 0x822271d8
    {"MoveScale", ObjectMethod<&CLuaObject::MoveScale>},             // 0x82227228
    {"SetRotation", ObjectMethod<&CLuaObject::SetRotation>},         // 0x82227278
    {"MoveRotation", ObjectMethod<&CLuaObject::MoveRotation>},       // 0x822272c8
    {"SetOpacity", ObjectMethod<&CLuaObject::SetOpacity>},           // 0x82227318
    {"MoveOpacity", ObjectMethod<&CLuaObject::MoveOpacity>},         // 0x82227368
    {"SetAnchor", ObjectMethod<&CLuaObject::SetAnchor>},             // 0x822273b8
    {"SetDepth", ObjectMethod<&CLuaObject::SetDepth>},               // 0x82227408
    {"PlaySound", LuaPlaySound},                                        // 0x82226bb0
    {"SetUserData", SetUserData},                                    // 0x82226890
    {"RetUserData", RetUserData},                                    // 0x822268e8
    {"RetArgumentInteger", RetArgumentInteger},                      // 0x82226938
    {"RetArgumentFloat", RetArgumentFloat},                          // 0x822269a8
    {nullptr, nullptr},
};

}  // namespace

const luaL_Reg* SystemGlobals() { return kGlobals; }
const luaL_Reg* ScriptTable() { return kScript; }

}  // namespace script
