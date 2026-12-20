// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "AvatarCameraData" (luaL_Reg at 0x827e3cec, 1 entries, registered by FUN_821831a0).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IAvatarCameraDataHost {
public:
    virtual ~IAvatarCameraDataHost() = default;

    // 0x82183ca8 AvatarCameraData.SetAvatarCameraData
    // Streaming loader for AvatarCamera.lua (key, value pairs): key 1 selects the camera
    // (0x828480ac), key 2 the data block (0x828480b0); further keys fill position/target/FOV fields
    // of the avatar camera table (0x82183b10, 0x82183be0).
    virtual void SetAvatarCameraData(double key, double value) = 0;
};

}  // namespace script
