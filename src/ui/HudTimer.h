#pragma once
// The clock dial, in its two forms: the map's turn clock (CTimer, 0x821c4928, the player's
// ring from Textures/HUD) and the quarrel's word clock (0x821e9228, Textures/HUD frames
// 0x33 to 0x36). Both slide in from above, turn a hand over a pie wedge, pop once a second
// in the last five seconds and shake when the time runs out. The sounds are
// audio::CTimerSounds.
#include "ui/HudModel.h"

namespace XBJam {
class CSprite;
class CTexture;
}  // namespace XBJam

namespace ui {

class CHudCanvas;

// How a dial moves and pulses; plain data so that it can be tested without rendering.
struct SDialState {
    bool shown = false;     // sliding to, or at, its place
    float slide = 0.0f;     // seconds into the current slide
    float fromY = 0.0f, toY = 0.0f, y = 0.0f;
    bool sliding = false, overshoot = false;
    float pulse = 0.0f;     // the last five seconds' pop, 1..0
    float shake = 0.0f;     // amplitude left after the time is up
    float phase = 0.0f;
    float scale = 1.0f;
    float shownSeconds = -1.0f;  // whole seconds last seen
    float left = 0.0f;      // seconds left, as the hand shows them
    float total = 0.0f;     // of the hand's turn

    // `seconds` < 0 means no clock is running. `restY` is where it rests, `awayY` above the
    // screen.
    void Update(float seconds, float restY, float awayY, float dt);
    // How much of the time has gone, 0..1.
    float RetSpent() const;
};

class CHudTimer {
public:
    explicit CHudTimer(CHudCanvas& canvas);
    void Sync(const SHudModel& m, float dt);

private:
    struct SDial {
        XBJam::CSprite* face = nullptr;
        XBJam::CSprite* pie = nullptr;
        XBJam::CSprite* hand = nullptr;
        XBJam::CSprite* cap = nullptr;
        SDialState state;
    };
    void Draw(SDial& dial, bool visible);

    SDial mMap, mQuarrel;
    int miOwner = 0;
};

}  // namespace ui
