#include "effects/Effects2DMore.h"

#include <algorithm>
#include <cmath>

namespace effects {
namespace {

using XBJam::Colour;
using XBJam::Vec2;

constexpr float kTwoPi = 6.2831855f;

float Rand(float range) { return Random().RandFloat(range); }
int Sign() { return Random().RandInt(1) == 0 ? -1 : 1; }

Vec2 Sum(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
Vec2 Mul(Vec2 a, float s) { return {a.x * s, a.y * s}; }

// 0x82847e68: the rainbow's seven colours and white.
Colour TableColour(int i) {
    static constexpr Colour kColours[] = {{1, 0, 0, 1},    {0, 0, 1, 1},     {1, 1, 0, 1},    {0, 1, 0, 1},
                                          {1, 0.5f, 0, 1}, {0.25f, 0, 1, 1}, {0.5f, 0, 1, 1}, {1, 1, 1, 1}};
    return kColours[std::clamp(i, 0, 7)];
}

} // namespace

// ------------------------------------------------------------- sprays

// The blend state of the original's 2D particle pass has not been read (it
// belongs to the renderer): glints are added, the whisper cloud is blended.
CSprayEffect::CSprayEffect(int type, const char* texture, int max, int depth, XBJam::EBlendMode blend)
    : CSprayEffect(type, Context().renderer, Context().renderer->CreateParticles(nullptr, Texture(texture))) {
    miMax = max;
    mpParticles->SetBlendMode(blend);
    mpParticles->SetDepth(depth);
}

CSprayEffect::CSprayEffect(int type, XBJam::CRenderManager* renderer, XBJam::CParticles* particles)
    : CEntity(type, Vec2{0, 0}, particles, true), mpRenderer(renderer), mpParticles(particles), miMax(0) {}

CSprayEffect::~CSprayEffect() {
    RemoveFromRenderTree();
    mpRenderer->DestroyParticles(mpParticles);
}

CSprayEffect::SRecord* CSprayEffect::Add(Vec2 position) {
    CheckExists();
    if (RetNumParticles() >= miMax) return nullptr;
    mParticles.emplace_back();
    mParticles.back().position = position;
    return &mParticles.back();
}

bool CSprayEffect::Update(float dt) {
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
    return Alive();
}

void CSprayEffect::Publish() {
    mpParticles->Clear();
    for (const SRecord& r : mParticles) {
        XBJam::SParticle p;
        p.position = {r.position.x, r.position.y, 0.0f};
        p.colour = p.colourEnd = r.colour;
        p.size = p.sizeEnd = r.size;
        mpParticles->Emit(p);
    }
}

CSparkSpray::CSparkSpray(int depth)
    : CSprayEffect(10, "Particles/EffectSparkle.png", 20, depth, XBJam::EBlendMode::Additive) {}

// 0x8216be58
void CSparkSpray::Emit(Vec2 position, Vec2 direction, float size) {
    SRecord* r = Add(position);
    if (!r) return;
    r->size = r->base = (Rand(0.5f) + 0.5f) * size;
    r->age = Rand(1.0f / 3.0f);
    r->velocity = {direction.x * 30.0f, direction.y * 15.0f};
}

// 0x8216bf90
bool CSparkSpray::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 0.8333333f) return false;
    r.velocity = Mul(r.velocity, 0.25f);
    r.velocity.y += dt * 18.0f;
    r.position = Sum(r.position, Mul(r.velocity, dt * 60.0f));
    r.size = (1.0f - r.age * 1.2f) * r.base;
    return true;
}

CHitSpray::CHitSpray(int depth)
    : CSprayEffect(11, "Particles/HitEffect.png", 20, depth, XBJam::EBlendMode::Additive) {}

// 0x8216dc58
void CHitSpray::Emit(Vec2 position, Vec2 direction, float size) {
    SRecord* r = Add(position);
    if (!r) return;
    r->size = r->base = (Rand(0.5f) + 0.5f) * size;
    r->age = Rand(1.0f / 3.0f);
    r->velocity = {direction.x * 15.0f, direction.y * 7.5f};
}

