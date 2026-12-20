// Glue between the Lua stack and the engine host interfaces.
//
// Every engine binding of the original does the same thing: read its arguments
// with lua_tonumber/lua_tointeger/lua_toboolean/lua_tolstring (no type checks),
// call one engine function and push at most one result. Thunk<&IHost::Method>
// does exactly that for any interface method; the host object is upvalue 1.
#pragma once

#include "script/Lua.h"
#include "script/ScriptServices.h"

#include <cmath>
#include <limits>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace script::bind {

// lua_tonumber + fctiwz on the original: truncation toward zero. Done by hand
// because lua_tointeger rounds on some 32-bit x86 builds.
inline int ToInt(lua_State* L, int index) {
    const lua_Number value = lua_tonumber(L, index);
    if (std::isnan(value)) return 0;
    if (value >= static_cast<lua_Number>(std::numeric_limits<int>::max())) return std::numeric_limits<int>::max();
    if (value <= static_cast<lua_Number>(std::numeric_limits<int>::min())) return std::numeric_limits<int>::min();
    return static_cast<int>(value);
}

template <class T>
struct Arg;
template <>
struct Arg<int> {
    static int Get(lua_State* L, int index) { return ToInt(L, index); }
};
template <>
struct Arg<float> {
    static float Get(lua_State* L, int index) { return static_cast<float>(lua_tonumber(L, index)); }
};
template <>
struct Arg<double> {
    static double Get(lua_State* L, int index) { return lua_tonumber(L, index); }
};
template <>
struct Arg<bool> {
    static bool Get(lua_State* L, int index) { return lua_toboolean(L, index) != 0; }
};
template <>
struct Arg<std::string_view> {
    static std::string_view Get(lua_State* L, int index) {
        size_t length = 0;
        const char* text = lua_tolstring(L, index, &length);
        return text ? std::string_view(text, length) : std::string_view();
    }
};

inline void Push(lua_State* L, int value) { lua_pushinteger(L, value); }
inline void Push(lua_State* L, float value) { lua_pushnumber(L, value); }
inline void Push(lua_State* L, bool value) { lua_pushboolean(L, value ? 1 : 0); }
inline void Push(lua_State* L, const std::string& value) { lua_pushlstring(L, value.data(), value.size()); }

template <class Method>
struct MethodTraits;
template <class Host, class Result, class... Params>
struct MethodTraits<Result (Host::*)(Params...)> {
    using HostType = Host;
    using ResultType = Result;
    using ParamTypes = std::tuple<std::decay_t<Params>...>;
};

template <class Host>
Host* RetHost(lua_State* L) {
    return static_cast<Host*>(lua_touserdata(L, lua_upvalueindex(1)));
}

template <auto Method, size_t... Index>
int CallWithArgs(lua_State* L, std::index_sequence<Index...>) {
    using Traits = MethodTraits<decltype(Method)>;
    using Params = typename Traits::ParamTypes;
    auto* host = RetHost<typename Traits::HostType>(L);
    if constexpr (std::is_void_v<typename Traits::ResultType>) {
        (host->*Method)(Arg<std::tuple_element_t<Index, Params>>::Get(L, static_cast<int>(Index) + 1)...);
        return 0;
    } else {
        Push(L, (host->*Method)(Arg<std::tuple_element_t<Index, Params>>::Get(L, static_cast<int>(Index) + 1)...));
        return 1;
    }
}

// Positional arguments 1..N, one result (or none for void).
template <auto Method>
int Thunk(lua_State* L) {
    using Params = typename MethodTraits<decltype(Method)>::ParamTypes;
    return CallWithArgs<Method>(L, std::make_index_sequence<std::tuple_size_v<Params>>{});
}

// The streaming data loaders (AIData.SetArtificialPlayerData, ...) read the
// key and the value from the top two stack slots (-2 and -1).
inline ScriptValue ValueAt(lua_State* L, int index) {
    ScriptValue value;
    value.isString = lua_type(L, index) == LUA_TSTRING;
    value.number = lua_tonumber(L, index);
    if (const char* text = lua_tostring(L, index)) value.text = text;
    return value;
}

template <class Host>
void CallKeyValue(lua_State* L, Host* host, void (Host::*method)(double, double)) {
    (host->*method)(lua_tonumber(L, -2), lua_tonumber(L, -1));
}
template <class Host>
void CallKeyValue(lua_State* L, Host* host, void (Host::*method)(double, const ScriptValue&)) {
    (host->*method)(lua_tonumber(L, -2), ValueAt(L, -1));
}

template <auto Method>
int KeyValueThunk(lua_State* L) {
    using Host = typename MethodTraits<decltype(Method)>::HostType;
    CallKeyValue(L, RetHost<Host>(L), Method);
    return 0;
}

// Game.PlayPalTip / PlayPalWaitTips: any number of text keys.
template <auto Method>
int StringListThunk(lua_State* L) {
    using Host = typename MethodTraits<decltype(Method)>::HostType;
    std::vector<std::string> values;
    const int top = lua_gettop(L);
    for (int i = 1; i <= top; ++i) {
        const char* text = lua_tostring(L, i);
        values.emplace_back(text ? text : "");
    }
    (RetHost<Host>(L)->*Method)(values);
    return 0;
}

// 0x824d75e0: the shared `return 0` stub behind print, Button.Move,
// Game.SetConfirmActive and WordList.SetScoreForLetterGerman.
inline int NoOp(lua_State*) { return 0; }

}  // namespace script::bind
