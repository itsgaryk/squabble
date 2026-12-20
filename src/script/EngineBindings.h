// Generated from the binding inventory (quarrel-game docs/lua-bindings.md).
// Edit freely; keep the original addresses in the comments.

// Registration of the engine Lua tables (everything except the XBJam system
// bindings in SystemBindings.cpp).
#pragma once

#include "script/Lua.h"

#include <string_view>

#include "script/hosts/ISceneHost.h"
#include "script/hosts/IButtonHost.h"
#include "script/hosts/IEntityManagerHost.h"
#include "script/hosts/IAIDataHost.h"
#include "script/hosts/IAmbientEffectManagerHost.h"
#include "script/hosts/IAvatarCameraDataHost.h"
#include "script/hosts/IChallengeLevelDataHost.h"
#include "script/hosts/IGameHost.h"
#include "script/hosts/IGameCameraDataHost.h"
#include "script/hosts/IGameTextHost.h"
#include "script/hosts/IQuarrelHost.h"
#include "script/hosts/IWordListHost.h"

namespace XBJam {
class CLuaManager;
}

namespace script {

// One implementation per Lua table. A null entry leaves that table unregistered.
struct EngineHosts {
    ISceneHost* scene = nullptr;
    IButtonHost* button = nullptr;
    IEntityManagerHost* entityManager = nullptr;
    IAIDataHost* aiData = nullptr;
    IAmbientEffectManagerHost* ambientEffectManager = nullptr;
    IAvatarCameraDataHost* avatarCameraData = nullptr;
    IChallengeLevelDataHost* challengeLevelData = nullptr;
    IGameHost* game = nullptr;
    IGameCameraDataHost* gameCameraData = nullptr;
    IGameTextHost* gameText = nullptr;
    IQuarrelHost* quarrel = nullptr;
    IWordListHost* wordList = nullptr;
};

// Registers every engine table the original registered at start-up (CGlobals::Init,
// 0x821a37c4..0x821a37f0, and 0x8213cc70 for Scene).
void RegisterEngineBindings(XBJam::CLuaManager& manager, const EngineHosts& hosts);

// The Lua names bound for a table, for tests and tools.
const luaL_Reg* EngineTable(std::string_view tableName);

}  // namespace script
