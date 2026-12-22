#include "effects/Ambient.h"
#include "effects/Props.h"

#include <algorithm>
#include <cmath>

namespace effects {
namespace {

float Rand(float range) { return Random().RandFloat(range); }

constexpr float kTwoPi = 6.2857f;

// The map camera's quarrel shots.
bool IsQuarrelView(int cameraState) {
    switch (cameraState) {
        case 9: case 12: case 13: case 14: case 15: case 18: return true;
        default: return false;
    }
}

} // namespace

// ------------------------------------------------------------- emitter

CParticleEmitter::CParticleEmitter(int type, Vec3 position, float size)
    : miType(type), mvPosition(position), mfSize(size) {
    if (type == 0) {
        mfPeriod = 3.0f;
    } else if (type == 1) {
        mfPeriod = 0.5f;
        mpSmoke = std::make_unique<CSmokeParticles>(position);
    } else {
        mfPeriod = 0.05f;
        mpFlame = std::make_unique<CFlameBeam>(size, position);
        mpSmoke = std::make_unique<CPoofParticles>(position);
        mpFire = std::make_unique<CFireParticles>(position);
    }
    mfTime = Rand(mfPeriod);
}

CParticleEmitter::~CParticleEmitter() = default;

void CParticleEmitter::AddToRenderTree() {
    if (mpFlame) mpFlame->AddToRenderTree(true);
    if (mpSmoke) mpSmoke->AddToRenderTree(true);
    if (mpFire) mpFire->AddToRenderTree(true);
}

void CParticleEmitter::Update(float dt) {
    mfTime += dt;
    while (mfTime > mfPeriod) {
        if (miType == 0) {
            if (GameCreated()) return; // no more lava once there has been a match
            // Every level's fire pit points straight up (rotation -180, 0, 0).
            const float a = Rand(kTwoPi);
            const Vec3 velocity = Vec3{std::cos(a) * 0.25f, 4.0f, std::sin(a) * 0.25f} * mfSize;
            Spawn<CFireball>(mfSize, mvPosition, velocity, false);
            PlayCue("Fireball_Launched");
            if (Context().setVolume) Context().setVolume("Fireball_Launched", 35.0f);
            mfTime -= Rand(mfPeriod * 0.5f); // the next one waits a little longer
        } else if (miType == 1) {
            static_cast<CSmokeParticles*>(mpSmoke.get())->Emit(mfSize);
        } else {
            mpFire->Emit(mfSize);
        }
        mfTime -= mfPeriod;
    }
    if (miType == 2) {
        mfPuffTime += dt;
        while (mfPuffTime > 0.1f) {
            static_cast<CPoofParticles*>(mpSmoke.get())->Emit(mfSize);
            mfPuffTime -= 0.1f;
        }
    }
    if (mpFlame) mpFlame->Update(dt);
    if (mpSmoke) mpSmoke->Update(dt);
    if (mpFire) mpFire->Update(dt);
}

// ------------------------------------------------------------- manager

CAmbientEffects::CAmbientEffects() : mfFireworkDelay(Rand(0.4f) + 0.1f) {}

CAmbientEffects::~CAmbientEffects() { Reset(); }

void CAmbientEffects::AddParticleEmitter(int type, Vec3 position, float scale) {
    if (type < 0 || type > 2 || !Installed()) return;
    mEmitters.push_back(std::make_unique<CParticleEmitter>(type, position, scale * 3.0f));
    mEmitters.back()->AddToRenderTree();
}

// 0x82171fc0
void CAmbientEffects::Reset() {
    mEmitters.clear();
    for (int i = 0; i < kEffects; ++i) {
        if (!mbEnabled[i]) continue;
        EnableEffect(i, false);
        if (i == 0 && Installed()) FadeLightShafts();
    }
    mpRainbow = nullptr;
}

void CAmbientEffects::EnableEffect(int effect, bool enable) {
    if (effect < 0 || effect >= kEffects) return;
    mbEnabled[effect] = enable;
    mfTime[effect] = 0.0f;
    if (effect == 1) {
        mpSparkles.reset();
        if (enable && Installed()) {
            mpSparkles = std::make_unique<CSparkleParticles>(Vec3{0.0f, -999.0f, 0.0f});
            mpSparkles->AddToRenderTree(true);
        }
    }
    mfFountain = 0.0f;
}

void CAmbientEffects::SetParameter(int effect, int parameter, float value) {
    if (effect < 0 || effect >= kEffects || parameter < 0 || parameter >= kParameters) return;
    mfParameters[effect][parameter] = value;
}

float CAmbientEffects::RetParameter(int effect, int parameter) const {
    if (effect < 0 || effect >= kEffects || parameter < 0 || parameter >= kParameters) return 0.0f;
    return mfParameters[effect][parameter];
}

bool CAmbientEffects::RetEnabled(int effect) const {
    return effect >= 0 && effect < kEffects && mbEnabled[effect];
}

void CAmbientEffects::Update(float dt, int cameraState, bool matchStarting) {
    if (!Installed()) return;
    CFlyingLetter::CountDownPopups(dt);
    const bool quarrel = IsQuarrelView(cameraState);
    const bool changed = quarrel != mbQuarrelView;
    mbQuarrelView = quarrel;
    for (int i = 0; i < kEffects; ++i) {
        if (!mbEnabled[i]) continue;
        if (changed && i == 0) FadeLightShafts();
        mfTime[i] += dt;
        switch (i) {
            case 0:
                if (matchStarting) mfTime[0] = 0.0f;
                else UpdateLightShafts();
                break;
            case 1: UpdateSparkles(dt); break;
            case 2: UpdateFountain(dt); break;
            default: UpdateFireworks(); break;
        }
    }
    for (auto& e : mEmitters) e->Update(dt);
}

void CAmbientEffects::UpdateLightShafts() {
    if (mfTime[0] <= 0.2f) return;
    mfTime[0] -= 0.2f;
    const SCamera camera = Camera();
    float length = 20.0f;
    float width = 3.0f;
    Vec3 at;
    if (mbQuarrelView) {
        at = camera.target + Vec3{Rand(30.0f) - 15.0f, 0.0f, Rand(30.0f) - 15.0f};
    } else {
        const Vec3 d = camera.position - camera.target;
        length = std::clamp(std::sqrt(d.x * d.x + d.z * d.z), 180.0f, 400.0f);
        width = length * 0.1f;
        at = {Rand(length) - length * 0.5f, 0.0f, Rand(length) - length * 0.5f};
        // None between a high camera and the map along the light.
        if (std::fabs(std::atan2(-0.4f, 0.4f) - std::atan2(d.x, d.z)) < 0.6f && d.y > 400.0f) return;
    }
    Spawn<CLightRay>(length, width, at, true);
}

void CAmbientEffects::FadeLightShafts() {
    for (CEntity3D* e : Context().entities->RetEntities3D())
        if (e->RetType() == kLightRay) static_cast<CLightRay*>(e)->FadeOut();
}

void CAmbientEffects::UpdateSparkles(float dt) {
    const float inner = mfParameters[1][0];
    const float outer = mfParameters[1][1];
    const float height = mfParameters[1][2];
    const float period = mfParameters[1][3];
    if (!mpSparkles) return;
    while (period > 0.0f && mfTime[1] > period) {
        const float a = Rand(kTwoPi);
        const float r = (1.0f - std::sin(Rand(1.5714285f))) * (outer - inner) + inner;
        mpSparkles->Emit({std::cos(a) * r, height, std::sin(a) * r});
        mfTime[1] -= period;
    }
    mpSparkles->Update(dt);
}

void CAmbientEffects::UpdateFountain(float dt) {
    const float target = mfParameters[2][0];
    const Vec3 at{mfParameters[2][1], mfParameters[2][2], mfParameters[2][3]};
    while (mfTime[2] > 1.0f / 60.0f) {
        if (mfFountain > 0.0f) {
            Spawn<CFountainStreak>(mfFountain * 0.01f, at);
            Spawn<CDroplet>(mfFountain * 0.01f, at);
        }
        mfTime[2] -= 1.0f / 60.0f;
    }
    if (mfFountain < target)
        mfFountain = std::min(mfFountain + dt * 360.0f, target);
    else
        mfFountain = std::max(mfFountain - dt * 360.0f, target);
}

void CAmbientEffects::UpdateFireworks() {
    if (mfTime[3] < mfFireworkDelay) return;
    mfTime[3] = 0.0f;
    const SCamera camera = Camera();
    const Vec3 offset{Rand(150.0f) - 75.0f, Rand(50.0f) + 30.0f, Rand(150.0f) - 75.0f};
    const Vec3 at = offset + (camera.position - camera.target) * 0.25f;
    Spawn<CFireworkFlash>(2.0f, at, 4);
    for (int i = 0; i < 40; ++i) Spawn<CFireworkSpark>(1.0f, at, 4);
    PlayCue("Firework");
    mfFireworkDelay = Rand(0.3f) + 0.2f;
}

void CAmbientEffects::GenerateRandomFireball() {
    if (!Installed()) return;
    const float a = Rand(kTwoPi);
    const Vec3 from{std::cos(a) * 120.0f, 0.0f, std::sin(a) * 120.0f};
    // (0, 6, 0) tipped by -0.5 about x and turned to face across the circle.
    const float out = 6.0f * std::sin(-0.5f);
    const Vec3 velocity = Vec3{out * std::cos(a), 6.0f * std::cos(-0.5f), out * std::sin(a)} * 0.8f;
    Spawn<CFireball>(0.8f, from, velocity, true);
    PlayCue("Fireball_Launched");
}

void CAmbientEffects::GenerateRainbow(bool twinkles) {
    if (!Installed()) return;
    mpRainbow = Spawn<CRainbow>(XBJam::Vec2{640.0f, 390.0f}, 0x74, twinkles);
}

CRainbow* CAmbientEffects::Rainbow() {
    if (!mpRainbow || !Installed()) return nullptr;
    for (const auto* list : {&Context().entities->RetEntities(), &Context().entities->RetNewEntities()})
        if (std::find(list->begin(), list->end(), mpRainbow) != list->end()) return mpRainbow;
    mpRainbow = nullptr;
    return nullptr;
}

// With no rainbow left to wait for, the script carries on.
bool CAmbientEffects::WaitRainbow() {
    CRainbow* rainbow = Rainbow();
    if (!rainbow) return true;
    if (!rainbow->RetFinished()) return false;
    Context().entities->RemoveEntity(rainbow, true);
    mpRainbow = nullptr;
    return true;
}

void CAmbientEffects::StopRainbow() {
    if (CRainbow* rainbow = Rainbow()) rainbow->Stop();
}

// ------------------------------------------------------------- script table

void CAmbientEffectManagerHost::EnableEffect(int effect, bool enable) { mEffects.EnableEffect(effect, enable); }
void CAmbientEffectManagerHost::GenerateRandomFireball() { mEffects.GenerateRandomFireball(); }
void CAmbientEffectManagerHost::GenerateRainbow(bool flag) { mEffects.GenerateRainbow(flag); }
bool CAmbientEffectManagerHost::WaitRainbow() { return mEffects.WaitRainbow(); }
void CAmbientEffectManagerHost::StopRainbow() { mEffects.StopRainbow(); }
void CAmbientEffectManagerHost::SetEffectParameter(int effect, int parameter, float value) {
    mEffects.SetParameter(effect, parameter, value);
}

} // namespace effects
