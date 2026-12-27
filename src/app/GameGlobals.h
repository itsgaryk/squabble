// Wiring of the game onto the engine (DECOMP-44/45/51): everything the
// original CGlobals and its loading steps did that needs more than the engine
// core. CGlobals (engine/Globals.h) owns the system and the entity manager and
// exposes hooks; CGameGlobals fills them and owns the game singletons.
//
// Original start-up, as reconstructed from the binary:
//   CGlobals::Init (0x821a3750)
//     ISystem::CreateSystem -> managers, Lua manager runs "XBJam/init.lua"
//     register the Lua tables: Game, WordList, Quarrel, AIData, AvatarCameraData,
//       GameCameraData, ChallengeLevelData, GameText, Button, Scene,
//       EntityManager, AmbientEffectManager (0x821a37c4..0x821a37f0)
//     create the singletons: CRandom, AIData, AvatarCameraData, ChallengeData,
//       TactileFeedback, CGameNetwork, music manager (0x8284b5f8, 0x821c4f58),
//       CEntityManager, front-end state
//   StartLoadingLoadInitial (0x821a3c18): shaders, avatar texture headers,
//       Audio/Loading.xwb + Audio/Loading.xsb, Textures/Loading.xbjampack
//   StartLoad (0x821a8a98): Lua sound bank = Loading.xsb, "Create GameText",
//       "Create Word List" (WordList, MaxWordList, FreeTrialMaxWordList),
//       "Init Lua": Scripts/gameinit.lua, fonts, general textures, storage,
//       info bar
//   StartLoadExtra (0x821a5ba8): territory textures (0x827e4ac0..0x827e4b10),
//       "Init ceremonies": Scripts/ceremonies.lua and Scripts/Tutorial.lua,
//       fonts, "Load UI audio": 13 wave banks, then 0x821a5350 loads
//       Audio/UI.xsb into the UI bank (0x8284b640) and the Lua manager
// On the console the loading scene runs the three load steps over several
// frames. Squabble runs them in order at the end of CGlobals::Init unless a
// front end takes over (SetDeferLoading), then calls them itself.
//
// Other lanes plug in without editing this file:
//   * RetHosts(): replace any Lua table host before Install (front end:
//     Scene/Button; game flow: a CGameHost subclass, ...).
//   * AddInitStep / AddUpdateStep: extra work after start-up / every frame.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "engine/SoundVolumes.h"
#include "engine/data/LevelData.h"
#include "engine/data/StringTable.h"
#include "game/AIData.h"
#include "game/Game.h"
#include "game/Random.h"
#include "game/WordList.h"
#include "script/EngineBindings.h"
#include "script/hosts/CameraData.h"
#include "script/hosts/GameHosts.h"

class CMusicManager;
namespace XBJam {
class CBitmapFont;
class CCamera;
class CRenderManager;
class CSoundBank;
class CTactileFeedback;
}  // namespace XBJam

namespace app {

class CGameCamera;
class CLevelView;
class CLittlePeopleView;
class CScriptRenderer;

struct SStartupOptions {
    // KEEP(no-logos): the start-up logos (app/IntroView.h) before the first scene are off, as the
    // owner chose. The original always plays them; Main.cpp's --intro does here.
    bool intro = false;
    bool headless = false;      // no render manager (the engine's no-op one runs)
    bool audioDevice = true;    // open an SDL audio device
    std::string language = "English";  // Text/GameText/GameText<language>.json
    bool frontEnd = true;       // run the rebuilt front end (src/ui, app/FrontEndHost.h)
    std::string firstScene = "MainMenuScene.xur";  // scene shown after loading
};

class CGameGlobals {
public:
    // Installs the render, Lua and audio factories and the CGlobals hooks.
    // Call before AppClass::Run / CGlobals::Init.
    static void Install(const SStartupOptions& options);
    // Removes the hooks and destroys the game singletons (tests).
    static void Uninstall();

    // Hosts registered for each Lua table at CGlobals::Init. Defaults are the
    // CGameGlobals implementations; replace entries before Install.
    static script::EngineHosts& RetHosts();

    static void AddInitStep(std::function<void()> step);
    static void AddUpdateStep(std::function<void(float)> step);
    // When set, CGlobals::Init stops after creating the singletons and the
    // front end calls the load steps itself.
    static void SetDeferLoading(bool defer);

