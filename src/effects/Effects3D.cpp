#include "effects/Effects3D.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "game/WordList.h"

namespace effects {
namespace {

constexpr float kTwoPi = 6.2857f; // the constant the game uses

float Rand(float range) { return Random().RandFloat(range); }
bool Coin() { return Random().RandInt(1) == 0; }

float Aspect(const XBJam::CTexture* texture, int image) {
    const XBJam::STextureImage* im = texture ? texture->RetImage(image) : nullptr;
    return im && im->height > 0 ? static_cast<float>(im->width) / static_cast<float>(im->height) : 1.0f;
}

} // namespace

// ---------------------------------------------------------------- CDustPuff

// 0x82163958
CDustPuff::CDustPuff(Vec3 position, Vec3 direction)
    : CBillboardEffect(kDustPuff, position, textures::kEffects, 15) {
    SetUniformSize(3.0f);
    mbFlip = Coin();
    Vec3 p = position;
    p.y += 1.5f;
    const float angle = XBJam::DegToRad(Rand(40.0f) - 20.0f);
    Vec3 v = {direction.x * std::cos(angle) - direction.z * std::sin(angle), direction.y,
              direction.x * std::sin(angle) + direction.z * std::cos(angle)};
    mvVelocity = v * (Rand(0.25f) + 0.25f);
    mfScale = Rand(0.3f) + 0.3f;
    mfBaseY = p.y;
    MoveTo(p);
}

// 0x82163b70
bool CDustPuff::Update(float dt) {
    CheckExists();
    const float alpha = std::min(mfLife * (4.0f / 3.0f) + 0.25f, 0.55f);
    SetColour({1, 1, 1, alpha});
    const Vec3 next = mvPos + mvVelocity * dt;
    MoveTo(next);
    SetRotation(mfRotation + (mbFlip ? 1.0f : -1.0f) * dt * 60.0f * 0.3f);
    mfGrowth += mfLife <= 0.41666666f ? -0.75f * dt : 7.5f * dt;
    const float size = 5.0f * mfScale * mfGrowth;
    SetUniformSize(size);
    mfLife -= dt;
    mvPos.y = size * 0.28571430f + mfBaseY; // shown from the next step on
    return mfLife > 0.0f;
}

// --------------------------------------------------------------- CExplosion

// 0x82164fa0
CExplosion::CExplosion(Vec3 position)
    : CSheetEffect(20.0f, kExplosion, position, textures::kBillboards, 0x18, 0x20, false) {
    SetUniformSize(5.0f);
}

// 0x82165090
bool CExplosion::Update(float dt) {
    CheckExists();
    return QuarrelEffectsRunning() && CSheetEffect::Update(dt);
}

// ---------------------------------------------------------------- CHitFlash

// 0x821646d0
CHitFlash::CHitFlash(Vec3 position, Vec3 velocity)
    : CBillboardEffect(kHitFlash, position, textures::kEffects, 0x13), mvVelocity(velocity) {
    SetUniformSize(5.0f);
    SetFrame(textures::kEffects, Coin() ? 0x13 : 0x14);
}

// 0x821647c8
bool CHitFlash::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.16666667f) return false;
    float alpha = 1.0f;
    if (mfTime >= 0.083333336f) alpha = 1.0f - (mfTime - 0.083333336f) * 12.0f;
    SetColour({1, 1, 1, alpha});
    MoveTo(mvPos + mvVelocity * (dt * 60.0f));
    SetRotation(mfRotation + dt * 6.0f);
    return true;
}

// ------------------------------------------------------------------- cards

