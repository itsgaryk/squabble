// Lua 5.1 C API for C++ code. The vendored Lua (third_party/lua-5.1.5) is
// compiled as C, so its headers need C linkage here.
#pragma once

extern "C" {
#include "lauxlib.h"
#include "lua.h"
#include "lualib.h"
}
