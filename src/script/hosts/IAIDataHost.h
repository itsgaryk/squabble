// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

#pragma once

#include "script/ScriptServices.h"

#include <string>
#include <string_view>
#include <vector>

namespace script {

// Engine side of the Lua table "AIData" (luaL_Reg at 0x827e3bc0, 10 entries, registered by FUN_82170c20).
// Implemented by the module that owns the original object; LoggingHosts.h has a stub.
class IAIDataHost {
public:
    virtual ~IAIDataHost() = default;

    // 0x821717c0 AIData.SetArtificialPlayerData
    // Streaming loader called with every (key, value) pair of the tables in ArtificialPlayers.lua.
    // key 1 selects the data type (0 player definition, 1 memory level, 2 multiplier, 3 artificial
    // player) and is kept in 0x8284801c; the following keys store `value` at index key-2 of the
    // selected array (memory levels 0x82847ff8[3], debug players 0x82848008[5], multiplier
    // 0x82848004, AI player records). Logs "Data Error in ArtificialPlayers.lua" on bad input.
    virtual void SetArtificialPlayerData(double key, const ScriptValue& value) = 0;

    // 0x82170c60 AIData.SetPlayerOrder
    // Debug: forces the turn order (top two stack values), sets flag 0x82847fe0.
    virtual void SetPlayerOrder(int slot, int player) = 0;

    // 0x82170cc8 AIData.SkipFFF
    // Debug flag 0x82847fe4: skip "fastest finger first".
    virtual void SkipFFF() = 0;

    // 0x82170ce0 AIData.SetFreeTrial
    // Debug flag 0x82847fe3: pretend to be the trial version.
    virtual void SetFreeTrial() = 0;

    // 0x82170cf8 AIData.StartGame
    // Debug flag 0x82847fe2: jump straight into a game.
    virtual void StartGame() = 0;

    // 0x82170d10 AIData.StartQuarrel
    // Debug flag 0x82847fe1: jump straight into a quarrel.
    virtual void StartQuarrel() = 0;

    // 0x82170dc8 AIData.NoAudio
    // Debug flag 0x82847fdf: disable audio.
    virtual void NoAudio() = 0;

    // 0x82170de0 AIData.NoTerrain
    // Debug flag 0x82847fde: do not draw the terrain.
    virtual void NoTerrain() = 0;

    // 0x82170d28 AIData.DebugCam
    // Debug flag 0x82847fdd: free debug camera.
    virtual void DebugCam() = 0;

    // 0x82170df8 AIData.SetDictionaryTest
    // Debug flag 0x82847fdc: run the dictionary test.
    virtual void SetDictionaryTest() = 0;
};

}  // namespace script