void BuildCardQuads(XBJam::CBillboard3DGroup& group, const XBJam::CTexture* texture, int owner, char letter,
                    float spin) {
    // 0x827e4240 (plain backs by owner), 0x827e3aa0 (lettered card backs)
    static constexpr int kPlain[] = {4, 1, 5, 2, 3, 46, 43, 47};
    static constexpr int kBack[] = {46, 43, 47, 44};
    static constexpr int kPoints[] = {0, 34, 35, 36}; // 0x827e3ab0, by letter score
    const int who = owner >= 0 && owner < 4 ? owner : 0;
    group.mBillboards.clear();
    auto add = [&](Vec3 at, Vec2 size, int frame) {
        XBJam::CBillboard3DGroup::SBillboard b;
        b.position = at;
        b.size = size;
        b.frame = frame;
        group.mBillboards.push_back(b);
    };
    if (letter == ' ') {
        add({}, {Aspect(texture, kPlain[who]), 1.0f}, kPlain[who]);
    } else {
        group.SetInFocus(true);  // KEEP(sharp-letters)
        const char lower = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
        const int image = lower - 0x59; // 'a' is image 8
        const int score = std::clamp(game::CWordList::RetScoreForLetter(lower), 0, 3);
        add({}, {Aspect(texture, kBack[who]), 1.0f}, kBack[who]);
        // The flying letter also wobbles its letter and points around (0x82167cd0).
        Vec3 pointsAt{0.23f, -0.32f, 0.0f};
        if (spin != 0.0f) pointsAt = {std::sin(spin + 3.768f) * -0.4f, std::cos(spin + 3.768f) * 0.4f, 0.0f};
        add({}, {Aspect(texture, image) * 0.8f, 0.8f}, image);
        const float pointsSize = spin != 0.0f ? 0.2f : 0.17f;
        add(pointsAt, {Aspect(texture, kPoints[score]) * pointsSize, pointsSize}, kPoints[score]);
    }
    group.mfPlaneScale = 1.8f;
}

// 0x821649c8
CCardHop::CCardHop(Vec3 start, int owner, char letter)
    : CGroupEffect(kCard, start, textures::kCards), mvStart(start) {
    mvEnd = start + Vec3{0.0f, 0.0f, (static_cast<float>(Random().RandInt(6)) - 3.0f) * 2.0f};
    BuildCardQuads(*mpGroup, mpTexture, owner, letter);
}

// 0x82164e38
bool CCardHop::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 1.0f) return false;
    const float f = mfTime;
    Vec3 p = mvStart + (mvEnd - mvStart) * f;
    p.y = mvStart.y + std::sin(f * 2.941f) * 8.0f;
    MoveTo(p);
    mfRotation += dt * 10.0f;
    for (auto& b : mpGroup->mBillboards) b.rotation = mfRotation;
    SetColour({1, 1, 1, 1.0f - f < 0.25f ? (1.0f - f) * 4.0f : 1.0f});
    return true;
}

// ---------------------------------------------------------------- CFireball

// 0x82165ad8
CFireball::CFireball(float scale, Vec3 position, Vec3 velocity, bool loud)
    : CBillboardEffect(kFireball, position, textures::kEffects, 5), mvStart(position), mvVelocity(velocity),
      mfScale(scale), mbLoud(loud) {
    SetUniformSize(scale * 15.0f);
    mpTrail = mpRenderer->CreateBeam3D(Context().tree3D, Texture(textures::kEffects), 0);
    mpTrail->SetWidth(scale * 20.0f);
    UpdateTrail(0.0f);
}

CFireball::~CFireball() { mpRenderer->DestroyBeam3D(mpTrail); } // 0x82165658

// 0x821656b8: from the ball back along its flight.
void CFireball::UpdateTrail(float dt) {
    mpTrail->SetEnds(mvPos, mvPos - mvVelocity * 13.0f);
    mfTrailTime += dt;
    static constexpr int kFrames[] = {0, 1, 2, 3}; // 0x827e3af0
    mpTrail->SetTexture(Texture(textures::kEffects), kFrames[static_cast<int>(mfTrailTime * 10.0f) % 4]);
}

// 0x82165800
bool CFireball::Update(float dt) {
    CheckExists();
    mvVelocity.y -= dt * mfScale * 6.0f;
    MoveTo(mvPos + mvVelocity * (dt * 60.0f));
    UpdateTrail(dt);
    if (mvPos.y < mvStart.y) {
        Spawn<CShockwave>(mfScale, mvPos + Vec3{0.0f, 20.0f, 0.0f});
        for (int i = 0; i < 10; ++i) Spawn<CDebris>(mfScale, mvPos);
        PlayCue("Fireball_Explosion");  // 0x82165970
        if (!mbLoud && Context().setVolume) Context().setVolume("Fireball_Explosion", 35.0f);
        return false;
    }
    mfSmokeTime += dt;
    if (mfSmokeTime >= 0.03f) {
        mfSmokeTime = 0.0f;
        Vec3 offset = mvVelocity * -5.0f;
        offset.x += Rand(10.0f) - 5.0f;
        offset.y += Rand(10.0f) - 5.0f;
        offset.z += Rand(10.0f) - 5.0f;
        Spawn<CFireSmoke>(mfScale, mvPos + offset * mfScale);
    }
    return true;
}

// --------------------------------------------------------------- CShockwave

