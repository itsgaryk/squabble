// The XBJam system bindings: the 7 globals registered from the luaL_Reg at
// 0x827e7068 and the 20-entry Script table at 0x827e70a0.
#pragma once

#include "script/Lua.h"

namespace script {

const luaL_Reg* SystemGlobals();  // print, require, StartThread, ... (null-terminated)
const luaL_Reg* ScriptTable();    // Script.WaitSeconds, Script.CreateSprite, ... (null-terminated)

}  // namespace script