// 0x8216dd90
bool CHitSpray::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 0.5f) return false;
    r.position = Sum(r.position, Mul(r.velocity, dt * 60.0f));
    r.size = (1.0f - r.age * 2.0f) * r.base;
    return true;
}

CWhisperSpray::CWhisperSpray(int depth)
    : CSprayEffect(9, "Particles/SpeechBubbleWhisperCloud.png", 20, depth, XBJam::EBlendMode::Alpha) {}

// 0x821701b8
void CWhisperSpray::Emit(Vec2 position, Vec2 direction, float size) {
    SRecord* r = Add(position);
    if (!r) return;
    r->size = r->base = (Rand(0.5f) + 0.5f) * size;
    r->age = Rand(1.0f / 6.0f);
    const float vx = Rand(20.0f) * direction.x;
    r->velocity = {vx, Rand(20.0f) * direction.y};
}

// 0x82170300
bool CWhisperSpray::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 0.5f) return false;
    r.velocity = Mul(r.velocity, 0.9f);
    r.velocity.y -= dt * 12.0f;
    r.position = Sum(r.position, Mul(r.velocity, dt * 60.0f));
    if (r.age > 1.0f / 6.0f) r.colour.w = 1.0f - (r.age - 1.0f / 6.0f) * 3.0f;
    return true;
}

CSparkleField::CSparkleField(int depth)
    : CSprayEffect(4, "Particles/EffectSparkle.png", 40, depth, XBJam::EBlendMode::Additive) {}

// 0x8216e770
void CSparkleField::Emit(Vec2 position, float size, int colour) {
    SRecord* r = Add(position);
    if (!r) return;
    r->base = (Rand(0.5f) + 0.5f) * size;
    r->colour = TableColour(colour);
}

// 0x8216e868
bool CSparkleField::Step(SRecord& r, float dt) {
    r.age += dt;
    if (r.age >= 0.25f) return false;
    const float wave = r.age >= 0.125f ? std::sin((r.age - 0.125f) * 12.571428f) : std::cos(r.age * 12.571428f);
    r.size = r.base * (1.0f - wave);
    return true;
}

// ------------------------------------------------------------- one image

CBubblePiece::CBubblePiece(Vec2 position, Vec2 direction, float size, int depth)
    : CSpriteEffect(8, position, textures::kBubbles, 2, depth) {
    mpSprite->SetFrame(2 + Random().RandInt(2));
    mfSize = (Rand(0.5f) + 0.5f) * size;
    mpSprite->SetRotation(Rand(kTwoPi));
    mfRate = Rand(0.2f) + 0.2f;
    mfPhase = Rand(kTwoPi);
    const float vx = direction.x * 20.0f + Rand(8.0f) - 4.0f;
    mvDrift = {vx, direction.y * 20.0f + Rand(8.0f) - 4.0f};
    mfTime = Rand(1.0f / 12.0f);
    mpSprite->SetScale({mfSize, mfSize * std::sin(mfPhase)});
}

// 0x8216e178
bool CBubblePiece::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.6666667f) return false;
    mfPhase += mfRate * dt * 60.0f;
    mpSprite->SetScale({mfSize, mfSize * std::sin(mfPhase)});
    mpSprite->SetPosition(Sum(mpSprite->RetPosition(), Mul(mvDrift, dt * 60.0f)));
    mvDrift.y += dt * 30.0f;
    if (mfTime > 0.5f) mpSprite->SetOpacity(1.0f - (mfTime - 0.5f) * 6.0f);
    return true;
}

CThrownStar::CThrownStar(Vec2 centre, float radius, Colour colour, int depth)
    : CSpriteEffect(2, centre, textures::kGeneral, 0x28, depth), mcColour(colour) {
    mfSize = Rand(0.5f) + 1.0f;
    mpSprite->SetScale({mfSize, mfSize});
    const float angle = Rand(kTwoPi);
    const float speed = Rand(15.0f) + 30.0f;
    const Vec2 out{std::cos(angle), std::sin(angle)};
    mvDrift = Mul(out, speed);
    mpSprite->SetPosition(Sum(centre, Mul(out, radius)));
    mpSprite->SetColour(colour);
    mfSpin = (Rand(0.1f) + 0.1f) * static_cast<float>(Sign());
}

