// The rebuilt front end (src/ui, DECOMP-26) wired into the game: the app's
// ui::IFrontEndServices, the Lua Scene/Button hosts, the front-end pad loop
// of AppClass::UpdateFrontEndInput (0x82133470) and the actions a scene asks
// of the game (start a local match, resume, quit).
//
// CGameGlobals drives it from its CGlobals hooks:
//   registerLuaBindings -> Create()        (the Scene/Button hosts need it)
//   createGameObjects   -> Start()         (main menu, after the load steps)
//   updateAfterEntities -> Update(dt)
//   destroyGameObjects  -> Destroy()
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "script/EngineBindings.h"

namespace ui {
class CFrontEnd;
struct SFrontEndState;
}  // namespace ui

namespace game {
class CChallengeOverrides;
}

namespace app {

class CFrontEndHost {
public:
    // Creates the front end and puts its Scene/Button hosts into `hosts`.
    static void Create(script::EngineHosts& hosts);
    // Shows `sceneFile` (default the main menu). False if it cannot be built.
    static bool Start(const std::string& sceneFile = "MainMenuScene.xur");
    // Pads -> VK_PAD_* keys (with repeat) -> the current scene, then the
    // scene update.
    static void Update(float dt);
    static void Destroy();

    // Sends one keystroke to the front end, as if pad `user` pressed it.
    static bool InjectKey(std::uint16_t vk, int user = 0);
    // Typed text, for a scene that takes it (the name screen).
    static void InjectText(const std::string& text);
    // Mouse at a logical (1280x720) point; click = left button (--click).
    static void InjectPointer(float x, float y, bool click);
    static ui::CFrontEnd* RetFrontEnd();

    // Called for "Return to Arcade" -> Yes (the console launched the
    // dashboard). Main sets it to AppClass::RequestQuit.
    static void SetQuitHandler(std::function<void()> quit);
    // Level for a local match of `players` (2..4) players.
    // Another quick match, with new opponents or another map.
    static void StartQuickMatch();
    static std::string LevelForPlayers(int players);
    // DECOMP-66: the level the front end chose (MapSelectScene or a
    // challenge level), else LevelForPlayers of the setup's player count.
    static std::string LevelForSetup(const ui::SFrontEndState& state);
    // "Q0_Paradise_4Player.txt" -> "Q0_Paradise_4Player".
    static std::string LevelFromFile(std::string_view file);
    // The opponent overrides of the chosen challenge level (0x8284b290).
    static game::CChallengeOverrides& RetChallengeOverrides();
};

}  // namespace app
