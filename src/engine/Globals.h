#pragma once
// CGlobals: the game's static singletons (CGlobals::Init 0x821a3750,
// CGlobals::Update 0x821a7ed8). Accessors are one-line getters at
// 0x821a2168 ... 0x821a22d8 reading globals 0x8284b5xx-0x8284b6xx.
//
// Init order (0x821a3750):
//   1. QueryPerformanceFrequency/Counter for the "CGlobals::Init time" log
//   2. ISystem::CreateSystem({"Audio/quarrel.xgs", true, 0x200,
//                              "Models/Textures/Transparency.txt"})  -> 0x8284b654
//   3. register the Lua binding tables (Game, Quarrel, AIData, GameText,
//      AmbientEffectManager, Script object, EntityManager 0x82162920, ...)
//   4. create the game singletons: random (0x8284b628), AIData (0x8284b61c),
//      AvatarCameraData (0x8284b618), ChallengeData (0x8284b610),
//      TactileFeedback (0x8284b604), CGameNetwork (0x8284b5fc),
//      0x8284b5f8 (0x38 bytes, 0x821c4f58), CEntityManager (0x8284b5f4),
//      front-end/menu state (0x8284b624, 0x1e0 bytes)
//   5. reset flags, remember the main thread id (0x8284b708)
//
// Update order (0x821a7ed8), every frame from AppClass::Update:
//   lazily created helper (0x8284b5e0) Update, CStorage update (0x8284b60c),
//   TactileFeedback, 0x8284b5f8 update, CGameNetwork update,
//   CEntityManager::Update, CInfoBar::Update, CAvatar updates (4 players and
//   front-end avatars), ambient/colour animation, 0x821d32f0, 0x82138bb0,
//   0x821707b0.
// Squabble keeps the engine-owned part (system, entity manager) and exposes
// the game-owned steps as hooks the game lane (DECOMP-25) fills in.
#include <functional>
#include <memory>

#include "engine/EntityManager.h"
#include "engine/System.h"

class CGlobals {
public:
    struct Hooks {
        // Step 3: register the Lua binding tables (script lane, DECOMP-24).
        std::function<void()> registerLuaBindings;
        // Step 4: create the game singletons (game lane, DECOMP-25).
        std::function<void()> createGameObjects;
        std::function<void()> destroyGameObjects;
        // Everything CGlobals::Update runs before / after CEntityManager::Update.
        std::function<void(float)> updateBeforeEntities;
        std::function<void(float)> updateAfterEntities;
    };

    static Hooks& RetHooks();

    // 0x821a3750. Creates the system (with ISystem::Factories()) and the
    // engine singletons. Returns false if already initialised.
    static bool Init(const XBJam::SSystemDesc& desc = {});
    // 0x821a7ed8
    static void Update(float dt);
    // Squabble addition: tear down in reverse order.
    static void Shutdown();

    static bool RetInitialised();             // 0x8284b696
    static XBJam::ISystem* RetSystem();       // 0x821a2168
    static CEntityManager* RetEntityManager(); // 0x821a22b8
};
