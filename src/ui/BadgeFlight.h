#pragma once
// How a badge gets from one place to another (CAvatar 0x82174270, 0x82174798): in a straight line,
// swinging a few times as it arrives. The players' badges and the level's, in a match and on the cup screens, fly this way.

namespace ui {

struct SBadgeFlight {
    enum EState { Hidden, Moving, Still, Circling };
    EState state = Hidden;
    float x = 0, y = 0, scale = 1.0f;
    float fromX = 0, fromY = 0, fromScale = 1.0f, toX = 0, toY = 0, toScale = 1.0f;
    float time = 0, duration = 0;
    bool springs = false;  // it lands with a spring
    bool grows = false;    // and one that grows springs in size too
    float bounce = 0, phase = 0;
};

// 0x82174270
void Move(SBadgeFlight& a, float x, float y, float scale, float duration);
// Moving and still ones.
void StepFlight(SBadgeFlight& a, float dt);

}  // namespace ui
