#pragma once
// The game's 2D effects: CEntity sprites in the 2D tree (base 0x8216ec58,
// released by 0x8216ed08).
#include <vector>

#include "effects/Context.h"
#include "engine/Entity.h"

namespace effects {

enum E2DEffectType { kRainbowSparkle = 3, kRainbow = 0xc, kRainbowFrontSparkle = 0xd };

// 0x8216ec58: one centred image (the render manager's sprites default to
// centre alignment) at a depth; larger is further back.
class CSpriteEffect : public CEntity {
public:
    ~CSpriteEffect() override;
    XBJam::CSprite& Sprite() { return *mpSprite; }

protected:
    CSpriteEffect(int type, XBJam::Vec2 position, const char* pack, int frame, int depth);
    XBJam::CSprite* mpSprite = nullptr;
    XBJam::CRenderManager* mpRenderer = nullptr;

private:
    CSpriteEffect(int type, XBJam::Vec2 position, XBJam::CRenderManager* renderer, XBJam::CSprite* sprite,
                  int depth);
};

// 0x8216ea08: a rainbow-coloured sparkle that grows and shrinks once.
// `colour` 0-6 picks from the rainbow tables (0x82847f04).
class CRainbowSparkle final : public CSpriteEffect {
public:
    CRainbowSparkle(float scale, XBJam::Vec2 position, int depth, int colour);
    bool Update(float dt) override; // 0x8216eb60

private:
    float mfScale;
    float mfSpin;
    float mfTime = 0.0f;
};

// 0x8216d868: the same, pulsing once a second until its rainbow removes it.
class CRainbowTwinkle final : public CSpriteEffect {
public:
    CRainbowTwinkle(float scale, XBJam::Vec2 position, int depth, int colour);
    bool Update(float dt) override; // 0x8216da30
    void SetOpacity(float alpha);   // 0x8216d970

private:
    float mfScale;
    float mfSpin;
    float mfTime;
};

// 0x8216d1f0: the rainbow of AmbientEffectManager.GenerateRainbow. It opens
// over a second with sparkles running along it, stays, and closes again when
// Stop() is called; RetFinished() turns true once it has closed.
class CRainbow final : public CSpriteEffect {
public:
    CRainbow(XBJam::Vec2 position, int depth, bool twinkles);
    ~CRainbow() override; // 0x8216d318
    bool Update(float dt) override; // 0x8216d410
    void Stop();                    // 0x8216d0e0
    bool RetFinished() const;       // 0x8216d120

private:
    void UpdateWedge();                  // 0x8216d150
    void SetWedge(float start, float end); // 0x821c8710
    // A point on the arc at `angle` for a random colour band.
    void RandomBand(float angle, XBJam::Vec2* position, int* colour);

    XBJam::CSprite* mpWedge = nullptr;
    std::vector<CRainbowTwinkle*> mTwinkles;
    bool mbTwinkles;
    bool mbStopping = false;
    bool mbFinished = false;
    float mfTime = 0.0f;
    float mfSparkleTime = 0.0f;
    float mfTwinkleTime = 0.0f;
};

} // namespace effects
