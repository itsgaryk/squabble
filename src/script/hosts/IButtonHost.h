// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "Button" (luaL_Reg at 0x827e3a28, 8 entries, registered by FUN_8215c780).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IButtonHost {
public:
    virtual ~IButtonHost() = default;

    // 0x8215ce48 Button.RetX
    // Button x position (button+0x20).
    virtual float RetX(int button) = 0;

    // 0x8215ce90 Button.RetY
    // Button y position (button+0x24).
    virtual float RetY(int button) = 0;

    // 0x8215ced8 Button.SetPosition
    // Virtual SetPosition (vtable slot 1).
    virtual void SetPosition(int button, float x, float y) = 0;

    // 0x8215cf58 Button.MoveTo
    // Virtual MoveTo (vtable slot 3) with extra arguments (0.0, true, false): linear move over
    // `time` seconds.
    virtual void MoveTo(int button, float x, float y, float time) = 0;

    // 0x8215d008 Button.RetMoveToEnded
    // True when the button is not moving (!button+0x38).
    virtual bool RetMoveToEnded(int button) = 0;

    // 0x8215d058 Button.SetIsVisible
    // If the button is active (button+0x1e), virtual SetIsVisible (vtable slot 5).
    virtual void SetIsVisible(int button, bool visible) = 0;

    // 0x8215d0d8 Button.RetIsActive
    // Button active flag (button+0x1e).
    virtual bool RetIsActive(int button) = 0;
};

}  // namespace script