// 0x8216e2d0
bool CThrownStar::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.41666666f) return false;
    Colour c = mcColour;
    c.w = mfTime < 0.25f ? 1.0f : 1.0f - (mfTime - 0.25f) * 6.0f;
    mpSprite->SetColour(c);
    mvDrift = Mul(mvDrift, 0.7f);
    mvDrift.y += dt * 60.0f;
    mpSprite->SetPosition(Sum(mpSprite->RetPosition(), Mul(mvDrift, dt * 60.0f)));
    const float shrink = mfTime < 0.16666667f ? 1.0f : 1.0f - (mfTime - 0.16666667f) * 4.0f;
    mpSprite->SetScale({mfSize * shrink, mfSize * shrink});
    mpSprite->SetRotation(mpSprite->RetRotation() + mfSpin * dt * 60.0f);
    return true;
}

CColourFlash::CColourFlash(int owner, XBJam::IRenderTree* tree)
    : CSpriteEffect(0xe, Vec2{0, 0}, textures::kGeneral, 0x24, 500) {
    mpSprite->SetColour(PlayerColour(owner));
    mpSprite->SetScale({2.0f, 2.0f});
    SetRenderTree(tree);
}

// 0x8216bc20
bool CColourFlash::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.25f) return false;
    const float f = mfTime * 4.0f;
    mpSprite->SetScale({(f + 1.0f) * 2.0f, (f + 1.0f) * 2.0f});
    mpSprite->SetOpacity(1.0f - f);
    return true;
}

CShotPuff::CShotPuff(Vec2 position, Vec2 direction)
    : CSpriteEffect(6, Sum(position, Mul(direction, 40.0f)), textures::kBillboards, 0, 0x4d) {
    mpSprite->SetScale({mfScale, mfScale});
}

bool CShotPuff::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.20833333f) return false;
    mfScale += dt * 60.0f * 0.2f;
    mpSprite->SetScale({mfScale, mfScale});
    mpSprite->SetOpacity(mfTime < 0.125f ? 1.0f : 1.0f - (mfTime - 0.125f) * 12.0f);
    return true;
}

// 0x8216c4e0
CShotCloud::CShotCloud(Vec2 position, Vec2 direction)
    : CSpriteEffect(7, Sum(position, Mul(direction, 30.0f)), textures::kBillboards, 0, 0x4d),
      mvDrift(Mul(direction, 3.0f)) {
    mpSprite->SetScale({mfScale, mfScale});
}

bool CShotCloud::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.6666667f) return false;
    // Three times the direction, every update (not scaled by dt).
    mpSprite->SetPosition(Sum(mpSprite->RetPosition(), mvDrift));
    mfScale += dt * 60.0f * 0.05f;
    mpSprite->SetScale({mfScale, mfScale});
    mpSprite->SetOpacity(mfTime < 0.41666666f ? 1.0f : 1.0f - (mfTime - 0.41666666f) * 4.0f);
    return true;
}

CStarGlow::CStarGlow(Vec2 position, float scale, Colour colour, int depth)
    : CSpriteEffect(5, position, textures::kGeneral, 0x2b, depth), mcColour(colour), mfScale(scale) {
    for (auto& s : mapExtra) {
        s = mpRenderer->CreateSprite(Context().tree2D, Texture(textures::kGeneral), 0x2b);
        s->SetAnchor({0.5f, 0.5f});
        s->SetDepth(depth);
        s->SetPosition(position);
    }
    for (int i = 0; i < 3; ++i) {
        XBJam::CSprite& s = Layer(i);
        s.SetScale({0.0f, 0.0f});
        Colour c = colour;
        c.w = static_cast<float>(i) / 3.0f;
        s.SetColour(c);
        s.SetRotation(Rand(kTwoPi));
        mafPhase[i] = static_cast<float>(3 - i) / 9.0f;
    }
}

CStarGlow::~CStarGlow() {
    for (XBJam::CSprite* s : mapExtra) mpRenderer->DestroySprite(s);
}