// 0x82165be0
CShockwave::CShockwave(float scale, Vec3 position)
    : CBillboardEffect(kShockwave, position, textures::kEffects, 4), mfScale(scale) {
    SetUniformSize(scale * 40.0f);
}

// 0x82165c68
bool CShockwave::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime > 0.25f) return false;
    if (mfTime > 0.083333336f) SetUniformSize((1.0f - (mfTime - 0.083333336f) * 6.0f) * mfScale * 40.0f);
    return true;
}

// ------------------------------------------------------------------ CDebris

// 0x821662e0
CDebris::CDebris(float scale, Vec3 position)
    : CBillboardEffect(kDebris, position, textures::kEffects, 6), mfScale(scale) {
    SetUniformSize(scale * 10.0f);
    const float a = Rand(kTwoPi);
    const float r = Rand(2.0f) + 4.0f;
    mvVelocity = Vec3{std::cos(a) * r, Rand(2.0f) + 4.0f, std::sin(a) * r} * scale;
}

// 0x82166180
bool CDebris::Update(float dt) {
    CheckExists();
    const float steps = dt * 60.0f;
    for (int i = 0; static_cast<float>(i) < steps; ++i) {
        mvVelocity = mvVelocity * 0.9f;
        if (XBJam::Length(mvVelocity) <= mfScale * 0.5f) return false;
    }
    MoveTo(mvPos + mvVelocity * (dt * 60.0f));
    SetColour({1, 1, 1, std::min(XBJam::Length(mvVelocity) / (mfScale * 1.5f), 1.0f)});
    return true;
}

// --------------------------------------------------------------- CFireSmoke

// 0x82166988
CFireSmoke::CFireSmoke(float scale, Vec3 position)
    : CBillboardEffect(kSmokePuff, position, textures::kEffects, 7) {
    SetUniformSize(scale * 17.0f);
}

// 0x82166a78
bool CFireSmoke::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.75f) return false;
    Colour c{1, 1, 1, 1};
    if (mfTime >= 0.5f) {
        c = {0, 0, 0, 1.0f - (mfTime - 0.5f) * 4.0f};
    } else if (mfTime >= 0.2f) {
        const float grey = 1.0f - (mfTime - 0.2f) * 3.3333333f;
        c = {grey, grey, grey, 1.0f};
    }
    SetColour(c);
    return true;
}

// --------------------------------------------------------------- CFlameBeam

namespace {
constexpr int kFlameFrames[] = {8, 9, 10, 11}; // 0x827e3b00
}

// 0x82165d70
CFlameBeam::CFlameBeam(float scale, Vec3 position) : CBeamEffect(kFlameBeam, position) {
    const float height = scale * 8.0f;
    const Vec3 half{0.0f, height * 0.5f, 0.0f};
    SetFrame(kFlameFrames[0]);
    mpBeam->SetEnds(position - half, position + half);
    mpBeam->SetWidth(height);
    mpSecond = mpRenderer->CreateBeam3D(Context().tree3D, Texture(textures::kEffects), kFlameFrames[0]);
    mpSecond->SetEnds(position - half, position + half);
    mpSecond->SetWidth(height);
    mpSecond->SetColour({1, 1, 1, 0});
}

CFlameBeam::~CFlameBeam() { mpRenderer->DestroyBeam3D(mpSecond); }

// 0x82165f40: both beams are already in the 3D tree here.
void CFlameBeam::AddToRenderTree(bool) { CheckExists(); }

// 0x82165f98
bool CFlameBeam::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.083333336f) {
        mfTime -= 0.083333336f;
        SetFrame(kFlameFrames[miFrame]);
        miFrame = (miFrame + 1) % 4;
        mpSecond->SetTexture(Texture(textures::kEffects), kFlameFrames[miFrame]);
    }
    const float fade = -(mfTime * 12.0f - 1.0f) * 0.75f;
    mpBeam->SetColour({1, 1, 1, fade + 0.25f});
    mpSecond->SetColour({1, 1, 1, 0.75f - fade + 0.25f});
    return true;
}

// ---------------------------------------------------------------- fireworks

