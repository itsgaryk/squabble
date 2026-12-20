// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "GameCameraData" (luaL_Reg at 0x827e40b8, 2 entries, registered by FUN_82199ce8).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IGameCameraDataHost {
public:
    virtual ~IGameCameraDataHost() = default;

    // 0x8219a8b0 GameCameraData.SetGameCameraData
    // Streaming loader for GameCamera.lua: key 1 selects the camera (0x8284a9a8), key 2 the block
    // (0x8284a9ac), then values (0x8219a6b8).
    virtual void SetGameCameraData(double key, double value) = 0;

    // 0x8219a960 GameCameraData.SetFrontEndCameraData
    // Same for the front-end cameras (0x8284a9a0/0x8284a9a4, 0x8219a788).
    virtual void SetFrontEndCameraData(double key, double value) = 0;
};

}  // namespace script