void CStarGlow::MoveTo(Vec2 position) {
    CheckExists();
    for (int i = 0; i < 3; ++i) Layer(i).SetPosition(position);
}

void CStarGlow::SetSize(float scale) {
    CheckExists();
    for (int i = 0; i < 3; ++i) Layer(i).SetScale({scale, scale});
    mfScale = scale;
}

void CStarGlow::SizeTo(float scale, float duration) {
    CheckExists();
    mfScaleTo = scale;
    mfScaleDuration = duration;
    mbScaling = true;
    mfScaleTime = 0.0f;
    mfScaleFrom = mfScale;
}

void CStarGlow::Spin() {
    CheckExists();
    for (int i = 0; i < 3; ++i) {
        mafSpin[i] = 0.0f;
        mafSpinTarget[i] = Rand(0.025f) + 0.025f;
    }
}

void CStarGlow::FadeOut() {
    CheckExists();
    if (mbFading) return;
    mbFading = true;
    mfTime = 0.0f;
}

void CStarGlow::SetShown(bool shown) {
    CheckExists();
    for (int i = 0; i < 3; ++i) Layer(i).SetVisible(shown);
}

bool CStarGlow::Update(float dt) {
    CheckExists();
    mfTime += dt;
    float grow = 1.0f;
    float fade = 1.0f;
    if (!mbFading) {
        if (mfTime < 0.33333334f) grow = mfTime * 3.0f;
    } else {
        if (mfTime > 0.33333334f) return false;
        fade = 1.0f - mfTime * 3.0f;
    }
    for (int i = 0; i < 3; ++i) {
        XBJam::CSprite& s = Layer(i);
        mafPhase[i] += dt;
        if (mafPhase[i] < 0.33333334f) {
            float& spin = mafSpin[i];
            const float target = mafSpinTarget[i];
            if (spin < target) spin = std::min(spin + dt * 0.15f, target);
            if (spin > target) spin = std::max(spin - dt * 0.15f, target);
            s.SetRotation(s.RetRotation() + spin * dt * 60.0f);
        } else {
            mafPhase[i] -= 0.33333334f;
            s.SetRotation(Rand(kTwoPi));
            if (mafSpinTarget[i] != 0.0f) mafSpin[i] = mafSpinTarget[i] = Rand(0.025f) + 0.025f;
        }
        const float a = mafPhase[i] * 3.0f;
        Colour c = mcColour;
        c.w = (a < 0.5f ? a * 2.0f : 1.0f - (a - 0.5f) * 2.0f) * fade;
        s.SetColour(c);
        s.SetScale({mfScale * grow, mfScale * grow});
    }
    if (mbScaling) {
        mfScaleTime += dt;
        float size = mfScaleTo;
        if (mfScaleTime < mfScaleDuration)
            size = (mfScaleTo - mfScaleFrom) * (mfScaleTime / mfScaleDuration) + mfScaleFrom;
        else
            mbScaling = false;
        SetSize(size);
    }
    return true;
}

// ------------------------------------------------------------- HUD indicator

namespace {
// 0x827e3b74, 0x827e3b84, 0x827e3b94: HUD images per player colour.
constexpr int kRingFrames[] = {26, 24, 27, 25};
constexpr int kBadgeFrames[] = {22, 20, 23, 21};
constexpr int kRestFrames[] = {34, 32, 35, 33};
int Clamp4(int colour) { return std::clamp(colour, 0, 3); }
} // namespace

CHudIndicator::CHudIndicator() : CHudIndicator(Context().renderer, Context().renderer->CreateRenderTree()) {}

CHudIndicator::CHudIndicator(XBJam::CRenderManager* renderer, XBJam::CRenderTree* group)
    : CEntity(0, Vec2{0, 0}, group, true), mpRenderer(renderer), mpGroup(group) {
    mpGroup->SetDepth(99);
    XBJam::CTexture* hud = Texture(textures::kHud);
    mpBadge = renderer->CreateSprite(mpGroup, hud, 0);
    mpBadge->SetAnchor({0.5f, 0.5f});
    mpBadge->SetDepth(99);
    mpRing = renderer->CreateSprite(mpGroup, hud, 0);
    mpRing->SetAnchor({0.5f, 0.5f});
    mpRing->SetDepth(0x62);
    mpRing->SetScale({1.3f, 1.3f});
}