// 0x82166c00
CFireworkSpark::CFireworkSpark(float scale, Vec3 position, int colour)
    : CBillboardEffect(kSpark, position, textures::kEffects, 0xe), miColour(colour) {
    mfScale = (Rand(5.0f) + 5.0f) * scale;
    SetUniformSize(mfScale);
    const Colour c = PlayerColour(colour); // table 0x82847c1c
    SetColour(c);
    const float speed = Rand(0.575f) + 1.25f;
    const float x = Rand(2.0f) - 1.0f;
    const float y = Rand(2.0f) - 1.0f;
    const float z = Rand(2.0f) - 1.0f;
    mvVelocity = XBJam::Normalize({x, y, z}) * speed;
    mfTime = Rand(0.5f);
}

// 0x82166dc8
bool CFireworkSpark::Update(float dt) {
    CheckExists();
    mvVelocity = mvVelocity * 0.93f;
    mvVelocity.y -= dt * 0.135f;
    MoveTo(mvPos + mvVelocity * (dt * 60.0f));
    mfTime += dt;
    float f = mfTime;
    if (f >= 1.0f) f = std::sqrt(mvVelocity.x * mvVelocity.x + mvVelocity.z * mvVelocity.z) * 2.0f;
    f = std::min(f, 1.0f);
    const Colour c = PlayerColour(miColour);
    SetColour({c.x, c.y, c.z, f});
    SetUniformSize(mfScale * f);
    return f >= 0.05f;
}

// 0x82166f58
CFireworkFlash::CFireworkFlash(float scale, Vec3 position, int colour)
    : CBillboardEffect(kFlash, position, textures::kEffects, 4) {
    SetUniformSize((Rand(0.25f) + 0.75f) * scale * 50.0f);
    SetColour(PlayerColour(colour)); // table 0x82847c80
}

// 0x82167030
bool CFireworkFlash::Update(float dt) {
    CheckExists();
    mfLife -= dt;
    return mfLife > 0.0f;
}

// ----------------------------------------------------------------- fountain

// 0x821670f0
CFountainStreak::CFountainStreak(float scale, Vec3 position) : CBeamEffect(kWaterfallBeam, position) {
    mpBeam->SetEnds(position, position + Vec3{0.0f, (Rand(10.0f) + 60.0f) * scale, 0.0f});
    mpBeam->SetWidth((Rand(5.0f) + 3.0f) * scale);
    SetFrame(0x18);
}

// 0x82167228
bool CFountainStreak::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.1f) return false;
    mpBeam->SetColour({1, 1, 1, mfTime >= 0.05f ? (0.1f - mfTime) * 20.0f : 1.0f});
    return true;
}

// 0x82167500
CDroplet::CDroplet(float scale, Vec3 position)
    : CBillboardEffect(kDroplet, position, textures::kEffects, 0x16), mfScale(scale) {
    mfBaseWidth = Rand(15.0f) + 40.0f;
    mfWidth = mfBaseWidth;
    const float a = Rand(kTwoPi);
    const float v = (Rand(0.1f) + 0.45f) * scale;
    mvVelocity = {std::cos(a) * v, (Rand(0.3f) + 1.5f) * scale, std::sin(a) * v};
    SetScale(0.0f, 0.0f);
    SetColour({1, 1, 1, 0.6f});
    SetRotation(3.1415927f);
    MoveTo(position + Vec3{0.0f, scale * mfBaseWidth, 0.0f});
}

// 0x82167340
bool CDroplet::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 1.0f) return false;
    mvVelocity.y -= mfScale * dt * 3.9f;
    const Vec3 next = mvPos + mvVelocity * (dt * 60.0f);
    if (mfTime < 0.083333336f) {
        mfWidth = mfBaseWidth * (mfTime * 12.0f);
        mfHeight = mfTime * 12.0f * 40.0f;
    } else {
        if (mfTime >= 0.75f) SetColour({1, 1, 1, (1.0f - mfTime) * 4.0f * 0.6f});
        mfWidth += dt * 6.0f;
        mfHeight += dt * 6.0f;
    }
    MoveTo(next);
    SetScale(mfScale * mfHeight, mfWidth * mfScale);
    return true;
}

// -------------------------------------------------------------- CPopSparkle

// 0x82167778
CPopSparkle::CPopSparkle(float scale, Vec3 position)
    : CBillboardEffect(kPopRing, position, textures::kGeneral, 0x28) {
    mfScale = (Rand(0.5f) + 0.5f) * scale;
    SetScale(mfScale, mfScale);
    mfSpin = Coin() ? 0.1f : -0.1f;
}

