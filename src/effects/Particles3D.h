#pragma once
// The game's 3D particle effects (base constructor 0x82168778, destructor
// 0x82168830): a fixed number of point sprites the owner emits into. They are
// made outside the 3D tree; the owner calls AddToRenderTree (CEntity3D
// vtable[3]) and updates or registers them.
#include <vector>

#include "effects/Effect3D.h"

namespace effects {

class CParticleEffect : public CEffect3D {
public:
    ~CParticleEffect() override;
    void AddToRenderTree(bool transparent) override;
    bool Update(float dt) override;
    int RetNumParticles() const { return static_cast<int>(mParticles.size()); }
    int RetMaxParticles() const { return miMax; }
    const Vec3& Source() const { return mvPos; }

protected:
    struct SRecord {
        Vec3 position;
        Vec3 velocity;
        Colour colour{1, 1, 1, 1};
        float size = 0.0f;
        float age = 0.0f;
        float grow = 0.0f;
        float alpha = 1.0f;
    };

    CParticleEffect(int type, Vec3 source, const char* texture, int max, XBJam::EBlendMode blend);
    // The next free record, or null when the system is full.
    SRecord* Add();
    // Ages and moves one particle; false when it is dead.
    virtual bool Step(SRecord& particle, float dt) = 0;
    void Publish();

    XBJam::CParticles3D* mpParticles = nullptr;
    std::vector<SRecord> mParticles;
    int miMax;
};

// 0x82169388: chimney smoke. Emit 0x821691e8, update 0x82169488.
class CSmokeParticles final : public CParticleEffect {
public:
    explicit CSmokeParticles(Vec3 source);
    void Emit(float scale);

private:
    bool Step(SRecord& particle, float dt) override;
};

// 0x82165130: flames. Emit 0x82165230, update 0x821653f8.
class CFireParticles final : public CParticleEffect {
public:
    explicit CFireParticles(Vec3 source);
    void Emit(float scale);

private:
    bool Step(SRecord& particle, float dt) override;
};

// 0x82166458: the smoke puffs over a fire. Emit 0x82166558, update 0x82166710.
class CPoofParticles final : public CParticleEffect {
public:
    explicit CPoofParticles(Vec3 source);
    void Emit(float scale);

private:
    bool Step(SRecord& particle, float dt) override;
};

// 0x8216ab08: sparkles on water. Emit 0x8216abe0, update 0x8216acb0.
class CSparkleParticles final : public CParticleEffect {
public:
    explicit CSparkleParticles(Vec3 source);
    void Emit(Vec3 position);

private:
    bool Step(SRecord& particle, float dt) override;
};

} // namespace effects
