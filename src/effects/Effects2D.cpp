#include "effects/Effects2D.h"

#include <algorithm>
#include <cmath>

namespace effects {
namespace {

using XBJam::Colour;
using XBJam::Vec2;

constexpr float kPi = 3.1415927f;

float Rand(float range) { return Random().RandFloat(range); }

// 0x82847dc4 / 0x82847f04
Colour RainbowColour(int i) {
    static constexpr Colour kColours[] = {{1, 0, 0, 1},    {0, 0, 1, 1},     {1, 1, 0, 1},    {0, 1, 0, 1},
                                          {1, 0.5f, 0, 1}, {0.25f, 0, 1, 1}, {0.5f, 0, 1, 1}, {1, 1, 1, 1}};
    return kColours[std::clamp(i, 0, 7)];
}

// Scale of a sparkle's pulse: up over 1/8 s, back over the next.
float Pulse(float t) {
    if (t >= 0.25f) return 0.0f;
    return 1.0f - (t >= 0.125f ? std::sin((t - 0.125f) * 12.571428f) : std::cos(t * 12.571428f));
}

} // namespace

// ------------------------------------------------------------- base

CSpriteEffect::CSpriteEffect(int type, Vec2 position, const char* pack, int frame, int depth)
    : CSpriteEffect(type, position, Context().renderer,
                    Context().renderer->CreateSprite(nullptr, Texture(pack), frame), depth) {}

CSpriteEffect::CSpriteEffect(int type, Vec2 position, XBJam::CRenderManager* renderer, XBJam::CSprite* sprite,
                             int depth)
    : CEntity(type, position, sprite, true), mpSprite(sprite), mpRenderer(renderer) {
    mpSprite->SetAnchor({0.5f, 0.5f});
    mpSprite->SetDepth(depth);
}

// 0x8216ed08
CSpriteEffect::~CSpriteEffect() {
    RemoveFromRenderTree();
    mpRenderer->DestroySprite(mpSprite);
}

// ------------------------------------------------------------- sparkles

CRainbowSparkle::CRainbowSparkle(float scale, Vec2 position, int depth, int colour)
    : CSpriteEffect(kRainbowSparkle, position, textures::kGeneral, 0x28, depth) {
    mfScale = (Rand(0.5f) + 0.5f) * scale;
    mpSprite->SetScale({0.0f, 0.0f});
    mpSprite->SetColour(RainbowColour(colour));
    mfSpin = Rand(0.1f) + 0.1f;
    if (Random().RandInt(1) == 0) mfSpin = -mfSpin;
}

bool CRainbowSparkle::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.25f) return false;
    const float size = mfScale * Pulse(mfTime);
    mpSprite->SetScale({size, size});
    mpSprite->SetRotation(mpSprite->RetRotation() + mfSpin * dt * 60.0f);
    return true;
}

CRainbowTwinkle::CRainbowTwinkle(float scale, Vec2 position, int depth, int colour)
    : CSpriteEffect(kRainbowFrontSparkle, position, textures::kGeneral, 0x28, depth) {
    mfScale = (Rand(0.5f) + 0.5f) * scale;
    mpSprite->SetScale({0.0f, 0.0f});
    mpSprite->SetColour(RainbowColour(colour));
    mfSpin = Rand(0.1f) + 0.1f;
    if (Random().RandInt(1) == 0) mfSpin = -mfSpin;
    mfTime = Rand(1.0f);
}

bool CRainbowTwinkle::Update(float dt) {
    CheckExists();
    if (RetKill()) return false;
    mfTime += dt;
    if (mfTime > 1.0f) mfTime -= 1.0f;
    const float size = mfScale * Pulse(mfTime);
    mpSprite->SetScale({size, size});
    mpSprite->SetRotation(mpSprite->RetRotation() + mfSpin * dt * 60.0f);
    return true;
}

void CRainbowTwinkle::SetOpacity(float alpha) {
    CheckExists();
    mpSprite->SetOpacity(alpha);
}

// ------------------------------------------------------------- rainbow

