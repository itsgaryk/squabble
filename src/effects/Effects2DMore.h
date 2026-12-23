#pragma once
// The rest of the game's 2D effects: the particle sprays (base 0x8216cf80),
// the one-image effects and the HUD's pulsing indicator. The quarrel, HUD and
// speech bubble code spawns them.
#include <array>
#include <vector>

#include "effects/Effects2D.h"
#include "render/Objects2D.h"

namespace effects {

// ------------------------------------------------------------- sprays

// 0x8216cf80: a few particles in the 2D tree, all updated by their owner. The
// entity ends once they are all dead.
class CSprayEffect : public CEntity {
public:
    ~CSprayEffect() override; // 0x8216d028
    bool Update(float dt) override;
    int RetNumParticles() const { return static_cast<int>(mParticles.size()); }

protected:
    struct SRecord {
        XBJam::Vec2 position;
        XBJam::Vec2 velocity;
        float base = 0.0f; // size the particle was given
        float size = 0.0f; // size drawn
        float age = 0.0f;
        XBJam::Colour colour{1, 1, 1, 1};
    };

    CSprayEffect(int type, const char* texture, int max, int depth, XBJam::EBlendMode blend);
    // The next free record, or null when the spray is full.
    SRecord* Add(XBJam::Vec2 position);
    // Ages and moves one particle; false when it is dead.
    virtual bool Step(SRecord& particle, float dt) = 0;
    // What Update returns: the original's sparkle field stays when empty.
    virtual bool Alive() const { return !mParticles.empty(); }

private:
    CSprayEffect(int type, XBJam::CRenderManager* renderer, XBJam::CParticles* particles);
    void Publish();

    XBJam::CRenderManager* mpRenderer;
    XBJam::CParticles* mpParticles;
    std::vector<SRecord> mParticles;
    int miMax;
};

// 0x8216bd48: sparks that stop quickly and fall. Emit 0x8216be58, update 0x8216bf90.
class CSparkSpray final : public CSprayEffect {
public:
    explicit CSparkSpray(int depth);
    void Emit(XBJam::Vec2 position, XBJam::Vec2 direction, float size);

private:
    bool Step(SRecord& particle, float dt) override;
};

// 0x8216db48: hit flecks. Emit 0x8216dc58, update 0x8216dd90.
class CHitSpray final : public CSprayEffect {
public:
    explicit CHitSpray(int depth);
    void Emit(XBJam::Vec2 position, XBJam::Vec2 direction, float size);

private:
    bool Step(SRecord& particle, float dt) override;
};

// 0x821700a8: the little clouds of a whisper. Emit 0x821701b8, update 0x82170300.
class CWhisperSpray final : public CSprayEffect {
public:
    explicit CWhisperSpray(int depth);
    void Emit(XBJam::Vec2 position, XBJam::Vec2 direction, float size);

private:
    bool Step(SRecord& particle, float dt) override;
};

// 0x8216e680: up to 40 coloured glints that swell and shrink where they are
// put. Emit 0x8216e770, update 0x8216e868. It stays until Kill().
class CSparkleField final : public CSprayEffect {
public:
    explicit CSparkleField(int depth);
    // `colour` picks from the rainbow tables (0x82847e68).
    void Emit(XBJam::Vec2 position, float size, int colour);

private:
    bool Step(SRecord& particle, float dt) override;
    bool Alive() const override { return !RetKill(); }
};

// ------------------------------------------------------------- one image

// 0x8216df98: a speech bubble breaking up. Update 0x8216e178.
class CBubblePiece final : public CSpriteEffect {
public:
    CBubblePiece(XBJam::Vec2 position, XBJam::Vec2 direction, float size, int depth);
    bool Update(float dt) override;

private:
    XBJam::Vec2 mvDrift;
    float mfSize;
    float mfPhase;
    float mfRate;
    float mfTime;
};

// 0x8216e478: a star thrown out from `centre` at `radius`. Update 0x8216e2d0.
class CThrownStar final : public CSpriteEffect {
public:
    CThrownStar(XBJam::Vec2 centre, float radius, XBJam::Colour colour, int depth);
    bool Update(float dt) override;

private:
    XBJam::Colour mcColour;
    XBJam::Vec2 mvDrift;
    float mfSize;
    float mfSpin;
    float mfTime = 0.0f;
};

// 0x8216bb60: a player's colour flaring up in `tree` (the caller's, at its
// origin) for a quarter of a second. Update 0x8216bc20.
class CColourFlash final : public CSpriteEffect {
public:
    CColourFlash(int owner, XBJam::IRenderTree* tree);
    bool Update(float dt) override;

private:
    float mfTime = 0.0f;
};

// 0x8216c1b8 and 0x8216c4e0: a puff leaving along `direction`.
class CShotPuff final : public CSpriteEffect {
public:
    CShotPuff(XBJam::Vec2 position, XBJam::Vec2 direction);
    bool Update(float dt) override; // 0x8216c358

private:
    float mfScale = 0.25f;
    float mfTime = 0.0f;
};

class CShotCloud final : public CSpriteEffect {
public:
    CShotCloud(XBJam::Vec2 position, XBJam::Vec2 direction);
    bool Update(float dt) override; // 0x8216c698

private:
    XBJam::Vec2 mvDrift;
    float mfScale = 1.0f;
    float mfTime = 0.0f;
};

// 0x8216c838: three turning stars that glint one after another, until FadeOut.
class CStarGlow final : public CSpriteEffect {
public:
    CStarGlow(XBJam::Vec2 position, float scale, XBJam::Colour colour, int depth);
    ~CStarGlow() override; // 0x8216ca18
    bool Update(float dt) override; // 0x8216cca0
    void MoveTo(XBJam::Vec2 position);          // 0x8216ca78
    void SetSize(float scale);                  // 0x8216cae8
    void SizeTo(float scale, float duration);   // 0x8216cb68
    void Spin();                                // 0x8216cbd0
    void FadeOut();                             // 0x8216cc50
    void SetShown(bool shown);                  // squabble's: hides it whatever it is doing

private:
    XBJam::CSprite& Layer(int i) { return i == 0 ? *mpSprite : *mapExtra[i - 1]; }

