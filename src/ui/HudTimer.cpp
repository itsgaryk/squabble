#include "ui/HudTimer.h"

#include <algorithm>
#include <cmath>

#include "render/Sprite.h"
#include "render/Texture.h"
#include "ui/HudCanvas.h"

namespace ui {

namespace {
constexpr float kX = 640.0f;
constexpr float kMapY = 97.0f;           // CTimer 0x821c4600
constexpr float kMapAwayY = -208.0f;     // CTimer 0x821c4600
constexpr float kQuarrelY = 113.0f;      // docs: CQuarrel dial
constexpr float kQuarrelAwayY = -272.0f; // 0x820124b8
constexpr float kSlideTime = 0.45f;      // CTimer 0x821c4600
constexpr float kFullTime = 30.99f;      // 0x8200ed98
constexpr float kPulseStep = 0.04f;      // 0x820094f8, a frame
constexpr float kPulseSize = 0.5f;       // 0x82002528
constexpr float kShakeStart = 80.0f;     // 0x820071a0
constexpr float kShakeSpeed = 150.0f;    // 0x82006f5c
constexpr float kShakeFade = 50.0f;      // 0x820083d8, a second
constexpr float kShakeSize = 0.004f;     // 0x8200a0b4
constexpr float kRadiansPerStep = 0.1592356562614441f;  // 0x8200a0b0
constexpr float kTau = 6.2831853f;       // 0x820096b8
constexpr float kHalfPi = 1.5714285f;    // 0x82009cb0
constexpr float kPi = 3.1415925f;        // 0x8200df18
constexpr int kFaceDepth = 0x6b, kHandDepth = 0x6c, kPieDepth = 0x6d, kCapDepth = 0x6e;  // 0x821c4928
}  // namespace

// 0x821c4600: show or hide.
// 0x821c46b8: the pop.
// 0x821c4738: the slide.
// 0x821c43b0: a new place to slide to.
// 0x821c4368: the shake starts.
// 0x821c4858: the shake.
// 0x821c4cb8: when each starts.
void SDialState::Update(float seconds, float restY, float awayY, float dt) {
    const bool running = seconds > 0.0f;
    const bool timeUp = shown && shownSeconds >= 0.0f && seconds == 0.0f && shake <= 0.0f;
    // 0x821c4600: show (with an overshoot) or hide.
    auto slideTo = [&](bool show) {
        shown = show;
        fromY = y == 0.0f ? awayY : y;
        toY = show ? restY : awayY;
        slide = 0.0f;
        sliding = true;
        overshoot = show;
    };
    if (running) {
        if (!shown || shake > 0.0f) {
            shake = 0.0f;
            shownSeconds = -1.0f;
            total = std::max(kFullTime, seconds);
            slideTo(true);
        }
        total = std::max(total, seconds);  // a backup adds time
        const float whole = std::floor(seconds);
        if (shownSeconds >= 0.0f && whole != shownSeconds && whole <= 5.0f) pulse = 1.0f;
        shownSeconds = whole;
        left = seconds;
    } else if (timeUp) {
        shake = kShakeStart;  // 0x821c4368
        phase = 0.0f;
        shownSeconds = -1.0f;
        left = 0.0f;
    } else if (shown && shake <= 0.0f) {
        slideTo(false);
    }
    float size = 1.0f + kPulseSize * pulse;
    pulse = std::max(0.0f, pulse - kPulseStep * dt * 60.0f);
    if (shake > 0.0f) {  // 0x821c4858
        phase += kShakeSpeed * dt * kRadiansPerStep;
        size = 1.0f + kShakeSize * shake * std::sin(phase);
        shake -= kShakeFade * dt;
        if (shake <= 0.0f) {
            shake = 0.0f;
            size = 1.0f;
            slideTo(false);
        }
    }
    scale = size;
    if (sliding) {  // 0x821c4738
        slide += dt;
        if (slide < kSlideTime) {
            const float along = 1.0f - (std::cos((slide / kSlideTime + 1.0f) * kHalfPi) + 1.0f);
            const float past = overshoot ? std::sin(along * kPi) * 0.5f : 0.0f;
            y = fromY + (toY - fromY) * (along + past);
        } else {
            y = toY;
            sliding = false;
        }
    }
}

float SDialState::RetSpent() const {
    if (total <= 0.0f) return 0.0f;
    return std::clamp((total - left) / total, 0.0f, 1.0f);
}

// 0x821c4928, and 0x821e9228 for the quarrel's.
CHudTimer::CHudTimer(CHudCanvas& canvas) {
    XBJam::CTexture* hudPack = canvas.LoadTexture("Textures/HUD.xbjampack");
    auto make = [&](SDial& d, XBJam::CTexture* tex, int face, int hand, int pie, int cap) {
        d.face = canvas.MakeSprite(tex, face, kFaceDepth);
        d.hand = canvas.MakeSprite(tex, hand, kHandDepth);
        d.pie = canvas.MakeSprite(tex, pie, kPieDepth);
        d.cap = canvas.MakeSprite(tex, cap, kCapDepth);
        if (d.hand) CHudCanvas::SetAnchor(d.hand, 9);  // pivots at its foot
        if (d.pie) d.pie->SetTechnique(XBJam::ETechnique::PieSlice);
    };
    make(mMap, hudPack, hud::RingForOwner(0), 0x37, 0x39, 0x38);
    make(mQuarrel, hudPack, 0x36, 0x33, 0x35, 0x34);
}

// 0x821c42c0: the hand and the wedge of time spent.
void CHudTimer::Draw(SDial& d, bool visible) {
    const SDialState& s = d.state;
    visible = visible && (s.shown || s.sliding);
    const float spent = s.RetSpent() * kTau;
    for (XBJam::CSprite* sprite : {d.face, d.pie, d.hand, d.cap}) {
        if (!sprite) continue;
        sprite->SetVisible(visible);
        sprite->SetPosition(XBJam::Vec2{kX, s.y});
        sprite->SetScale(XBJam::Vec2{s.scale, s.scale});
    }
    if (d.hand) d.hand->SetRotation(spent);
    if (d.pie) SetWedge(*d.pie, 0.0f, spent);
}

void CHudTimer::Sync(const SHudModel& m, float dt) {
    const float seconds = m.visible ? m.timer : -1.0f;
    mMap.state.Update(m.quarrel ? -1.0f : seconds, kMapY, kMapAwayY, dt);
    mQuarrel.state.Update(m.quarrel ? seconds : -1.0f, kQuarrelY, kQuarrelAwayY, dt);
    if (!m.quarrel && m.cursorOwner >= 0) miOwner = m.cursorOwner;
    if (mMap.face) mMap.face->SetFrame(hud::RingForOwner(miOwner));
    Draw(mMap, m.visible);
    Draw(mQuarrel, m.visible);
}

}  // namespace ui