CRainbow::CRainbow(Vec2 position, int depth, bool twinkles)
    : CSpriteEffect(kRainbow, position, textures::kGeneral, 0xb2, depth), mbTwinkles(twinkles) {
    // 0x821c8868: a pie wedge of the rainbow image, pivoting at its bottom.
    mpWedge = mpRenderer->CreateSprite(Context().tree2D, Texture(textures::kGeneral), 0x2c);
    mpWedge->SetTechnique(XBJam::ETechnique::PieSlice);
    mpWedge->SetAnchor({0.5f, 1.0f});
    mpWedge->SetPosition(position);
    mpWedge->SetScale({2.5f, 2.5f});
    mpWedge->SetDepth(depth);
    UpdateWedge();
}

CRainbow::~CRainbow() {
    // Takes its twinkles with it. Only pointers are compared until one is known
    // to be alive: the manager may already have deleted them.
    CEntityManager* entities = Context().entities;
    for (CRainbowTwinkle* t : mTwinkles) {
        if (!entities) break;
        const auto& waiting = entities->RetNewEntities();
        if (std::find(waiting.begin(), waiting.end(), t) != waiting.end())
            t->Kill();
        else
            entities->RemoveEntity(t, true);
    }
    mpRenderer->DestroySprite(mpWedge);
}

void CRainbow::Stop() {
    CheckExists();
    mbStopping = true;
    mfTime = 0.0f;
}

bool CRainbow::RetFinished() const {
    CheckExists();
    return mbFinished;
}

// 0x821c8710
void CRainbow::SetWedge(float start, float end) {
    const float a1 = 1.5707964f - start;
    const float a2 = 1.5707964f - end;
    XBJam::ShaderConstants& k = mpWedge->Constants();
    k.ambientColour = {std::cos(a1), -std::sin(a1), std::cos(a2), -std::sin(a2)};
    const XBJam::CTexture* texture = mpWedge->RetTexture();
    const XBJam::STextureImage* im = texture ? texture->RetImage(mpWedge->RetFrame()) : nullptr;
    const float cx = im ? (im->u0 + im->u1) * 0.5f : 0.5f;
    const float cy = im ? im->v1 : 1.0f;
    k.userVec3 = {cx, cy, end - start <= kPi ? 0.0f : 1.0f, 0.0f};
}

// 0x8216d150
void CRainbow::UpdateWedge() {
    CheckExists();
    const float f = std::min(mfTime, 1.0f);
    if (!mbStopping)
        SetWedge(f * kPi - 1.5707964f, 4.712389f);
    else
        SetWedge(1.5707964f, f * kPi - 1.5707964f + 6.2831855f);
}

void CRainbow::RandomBand(float angle, Vec2* position, int* colour) {
    const float k = Rand(1.0f);
    *colour = std::min(static_cast<int>(k * 7.0f), 6);
    // 128 to 16 (0x827e3ba4..bb8): the outer and inner radius of the bands.
    const float radius = (112.0f - 26.0f * k) * mpWedge->RetScale().x;
    const Vec2 centre = mpWedge->RetPosition();
    *position = {centre.x + std::cos(angle) * radius, centre.y - std::sin(angle) * radius};
}

bool CRainbow::Update(float dt) {
    CheckExists();
    if (!mbStopping) {
        if (mfTime == 3.0f) return true;
        mfTime = std::min(mfTime + dt, 3.0f);
    } else {
        if (mfTime == 1.0f) return true;
        mfTime += dt;
        if (mfTime >= 1.0f) {
            mfTime = 1.0f;
            mbFinished = true;
        }
        for (CRainbowTwinkle* t : mTwinkles) t->SetOpacity(1.0f - mfTime);
    }
    UpdateWedge();
    if (mfTime >= 1.0f) return true;

    const int depth = mpWedge->RetDepth() - 1;
    const float angle = -(mfTime * 3.142857f - 3.142857f) - 0.05f;
    Vec2 at;
    int colour = 0;
    mfSparkleTime += dt;
    while (mfSparkleTime > 1.0f / 60.0f) {
        RandomBand(angle, &at, &colour);
        Spawn<CRainbowSparkle>(2.0f, at, depth, colour);
        mfSparkleTime -= 1.0f / 60.0f;
    }
    if (mbTwinkles) {
        mfTwinkleTime += dt;
        while (mfTwinkleTime > 1.0f / 30.0f) {  // 0x8216d410: one every 1/15 s
            RandomBand(angle, &at, &colour);
            mTwinkles.push_back(Spawn<CRainbowTwinkle>(1.0f, at, depth, colour));
            mfTwinkleTime -= 1.0f / 15.0f;
        }
    }
    return true;
}

} // namespace effects
