#pragma once
// The game's 3D effects. Every class is a CEntity3D: make one with
// effects::Spawn<T>(...) and the entity manager runs it until its Update
// returns false. The address above each is the original constructor, the one
// above Update the original update function.
#include <vector>

#include "effects/Effect3D.h"

namespace effects {

// 0x82163958: a puff of dust thrown along `direction` (x/z), then dropping.
class CDustPuff final : public CBillboardEffect {
public:
    CDustPuff(Vec3 position, Vec3 direction);
    bool Update(float dt) override; // 0x82163b70

private:
    Vec3 mvVelocity;
    float mfLife = 0.75f;
    float mfScale;
    float mfBaseY;
    float mfGrowth = 0.0f;
    bool mbFlip;
};

// 0x82164fa0: the explosion animation (MiscBillboards 0x18-0x20).
class CExplosion final : public CSheetEffect {
public:
    explicit CExplosion(Vec3 position);
    bool Update(float dt) override; // 0x82165090
};

// 0x821646d0: the white flash where a shot lands.
class CHitFlash final : public CBillboardEffect {
public:
    CHitFlash(Vec3 position, Vec3 velocity);
    bool Update(float dt) override; // 0x821647c8

private:
    Vec3 mvVelocity;
    float mfTime = 0.0f;
};

// Draws the quads of a letter card (back, letter, points) or a plain card back
// into `group`. `letter` is a lower-case letter, or ' ' for a plain back.
void BuildCardQuads(XBJam::CBillboard3DGroup& group, const XBJam::CTexture* texture, int owner, char letter,
                    float spin = 0.0f);

// 0x821649c8: a card hopping from `start` to near it over one second.
class CCardHop final : public CGroupEffect {
public:
    CCardHop(Vec3 start, int owner, char letter);
    bool Update(float dt) override; // 0x82164e38

private:
    Vec3 mvStart, mvEnd;
    float mfTime = 0.0f;
    float mfRotation = 0.0f;
};

// 0x82165ad8: a fireball with its trail. It explodes when it falls back below
// the height it started at. `loud` (+0x48) leaves its explosion at full volume; the
// others are turned down to 35.
class CFireball final : public CBillboardEffect {
public:
    CFireball(float scale, Vec3 position, Vec3 velocity, bool loud);
    ~CFireball() override;
    bool Update(float dt) override; // 0x82165800

private:
    void UpdateTrail(float dt); // 0x821656b8

