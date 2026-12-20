// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "WordList" (luaL_Reg at 0x827e4dd8, 2 entries, registered by FUN_821f3920).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IWordListHost {
public:
    virtual ~IWordListHost() = default;

    // 0x821f4560 WordList.SetScoreForLetter
    // Checks `gettop() == 2`, `isstring(-2)`, `isnumber(-1)` (else logs the usage line) and calls
    // CWordList::SetScoreForLetter. Called by gameinit.lua for every entry of tLetterScores.
    virtual void SetScoreForLetter(std::string_view letter, float score) = 0;
};

}  // namespace script
