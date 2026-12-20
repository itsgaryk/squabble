#pragma once
// Particle data shared by XBJam::CParticles (2D, CRenderManager::DestroyParticles
// 0x821fd3d0) and XBJam::CParticles3D (DestroyParticles3D 0x821fda18).
//
// The original fed point sprites to the DefaultParticle / DefaultParticle2D
// techniques (vertex format 6: position, colour, float2 scale; the 3D vertex
// shader divides the point size by view depth). Point-sprite size limits differ
// between GL implementations, so particles here are expanded to camera-facing
// quads on the CPU, which looks the same and works everywhere.
#include <vector>

#include "render/RenderMath.h"

namespace XBJam {

struct SParticle {
    Vec3 position;
    Vec3 velocity;
    Colour colour{1, 1, 1, 1};
    Colour colourEnd{1, 1, 1, 0};
    float size = 16.0f;
    float sizeEnd = 16.0f;
    float rotation = 0.0f;
    float spin = 0.0f;
    float age = 0.0f;
    float life = 1.0f;
    int frame = 0; // image in the particle texture
};

class CParticleSystem {
public:
    void Emit(const SParticle& p) { mParticles.push_back(p); }
    void SetGravity(Vec3 g) { mvGravity = g; }
    // Ages, moves and removes dead particles.
    void Update(float dt);
    void Clear() { mParticles.clear(); }
    size_t RetNumParticles() const { return mParticles.size(); }
    const std::vector<SParticle>& RetParticles() const { return mParticles; }
    // Interpolated colour and size of a live particle.
    static Colour CurrentColour(const SParticle& p);
    static float CurrentSize(const SParticle& p);

protected:
    std::vector<SParticle> mParticles;
    Vec3 mvGravity{0, 0, 0};
};

} // namespace XBJam
