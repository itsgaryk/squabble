#pragma once
// CAmbientEffectManager (..\Source\CAmbientEffectManager.cpp, constructor
// 0x82173000): the level's particle emitters and the four ambient effects the
// map scripts switch on (AmbientEffectManager.EnableEffect):
//   0 shafts of light, 1 sparkles on the water, 2 the fountain, 3 fireworks.
// Each effect has ten float parameters (SetEffectParameter):
//   effect 1: inner radius, outer radius, height, seconds between sparkles
//   effect 2: strength, then the fountain's x, y, z
#include <array>
#include <memory>
#include <vector>

#include "effects/Effects2D.h"
#include "effects/Effects3D.h"
#include "effects/Particles3D.h"
#include "script/hosts/IAmbientEffectManagerHost.h"

namespace effects {

// 0x821c8038: an <Object ModelName="Particle"> of a level. Type 0 throws lava
// fireballs, 1 smokes, 2 burns (a standing flame, fire and smoke puffs).
class CParticleEmitter {
public:
    // `size` is three times the object's scale.
    CParticleEmitter(int type, Vec3 position, float size);
    ~CParticleEmitter(); // 0x821c81f8
    CParticleEmitter(const CParticleEmitter&) = delete;
    CParticleEmitter& operator=(const CParticleEmitter&) = delete;

    void AddToRenderTree(); // 0x821c8290
    void Update(float dt);  // 0x821c8378

    int RetType() const { return miType; }
    const CParticleEffect* RetSmoke() const { return mpSmoke.get(); }
    const CParticleEffect* RetFire() const { return mpFire.get(); }

private:
    int miType;
    Vec3 mvPosition;
    float mfSize;
    float mfTime;
    float mfPeriod;
    float mfPuffTime = 0.0f;
    std::unique_ptr<CFlameBeam> mpFlame;
    std::unique_ptr<CParticleEffect> mpSmoke; // smoke (type 1) or puffs (type 2)
    std::unique_ptr<CFireParticles> mpFire;
};

class CAmbientEffects {
public:
    static constexpr int kEffects = 4;
    static constexpr int kParameters = 10;

    CAmbientEffects();
    ~CAmbientEffects(); // 0x821732a0
    CAmbientEffects(const CAmbientEffects&) = delete;
    CAmbientEffects& operator=(const CAmbientEffects&) = delete;

    // 0x82172f38. `type` 0-2; `scale` is the level object's scale. The emitter's
    // flame and particles join the 3D tree (0x82171fc0).
    void AddParticleEmitter(int type, Vec3 position, float scale);
    // 0x821730d0: drops the emitters and switches every effect off.
    void Reset();
    // 0x82172870. `cameraState` is the map camera's state: during the quarrel
    // shots the shafts of light are smaller and stay by the point looked at.
    // None start during the start of a match (game states WaitForGameStart,
    // StartGame and WhoGoesFirst): `matchStarting`.
    void Update(float dt, int cameraState, bool matchStarting = false);
    void EnableEffect(int effect, bool enable);                  // 0x82171a28
    void SetParameter(int effect, int parameter, float value);   // 0x82171b18
    float RetParameter(int effect, int parameter) const;
    bool RetEnabled(int effect) const;
    void GenerateRandomFireball();                               // 0x82172b78
    void GenerateRainbow(bool twinkles);                         // 0x82171cd8
    bool WaitRainbow();                                          // 0x82171d88
    void StopRainbow();                                          // 0x82171e00

    int RetNumEmitters() const { return static_cast<int>(mEmitters.size()); }

private:
    void UpdateLightShafts();      // 0x82172048
    void FadeLightShafts();        // 0x821722f0
    void UpdateSparkles(float dt); // 0x82172370
    void UpdateFountain(float dt); // 0x82171b38
    void UpdateFireworks();        // 0x82172478
    // The rainbow, if the entity manager still has it.
    CRainbow* Rainbow();

    std::array<bool, kEffects> mbEnabled{};                                   // +0x04
    std::array<float, kEffects> mfTime{};                                     // +0x08
    std::array<std::array<float, kParameters>, kEffects> mfParameters{};      // +0x18
    std::vector<std::unique_ptr<CParticleEmitter>> mEmitters;                 // +0xb8
    bool mbQuarrelView = false;                                               // +0xd8
    float mfFireworkDelay;                                                    // +0xdc
    float mfFountain = 0.0f;                                                  // +0xe0
    std::unique_ptr<CSparkleParticles> mpSparkles;                            // +0xe8
    CRainbow* mpRainbow = nullptr;                                            // 0x82848030
};

// The Lua table "AmbientEffectManager" (0x827e3cbc).
class CAmbientEffectManagerHost final : public script::IAmbientEffectManagerHost {
public:
    explicit CAmbientEffectManagerHost(CAmbientEffects& effects) : mEffects(effects) {}

    void EnableEffect(int effect, bool enable) override;                        // 0x82172658
    void GenerateRandomFireball() override;                                     // 0x82172b78
    void GenerateRainbow(bool flag) override;                                   // 0x82171cd8
    bool WaitRainbow() override;                                                // 0x82171d88
    void StopRainbow() override;                                                // 0x82171e00
    void SetEffectParameter(int effect, int parameter, float value) override;   // 0x821726c8

private:
    CAmbientEffects& mEffects;
};

} // namespace effects
