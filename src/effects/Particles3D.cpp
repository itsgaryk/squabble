#include "effects/Particles3D.h"

#include <cmath>

namespace effects {
namespace {
float Rand(float range) { return Random().RandFloat(range); }
} // namespace

// The blend state the original's particle pass used has not been read (it
// belongs to the renderer): flames and sparkles are added, smoke is blended.
// 0x82168778
CParticleEffect::CParticleEffect(int type, Vec3 source, const char* texture, int max, XBJam::EBlendMode blend)
    : CEffect3D(type, source, Context().renderer->CreateParticles3D(nullptr, Texture(texture)), false),
      miMax(max) {
    mpParticles = static_cast<XBJam::CParticles3D*>(mpObject);
    mpParticles->SetBlendMode(blend);
}

CParticleEffect::~CParticleEffect() { mpRenderer->DestroyParticles3D(mpParticles); }

void CParticleEffect::AddToRenderTree(bool) {
    CheckExists();
    if (Context().tree3D) Context().tree3D->AddRenderObject(mpParticles);
}

CParticleEffect::SRecord* CParticleEffect::Add() {
    CheckExists();
    if (RetNumParticles() >= miMax) return nullptr;
    mParticles.emplace_back();
    return &mParticles.back();
}

bool CParticleEffect::Update(float dt) {
    CheckExists();
    for (std::size_t i = 0; i < mParticles.size();) {
        if (Step(mParticles[i], dt)) {
            ++i;
        } else {
            mParticles[i] = mParticles.back();
            mParticles.pop_back();
        }
    }
    Publish();
    return true;
}

void CParticleEffect::Publish() {
    mpParticles->Clear();
    for (const SRecord& r : mParticles) {
        XBJam::SParticle p;
        p.position = r.position;
        p.colour = p.colourEnd = r.colour;
        p.size = p.sizeEnd = r.size;
        mpParticles->Emit(p);
    }
}

// -------------------------------------------------------------------- smoke

CSmokeParticles::CSmokeParticles(Vec3 source)
    : CParticleEffect(kSmokeSystem, source, "Particles/Smoke.png", 20, XBJam::EBlendMode::Alpha) {}

// 0x821691e8
void CSmokeParticles::Emit(float scale) {
    SRecord* r = Add();
    if (!r) return;
    const float s = scale * 1.4f;
    const float x = Rand(10.0f) - 5.0f;
    const float z = Rand(10.0f) - 5.0f;
    r->position = Source() + Vec3{x, 0.0f, z} * s;
    r->velocity = Vec3{x * 0.001f + 0.04f, 0.2f, z * 0.001f} * s;
    r->grow = s;
    r->alpha = Rand(0.2f) + 0.8f;
}

// 0x82169488
bool CSmokeParticles::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 5.0f) return false;
    const float step = dt * 60.0f;
    if (r.age >= 1.0f) {
        r.size += r.grow * step * 0.05f;
        r.position = r.position + r.velocity * step;
    } else {
        r.size += r.grow * step * 0.2f;
        r.position = r.position + r.velocity * (r.age * step);
    }
    const float fade = r.age >= 3.5f ? 1.0f - (r.age - 3.5f) * 0.6666667f : 1.0f;
    r.colour = {1, 1, 1, r.alpha * fade};
    return true;
}

// -------------------------------------------------------------------- fire

CFireParticles::CFireParticles(Vec3 source)
    : CParticleEffect(kFireSystem, source, "Particles/FireFlame.png", 20, XBJam::EBlendMode::Additive) {}

// 0x82165230
void CFireParticles::Emit(float scale) {
    SRecord* r = Add();
    if (!r) return;
    const float v = (Rand(0.5f) + 0.5f) * scale * 2.0f;
    r->size = v * 2.0f;
    const float x = Rand(1.5f) - 0.75f;
    const float z = Rand(1.5f) - 0.75f;
    r->position = Source() + Vec3{x, 1.5f, z} * v;
    r->colour = {0.6f, 0.6f, 0.6f, 0.0f};
    r->velocity = Vec3{0.0f, 0.4f, 0.0f} * v;
    r->grow = v;
}

// 0x821653f8
bool CFireParticles::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 0.25f) return false;
    r.position = r.position + r.velocity * (dt * 60.0f);
    const float a = r.age >= 0.16666667f ? 1.0f - (r.age - 0.16666667f) * 12.0f : 1.0f;
    r.size = r.grow * a * 2.0f;
    r.colour = {1, 1, 1, a};
    return true;
}

// -------------------------------------------------------------------- poof

CPoofParticles::CPoofParticles(Vec3 source)
    : CParticleEffect(kPoofSystem, source, "Particles/Poof.png", 20, XBJam::EBlendMode::Alpha) {}

// 0x82166558
void CPoofParticles::Emit(float scale) {
    SRecord* r = Add();
    if (!r) return;
    const float v = (Rand(0.5f) + 0.5f) * scale;
    r->size = 0.0f;
    const float x = Rand(3.5f) - 1.5f;
    const float z = Rand(3.5f) - 1.5f;
    r->position = Source() + Vec3{x, 1.5f, z} * v;
    r->colour = {0.6f, 0.6f, 0.6f, 0.0f};
    r->velocity = Vec3{0.0f, 0.2f, 0.0f} * v;
    r->grow = v;
}

// 0x82166710
bool CPoofParticles::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 1.3333334f) return false;
    r.position = r.position + r.velocity * (dt * 60.0f);
    float f = 1.0f;
    float fade = 1.0f;
    if (r.age < 0.33333334f) {
        f = fade = r.age * 3.0f;
    } else if (r.age >= 0.66666669f) {
        fade = 1.0f - (r.age - 0.66666669f) * 1.5f;
    }
    r.size = r.grow * f * 6.0f;
    r.colour = {0.6f, 0.6f, 0.6f, fade * 0.6f};
    return true;
}

// ----------------------------------------------------------------- sparkles

CSparkleParticles::CSparkleParticles(Vec3 source)
    : CParticleEffect(kSparkleSystem, source, "Particles/WaterSparkle.png", 100, XBJam::EBlendMode::Additive) {}

// 0x8216abe0
void CSparkleParticles::Emit(Vec3 position) {
    SRecord* r = Add();
    if (!r) return;
    r->position = position;
    r->size = 0.0f;
}

// 0x8216acb0
bool CSparkleParticles::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 0.25f) return false;
    r.size = std::sin(r.age * 4.0f * 3.142857f) * 20.0f;
    return true;
}

} // namespace effects