    // The load steps (see above). Each runs once.
    static void StartLoadingLoadInitial(); // 0x821a3c18
    static void StartLoad();               // 0x821a8a98
    static void StartLoadExtra();          // 0x821a5ba8
    static bool RetLoadFinished();

    // ---- singletons (CGlobals getters) ---------------------------------
    static game::CRandom& RetRandom();                      // 0x821a21e8
    // 0x821d1bc0: the unit type of the play pal and of the player's units (ELittleSkin). Drawn
    // once, when the game starts (0x821d1430).
    static int RetPlayPalSkin();
    static game::CAIData& RetAIData();                      // 0x821a2208
    static script::CAvatarCameraData& RetAvatarCameraData(); // 0x821a2218
    static script::CGameCameraData& RetGameCameraData();
    static script::CChallengeLevelDataHost& RetChallengeData(); // 0x821a2238
    static game::CWordList& RetWordList();
    static const engine::data::StringTable& RetGameText();  // 0x821a2278
    // Bitmap fonts (null until StartLoad / StartLoadExtra created them).
    static XBJam::CBitmapFont* RetMenuFont();         // 0x821a2178 GenericFont
    static XBJam::CBitmapFont* RetBlackFont();        // 0x821a2188
    static XBJam::CBitmapFont* RetBlackFontItalic();  // 0x821a2198
    static XBJam::CBitmapFont* RetBlackFontBold();    // 0x821a21a8
    static XBJam::CBitmapFont* RetShoutFont();        // 0x8284b644
    static CMusicManager* RetMusicManager();                // 0x8284b5f8
    static XBJam::CSoundBank* RetUISoundBank();             // 0x821a21c8 (0x8284b640)
    // The real render manager, or null when headless.
    static XBJam::CRenderManager* RetRenderManager();
    static XBJam::CTactileFeedback& RetTactileFeedback();  // 0x821a2268
    static script::CGameHost& RetGameHost();
    static script::CQuarrelHost& RetQuarrelHost();
    static script::CGameTextHost& RetGameTextHost();         // dynamic text tokens
    // The game's 3D render camera (strategic view); null when headless.
    static XBJam::CCamera* RetGameRenderCamera();

    // Plays a cue on the UI sound bank (the game's PlaySound(name) calls).
    static int PlaySound(std::string_view cue);
    // KEEP(volume): the player's volumes. Music is the XACT category "Music", with the jingles;
    // everything else counts as an effect.
    static void SetSoundVolumes(const XBJam::SSoundVolumes& volumes);

    // ---- levels ----------------------------------------------------------
    // Loads Levels/<name>.json: builds the CGame map (game/EngineData.h) and,
    // with a render manager, the 3D scene with the level's strategic camera
    // from GameCameraData. With `assemble` the territories start hidden and
    // empty, for Ceremony_LevelAssemble (Game.AddTerritory reveals them,
    // Game.AddLittlePerson fills them). Returns false if the level cannot be read.
    // `positions` gives each of the level's starting positions to a player (0x82139238).
    // Only what the rules need of a level.
    static bool LoadLevelData(std::string_view name, game::SLevelData& data);
    static bool LoadLevel(std::string_view name, bool assemble = false, const std::vector<int>& positions = {});
    // DECOMP-66: the challenge, showdown or domination level the next
    // LoadLevel plays (CGame::SetChallenge before Create, with the
    // ChallengeLevelData). iType < 0 clears it. One LoadLevel uses it.
    static void SetNextChallenge(int iType, int iLevelId);
    // 0x82139730: how many more people than the level says the next one starts with on each territory
    // (never fewer than 2 or more than 8). One fewer in the tutorial.
    static void SetNextStartingPeople(int iMore);
    // For the next LoadLevel: what the units look like comes from this number, unless it is 0.
    static void SetNextLooks(std::uint32_t looks);
    // Starts a global Lua function as a script thread (CLuaManager::StartThread
    // 0x82219668), e.g. "Ceremony_LevelAssemble". Returns the thread id or -1.
    static int StartScriptThread(std::string_view function);
    static game::CGame* RetGame();
    static const engine::data::Level* RetLevel();
    static CLevelView* RetLevelView();
    // Level view (DECOMP-60): the map camera and the little people; null
    // until a level is loaded with a render manager.
    static CGameCamera* RetGameCamera();
    static CLittlePeopleView* RetLittlePeople();
};

}  // namespace app
