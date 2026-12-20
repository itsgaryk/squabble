// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "ChallengeLevelData" (luaL_Reg at 0x827e3cf8, 2 entries, registered by FUN_82184ce0).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IChallengeLevelDataHost {
public:
    virtual ~IChallengeLevelDataHost() = default;

    // 0x821860a0 ChallengeLevelData.SetChallengeLevelData
    // Streaming loader for ChallengeLevels.lua (key, value pairs). key 1 selects the record type,
    // later keys store numbers (level type/id, thresholds, artificial players) or strings (level
    // name, via lua_tolstring) into the challenge level table at 0x827e3d08. Logs "... not found in
    // ChallengeLevels.lua" errors.
    virtual void SetChallengeLevelData(double key, const ScriptValue& value) = 0;

    // 0x82184ca8 ChallengeLevelData.SetChallengeMinWordScore
    // Minimum word score for challenge levels (0x828480fc), read from the top of the stack.
    virtual void SetChallengeMinWordScore(int score) = 0;
};

}  // namespace script