CHudIndicator::~CHudIndicator() {
    RemoveFromRenderTree();
    mpRenderer->DestroySprite(mpBadge);
    mpRenderer->DestroySprite(mpRing);
    mpRenderer->DestroyRenderTree(mpGroup);
}

void CHudIndicator::SetVisible(bool visible) {
    CheckExists();
    mpBadge->SetVisible(visible);
    mpRing->SetVisible(visible && (meState == kAppear || meState == kPulse || meState == kLeave));
}

void CHudIndicator::SetShown(bool shown) {
    CheckExists();
    mpGroup->SetVisible(shown);
}

void CHudIndicator::SetColour(int colour) {
    CheckExists();
    miColour = Clamp4(colour);
    mpBadge->SetFrame(kBadgeFrames[miColour]);
    mpRing->SetFrame(kRingFrames[miColour]);
}

void CHudIndicator::SetOwnScale(float scale) {
    mfScale = scale;
    mpGroup->SetScale({scale * mfParentScale, scale * mfParentScale});
}

void CHudIndicator::Follow(Vec2 position, float scale) {
    CheckExists();
    SetPosition(position);
    mfParentScale = scale;
    SetOwnScale(mfScale);
}

void CHudIndicator::AddTo(XBJam::IRenderTree* tree) {
    CheckExists();
    if (mbAdded) return;
    SetRenderTree(tree);
    mbAdded = true;
}

void CHudIndicator::SetState(EState state) {
    CheckExists();
    if (meState == kBlink) {
        mpBadge->SetColour({1, 1, 1, 1});
    } else if (meState == kLeave) {
        mpBadge->SetFrame(kRestFrames[miColour]);
        mpBadge->SetScale({3.3f, 3.3f});
        mpRing->SetVisible(false);
    }
    // SetVisible reads the state being left.
    if (state == kBounce) SetVisible(true);
    meState = state;
    mfTime = 0.0f;
    if (state == kBounce || state == kAppear) SetOwnScale(0.0f);
    if (state == kAppear) {
        mpRing->SetVisible(true);
        mfPulseTime = 0.0f;
    }
}

void CHudIndicator::Pulse(float dt) {
    mfPulseTime += dt;
    const float size = (std::sin(mfPulseTime * 6.2857141f) * 0.15f + 1.3f) * 3.9f;
    mpBadge->SetScale({size, size});
    mpRing->SetRotation(-mfPulseTime * 3.142857f);
}

bool CHudIndicator::Update(float dt) {
    CheckExists();
    mfTime += dt;
    const auto scale = [this](float s) { SetOwnScale(s); };
    switch (meState) {
    case kBlink:
        if (mfTime >= 1.0f) mfTime -= 1.0f;
        mpBadge->SetOpacity(1.0f - mfTime);
        break;
    case kAppear:
        Pulse(dt);
        if (mfTime < 0.2f) {
            scale(mfTime * 5.0f * 1.2f);
        } else if (mfTime < 0.3f) {
            scale(1.2f - (mfTime - 0.2f) * 10.0f * 0.2f);
        } else {
            SetState(kPulse);
            scale(1.0f);
        }
        break;
    case kPulse:
        Pulse(dt);
        break;
    case kLeave:
        Pulse(dt);
        if (mfTime < 0.5f) {
            scale(1.5f - mfTime * 2.0f * 1.5f);
        } else {
            SetState(kBlink);
            SetVisible(false);
            scale(1.0f);
        }
        break;
    case kBounce:
        if (mfTime < 0.5f) {
            scale((1.5f - mfTime * 2.0f * 0.5f) * 1.6f);
        } else {
            SetState(kBlink);
            scale(1.6f);
        }
        break;
    case kShrink: {
        float s = 1.0f;
        if (mfTime < 0.5f) {
            s = 1.0f - mfTime * 2.0f;
        } else {
            SetState(kBlink);
            SetVisible(false);
        }
        scale(s * 1.6f);
        break;
    }
    }
    return true;
}

} // namespace effects
