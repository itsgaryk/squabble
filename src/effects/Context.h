#pragma once
// What the game's effect entities reach through globals in the original: the
// render manager and its two trees (0x821a2168, 0x821f35d8, 0x821f35e8), the
// entity manager (0x821a22b8), the sound bank (0x821a21c8), the game camera
// (CGame +0x24, 0x821a22d8) and the random number generator (0x821a21e8).
// The application installs one context; the effects are spawned with plain
// calls, the way the game's own code made them.
#include <array>
#include <functional>
#include <string>
#include <string_view>

#include "engine/EntityManager.h"
#include "engine/Random.h"
#include "render/RenderManager.h"

namespace effects {

// The parts of the game camera the effects read.
struct SCamera {
    XBJam::Vec3 position{0, 100, -200}; // +0x78
    XBJam::Vec3 target{0, 0, 0};        // +0x84
    XBJam::Vec3 right{1, 0, 0};         // +0x90
};

struct SContext {
    XBJam::CRenderManager* renderer = nullptr;
    XBJam::CRenderTree3D* tree3D = nullptr;
    XBJam::CRenderTree* tree2D = nullptr;
    CEntityManager* entities = nullptr;
    std::function<void(std::string_view)> playSound;
    std::function<void(std::string_view, float)> setVolume;  // a cue's "Volume", 0..100
    std::function<SCamera()> camera;
};

void Install(SContext context);
// Forgets the pointers. Effects still alive must have been deleted first (the
// entity manager owns them).
void Uninstall();
bool Installed();
SContext& Context();

XBJam::CRandom& Random();
void PlayCue(std::string_view cue);
SCamera Camera();
// "Textures/<pack>.xbjampack" or "Particles/<name>.png"; null when missing.
XBJam::CTexture* Texture(const char* name);

// 0x8284b6a0: set by the quarrel while its effects may run (0x821dd200 sets
// it, 0x821dda78 clears it). Some effects end as soon as it is cleared.
bool QuarrelEffectsRunning();
void SetQuarrelEffectsRunning(bool running);

// 0x8284b650: the pointer to the game object, set when the first match is made
// and never cleared (0x8218bbe8). The levels' fire pits stop throwing lava
// once it is set.
bool GameCreated();
void SetGameCreated(bool created = true);

// Player colours in turn order, then white (the tables filled by the static
// initialisers: red, blue, yellow, green).
XBJam::Colour PlayerColour(int owner);

// Creates an effect and gives it to the entity manager, which updates it and
// deletes it when its Update returns false.
template <class T, class... TArgs> T* Spawn(TArgs&&... args) {
    T* effect = new T(std::forward<TArgs>(args)...);
    Context().entities->AddEntity(effect);
    return effect;
}

namespace textures {
inline constexpr const char* kEffects = "Textures/Effects.xbjampack";
inline constexpr const char* kBillboards = "Textures/MiscBillboards.xbjampack";
inline constexpr const char* kCards = "Textures/Cards.xbjampack";
inline constexpr const char* kGeneral = "Textures/General.xbjampack";
inline constexpr const char* kHud = "Textures/HUD.xbjampack";
inline constexpr const char* kBubbles = "Textures/Bubbles.xbjampack";
} // namespace textures

} // namespace effects