    std::array<XBJam::CSprite*, 2> mapExtra{};
    XBJam::Colour mcColour;
    std::array<float, 3> mafPhase{};
    std::array<float, 3> mafSpin{};
    std::array<float, 3> mafSpinTarget{};
    float mfScale;
    float mfScaleFrom = 0.0f;
    float mfScaleTo = 0.0f;
    float mfScaleTime = 0.0f;
    float mfScaleDuration = 0.0f;
    bool mbScaling = false;
    bool mbFading = false;
    float mfTime = 0.0f;
};

// ------------------------------------------------------------- HUD indicator

// 0x8216b360: a player-coloured badge with a ring behind it, that blinks,
// swells in, pulses and pops as its state changes. Entity type 0.
class CHudIndicator final : public CEntity {
public:
    enum EState { kBlink, kAppear, kPulse, kLeave, kBounce, kShrink };

    CHudIndicator();
    ~CHudIndicator() override; // 0x8216b4e8
    bool Update(float dt) override;          // 0x8216b8d0
    void SetVisible(bool visible);           // 0x8216b568
    void SetShown(bool shown);               // squabble's: hides it whatever its state
    void SetColour(int colour);              // 0x8216b5d8
    void AddTo(XBJam::IRenderTree* tree);    // 0x8216b648
    // The original makes it a child of the badge; here it is told where the badge is.
    void Follow(XBJam::Vec2 position, float scale);
    void SetState(EState state);             // 0x8216b6a0
    EState RetState() const { return meState; }

private:
    CHudIndicator(XBJam::CRenderManager* renderer, XBJam::CRenderTree* group);
    void Pulse(float dt);                    // 0x8216b830
    void SetOwnScale(float scale);

    XBJam::CRenderManager* mpRenderer;
    XBJam::CRenderTree* mpGroup;
    XBJam::CSprite* mpBadge = nullptr;
    XBJam::CSprite* mpRing = nullptr;
    EState meState = kBlink;
    int miColour = 0;
    float mfTime = 0.0f;
    float mfPulseTime = 0.0f;
    float mfScale = 1.0f;
    float mfParentScale = 1.0f;
    bool mbAdded = false;
};

} // namespace effects
