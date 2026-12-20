// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "AmbientEffectManager" (luaL_Reg at 0x827e3cbc, 6 entries, registered by FUN_821719e8).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IAmbientEffectManagerHost {
public:
    virtual ~IAmbientEffectManagerHost() = default;

    // 0x82172658 AmbientEffectManager.EnableEffect
    // Enables/disables ambient effect `effect` of the current map (map+0x84, 0x82171a28).
    virtual void EnableEffect(int effect, bool enable) = 0;

    // 0x82172b78 AmbientEffectManager.GenerateRandomFireball
    // Spawns a fireball entity on a random arc (random angle 0..2pi/7*..., 120 units) and plays cue
    // "Fireball_Launched".
    virtual void GenerateRandomFireball() = 0;

    // 0x82171cd8 AmbientEffectManager.GenerateRainbow
    // Creates the rainbow entity at (640, 390) (0x8216d1f0), stores it in 0x82848030 and adds it to
    // the entity manager.
    virtual void GenerateRainbow(bool flag) = 0;

    // 0x82171d88 AmbientEffectManager.WaitRainbow
    // True once the rainbow entity has finished (then it is removed from the entity manager).
    virtual bool WaitRainbow() = 0;

    // 0x82171e00 AmbientEffectManager.StopRainbow
    // Tells the rainbow entity to fade out (0x8216d0e0).
    virtual void StopRainbow() = 0;

    // 0x821726c8 AmbientEffectManager.SetEffectParameter
    // Writes float `value` into the ambient effect parameter table: map+0x84 -> params[effect*10 +
    // parameter + 6].
    virtual void SetEffectParameter(int effect, int parameter, float value) = 0;
};

}  // namespace script
