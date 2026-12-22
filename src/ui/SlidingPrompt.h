#pragma once
// How a button prompt of the map moves (one of CGame's five, 0x44 bytes each from +0x34,
// moved by the end of 0x8218daa8): it slides in from the left edge, overshoots a little and
// settles, and slides out again. Kept apart from the drawing so that it can be tested.
#include "render/RenderMath.h"

namespace ui {

class CSlidingPrompt {
public:
    static constexpr float kAwayX = -350.0f;  // 0x8200b180

    CSlidingPrompt(XBJam::Vec2 position, float scale) : mPosition(position), mTarget(position), mfScale(scale), mfTargetScale(scale) {}

    // Where it rests while it is shown. `fast`: the turn is over, so prompts move twice as fast.
    void SetTarget(XBJam::Vec2 target, float scale) { mTarget = target; mfTargetScale = scale; }
    void SetPosition(XBJam::Vec2 position) { mPosition = position; }
    void SetShown(bool shown) { mbShown = shown; }
    void Update(float dt, bool fast);

    XBJam::Vec2 RetPosition() const { return mPosition; }
    float RetScale() const { return mfScale; }

private:
    void Settle(float dt);  // 0x82188688

    XBJam::Vec2 mPosition, mTarget;    // the object's own; +0x34
    float mfScale, mfTargetScale;      // the object's own; +0x30
    bool mbShown = false;              // +0x2d
    bool mbSettling = false;           // +0x2c
    bool mbFirstSwing = false;         // +0x18
    float mfPhase = 0.0f;              // +0x0c
    float mfSwing = 0.0f;              // +0x10
    float mfFromX = 0.0f, mfToX = 0.0f;  // +0x1c, +0x24
};

}  // namespace ui
