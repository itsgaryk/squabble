// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "Scene" (luaL_Reg at 0x827e0650, 4 entries, registered by FUN_8213cc70).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class ISceneHost {
public:
    virtual ~ISceneHost() = default;

    // 0x8213dad0 Scene.RetNumButtons
    // Number of buttons in the front-end scene (size of the button vector at scene+0x18).
    virtual int RetNumButtons(int scene) = 0;

    // 0x8213db20 Scene.RetButtonData
    // Button handle `index` of the scene (scene+0x18 vector element).
    virtual int RetButtonData(int scene, int index) = 0;

    // 0x8213d348 Scene.RetFocussedButton
    // Handle of the focused button (scene+0x28).
    virtual int RetFocussedButton(int scene) = 0;

    // 0x8213db88 Scene.RetIsButtonActive
    // Whether button `index` is active (0x8215caf8 on the button).
    virtual bool RetIsButtonActive(int scene, int index) = 0;
};

}  // namespace script