    XBJam::CBeam3D* mpTrail = nullptr;
    Vec3 mvStart;
    Vec3 mvVelocity;
    float mfScale;
    float mfTrailTime = 0.0f;
    float mfSmokeTime = 0.0f;
    bool mbLoud;
};

// 0x82165be0: the shockwave of an exploding fireball.
class CShockwave final : public CBillboardEffect {
public:
    CShockwave(float scale, Vec3 position);
    bool Update(float dt) override; // 0x82165c68

private:
    float mfScale;
    float mfTime = 0.0f;
};

// 0x821662e0: a burning piece thrown out by the explosion.
class CDebris final : public CBillboardEffect {
public:
    CDebris(float scale, Vec3 position);
    bool Update(float dt) override; // 0x82166180

private:
    Vec3 mvVelocity;
    float mfScale;
};

// 0x82166988: the smoke a fireball leaves behind (white, grey, then black).
class CFireSmoke final : public CBillboardEffect {
public:
    CFireSmoke(float scale, Vec3 position);
    bool Update(float dt) override; // 0x82166a78

private:
    float mfTime = 0.0f;
};

// 0x82165d70: the standing flame of a level's torch or lava (two cross-fading
// beams). Lives until its owner removes it.
class CFlameBeam final : public CBeamEffect {
public:
    CFlameBeam(float scale, Vec3 position);
    ~CFlameBeam() override; // 0x82166110
    bool Update(float dt) override; // 0x82165f98
    void AddToRenderTree(bool transparent) override; // 0x82165f40

private:
    XBJam::CBeam3D* mpSecond = nullptr;
    int miFrame = 1;
    float mfTime = 0.0f;
};

// 0x82166c00: one spark of a firework.
class CFireworkSpark final : public CBillboardEffect {
public:
    CFireworkSpark(float scale, Vec3 position, int colour);
    bool Update(float dt) override; // 0x82166dc8

private:
    Vec3 mvVelocity;
    float mfScale;
    float mfTime;
    int miColour;
};

// 0x82166f58: the flash at the middle of a firework.
class CFireworkFlash final : public CBillboardEffect {
public:
    CFireworkFlash(float scale, Vec3 position, int colour);
    bool Update(float dt) override; // 0x82167030

private:
    float mfLife = 0.05f;
};

// 0x821670f0: one streak of the fountain.
class CFountainStreak final : public CBeamEffect {
public:
    CFountainStreak(float scale, Vec3 position);
    bool Update(float dt) override; // 0x82167228

private:
    float mfTime = 0.0f;
};

// 0x82167500: one drop thrown up by the fountain.
class CDroplet final : public CBillboardEffect {
public:
    CDroplet(float scale, Vec3 position);
    bool Update(float dt) override; // 0x82167340

private:
    Vec3 mvVelocity;
    float mfScale;
    float mfBaseWidth;
    float mfWidth;
    float mfHeight = 0.0f;
    float mfTime = 0.0f;
};

// 0x82167778: a sparkle that pops and floats up, spinning.
class CPopSparkle final : public CBillboardEffect {
public:
    CPopSparkle(float scale, Vec3 position);
    bool Update(float dt) override; // 0x82167938

private:
    float mfScale;
    float mfSpin;
    float mfTime = 0.0f;
};

// 0x82167a98: the small burst where a letter hits.
class CHitSpark final : public CBillboardEffect {
public:
    explicit CHitSpark(Vec3 position);
    bool Update(float dt) override; // 0x82167bb8

private:
    float mfLife = 1.0f / 12.0f;
    float mfSpin;
};

// 0x82168ac8: a drifting puff of smoke.
class CDriftPuff final : public CBillboardEffect {
public:
    CDriftPuff(float scale, Vec3 position);
    bool Update(float dt) override; // 0x821688e8

private:
    Vec3 mvVelocity;
    float mfScale;
    float mfAlpha;
    float mfTime;
    bool mbFlip;
};

// 0x82169750: a puff of smoke that swells and lifts.
class CRisingSmoke final : public CBillboardEffect {
public:
    CRisingSmoke(float scale, Vec3 position);
    bool Update(float dt) override; // 0x82169980

private:
    Vec3 mvVelocity;
    float mfScale;
    float mfAlpha;
    float mfTime = 0.0f;
    bool mbFlip;
};

// 0x82168e20: the popup that shows where a soldier was lost. `alternate` picks
// the second set of images (bomb hits).
class CHitPopup final : public CBillboardEffect {
public:
    CHitPopup(Vec3 position, bool alternate);
    bool Update(float dt) override; // 0x82168d20

private:
    float mfScale;
    float mfTilt = 0.0f;
    float mfFrame = 0.0f;
};

// 0x82169c18: a coloured sparkle that grows and shrinks.
class CTrailSparkle final : public CBillboardEffect {
public:
    CTrailSparkle(float scale, Vec3 position, int colour = 4);
    bool Update(float dt) override; // 0x82169e38
    void SetBrightness(float brightness); // 0x82169d28

private:
    float mfScale;
    float mfSpin;
    float mfTime = 0.0f;
    int miColour;
};

// 0x8216a7c8: a shaft of light that fades in and out (ambient effect 0).
class CLightRay final : public CBeamEffect {
public:
    CLightRay(float length, float width, Vec3 position, bool slanted);
    bool Update(float dt) override; // 0x8216a990
    void FadeOut();                 // 0x8216a940

private:
    float mfLife;
    float mfTime = 0.0f;
};

} // namespace effects
