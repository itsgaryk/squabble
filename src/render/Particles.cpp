#include "render/Particles.h"

#include <algorithm>

namespace XBJam {

void CParticleSystem::Update(float dt) {
    for (SParticle& p : mParticles) {
        p.age += dt;
        p.velocity = p.velocity + mvGravity * dt;
        p.position = p.position + p.velocity * dt;
        p.rotation += p.spin * dt;
    }
    mParticles.erase(std::remove_if(mParticles.begin(), mParticles.end(),
                                    [](const SParticle& p) { return p.age >= p.life; }),
                     mParticles.end());
}

Colour CParticleSystem::CurrentColour(const SParticle& p) {
    float t = p.life > 0 ? std::clamp(p.age / p.life, 0.0f, 1.0f) : 1.0f;
    return {Lerp(p.colour.x, p.colourEnd.x, t), Lerp(p.colour.y, p.colourEnd.y, t),
            Lerp(p.colour.z, p.colourEnd.z, t), Lerp(p.colour.w, p.colourEnd.w, t)};
}

float CParticleSystem::CurrentSize(const SParticle& p) {
    float t = p.life > 0 ? std::clamp(p.age / p.life, 0.0f, 1.0f) : 1.0f;
    return Lerp(p.size, p.sizeEnd, t);
}

} // namespace XBJam
