// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "GameText" (luaL_Reg at 0x827e4190, 3 entries, registered by FUN_8219edb0).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IGameTextHost {
public:
    virtual ~IGameTextHost() = default;

    // 0x8219fc60 CGameText::RetText
    // CGameText::RetText (0x8219fc60): localised text for a text key. Used by the
    // GameText.CreateText binding (0x821a0888), which then creates a Script text object in the
    // calling thread.
    virtual std::string RetText(std::string_view textKey) = 0;

    // 0x8219edf0 GameText.RetRandInt
    // Random integer in [0, max] from the global CRandom (0x8284b628, 0x821ffdd0).
    virtual int RetRandInt(int max) = 0;

    // 0x821a05c8 GameText.ClearDynamicText
    // Clears all dynamic text tokens (CGameText 0x821a0450).
    virtual void ClearDynamicText() = 0;
};

}  // namespace script