// 0x82167938
bool CPopSparkle::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.5f) return false;
    const float size = (1.0f - mfTime * 2.0f) * mfScale;
    SetScale(size, size);
    MoveTo(mvPos + Vec3{0.0f, 0.05f * dt * mfScale * 60.0f, 0.0f});
    SetRotation(mfRotation + mfSpin * dt * 60.0f);
    return true;
}

// ---------------------------------------------------------------- CHitSpark

// 0x82167a98
CHitSpark::CHitSpark(Vec3 position) : CBillboardEffect(kHitSpark, position, textures::kBillboards, 0x21) {
    SetUniformSize(2.0f);
    mfSpin = Rand(0.1f) + 0.1f;
    if (Coin()) mfSpin = -mfSpin;
}

// 0x82167bb8
bool CHitSpark::Update(float dt) {
    CheckExists();
    if (!QuarrelEffectsRunning()) return false;
    mfLife -= dt;
    if (mfLife <= 0.0f) return false;
    SetRotation(mfRotation + mfSpin * dt * 60.0f);
    return true;
}

// -------------------------------------------------------------------- smoke

// 0x82168ac8
CDriftPuff::CDriftPuff(float scale, Vec3 position)
    : CBillboardEffect(kDrift, position, textures::kEffects, 0xf), mfScale(scale * 1.4f) {
    mbFlip = Coin();
    SetRotation(Rand(kTwoPi));
    SetScale(scale * 10.0f, scale * 10.0f);
    const float a = Rand(kTwoPi);
    mvVelocity = Vec3{std::cos(a) * 0.6f, 0.0f, std::sin(a) * 0.6f} * mfScale;
    MoveTo(position + Vec3{std::cos(a) * 3.0f, 0.0f, std::sin(a) * 3.0f} * mfScale);
    mfAlpha = Rand(0.2f) + 0.8f;
    mfTime = Rand(0.16666667f);
}

// 0x821688e8
bool CDriftPuff::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.8333333f) return false;
    const float step = dt * 60.0f;
    mvVelocity = mvVelocity * 0.9f;
    if (mvVelocity.y < mfScale * 0.75f) mvVelocity.y += mfScale * step * 0.05f;
    MoveTo(mvPos + mvVelocity * step);
    SetRotation(mfRotation + (mbFlip ? 1.0f : -1.0f) * step * 0.08f);
    const float fade = mfTime >= 0.5f ? 1.0f - (mfTime - 0.5f) * 3.0f : 1.0f;
    SetColour({1, 1, 1, mfAlpha * fade});
    return true;
}

// 0x82169750
CRisingSmoke::CRisingSmoke(float scale, Vec3 position)
    : CBillboardEffect(kSmokeRise, position, textures::kEffects, 0x11), mfScale(scale * 1.4f) {
    mbFlip = Coin();
    SetRotation(Rand(kTwoPi));
    SetScale(0.0f, 0.0f);
    const float dx = (Rand(10.0f) - 5.0f) * 0.5f;
    const float dz = (Rand(10.0f) - 5.0f) * 0.5f;
    MoveTo(position + Vec3{dx, 0.0f, dz} * mfScale);
    const float vx = dx * 0.001f + 0.04f - Rand(0.08f);
    const float vz = dz * 0.001f + 0.04f - Rand(0.08f);
    mvVelocity = Vec3{vx, 0.1f, vz} * (mfScale * 2.0f);
    mfAlpha = Rand(0.2f) + 0.8f;
}

// 0x82169980
bool CRisingSmoke::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 1.5f) return false;
    const float step = dt * 60.0f;
    float size = mfSize;
    Vec3 p = mvPos;
    if (mfTime < 0.25f) {
        size += mfScale * step * 0.6f;
        p = p + mvVelocity * (mfTime * 4.0f * step);
    }
    size -= mfScale * step * 0.1f;
    p = p + mvVelocity * step;
    MoveTo(p);
    SetScale(size, size);
    SetRotation(mfRotation + (mbFlip ? 1.0f : -1.0f) * step * 0.003f);
    const float fade = mfTime >= 1.0f ? 1.0f - (mfTime - 1.0f) * 2.0f : 1.0f;
    SetColour({1, 1, 1, mfAlpha * fade});
    return true;
}

// ---------------------------------------------------------------- CHitPopup

// 0x82168e20
CHitPopup::CHitPopup(Vec3 position, bool alternate)
    : CBillboardEffect(kScorePopup, position, textures::kBillboards, 0x2f) {
    static constexpr int kPlain[] = {0x2f, 6, 3};
    static constexpr int kAlternate[] = {4, 5, 7};
    const int variant = Random().RandInt(2);
    const int side = Random().RandInt(2);
    mfScale = static_cast<float>(Random().RandInt(2)) + 3.0f;
    SetUniformSize(0.0f);
    SetFrame(textures::kBillboards, alternate ? kAlternate[variant] : kPlain[variant]);
    const Vec3 right = Camera().right;
    Vec3 p = position + Vec3{0.0f, 2.0f, 0.0f};
    if (side == 1) {
        p = p + right * 3.0f;
        mfTilt = 0.78539816f;
    } else if (side == 2) {
        p = p - right * 3.0f;
        mfTilt = -0.78539816f;
    }
    p.z -= right.z;
    MoveTo(p);
}

// 0x82168d20: size and opacity per 1/60 s (table 0x820093b8).
bool CHitPopup::Update(float dt) {
    CheckExists();
    static constexpr float kSize[33] = {0.0f,  0.08f, 0.16f, 0.24f, 0.32f, 0.4f,  0.48f, 0.56f, 0.62f,
                                        0.7f,  0.78f, 0.87f, 0.94f, 1.0f,  0.94f, 0.86f, 0.94f, 1.0f,
                                        1.08f, 1.16f, 1.24f, 1.32f, 1.4f,  1.48f, 1.56f, 1.64f, 1.72f,
                                        1.8f,  1.88f, 1.96f, 2.04f, 2.12f, 2.2f};
    mfFrame += dt * 60.0f;
    const int frame = static_cast<int>(mfFrame);
    if (frame >= 33) return false;
    const float alpha = frame < 16 ? 1.0f : 0.9f - 0.05f * static_cast<float>(frame - 16);
    SetUniformSize(mfScale * kSize[frame]);
    SetColour({1, 1, 1, alpha});
    SetRotation(mfTilt * (frame < 14 ? kSize[frame] : 1.0f));
    return true;
}

// ------------------------------------------------------------ CTrailSparkle

// 0x82169c18
CTrailSparkle::CTrailSparkle(float scale, Vec3 position, int colour)
    : CBillboardEffect(kTrail, position, textures::kGeneral, 0x28), miColour(colour) {
    mfScale = (Rand(0.5f) + 0.5f) * scale;
    SetScale(0.0f, 0.0f);
    SetColour(PlayerColour(colour)); // table 0x82847ce4
    mfSpin = Rand(0.1f) + 0.1f;
    if (Coin()) mfSpin = -mfSpin;
}

// 0x82169d28
void CTrailSparkle::SetBrightness(float brightness) {
    CheckExists();
    const Colour c = PlayerColour(miColour);
    SetColour({c.x * brightness, c.y * brightness, c.z * brightness, 1.0f});
}

// 0x82169e38
bool CTrailSparkle::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= 0.25f) return false;
    const float k = mfTime >= 0.125f ? std::sin((mfTime - 0.125f) * 12.571428f) : std::cos(mfTime * 12.571428f);
    const float size = mfScale * (1.0f - k);
    SetScale(size, size);
    SetRotation(mfRotation + mfSpin * dt * 60.0f);
    return true;
}

// ---------------------------------------------------------------- CLightRay

// 0x8216a7c8
CLightRay::CLightRay(float length, float width, Vec3 position, bool slanted) : CBeamEffect(kLightRay, position) {
    // 0x82847d48 and 0x82847d54
    const Vec3 direction = slanted ? Vec3{-0.4f, 1.0f, 0.4f} : Vec3{0.0f, 1.0f, 0.0f};
    mpBeam->SetEnds(position, position + direction * length);
    mpBeam->SetWidth(width);
    SetFrame(0x15);
    mpBeam->SetColour({1, 1, 1, 0});
    mfLife = Rand(0.5f) + 1.5f;
}

// 0x8216a990. The original divides the grey by the renderer's brightness,
// which is 1 here.
bool CLightRay::Update(float dt) {
    CheckExists();
    mfTime += dt;
    if (mfTime >= mfLife) return false;
    float a = 1.0f;
    if (mfTime < 0.5f)
        a = mfTime * 2.0f;
    else if (mfTime >= mfLife - 0.5f)
        a = (mfLife - mfTime) * 2.0f;
    mpBeam->SetColour({1, 1, 1, a * 0.6f});
    return true;
}

// 0x8216a940
void CLightRay::FadeOut() {
    CheckExists();
    mfTime = std::max(mfTime, mfLife - 0.25f);
}

} // namespace effects
