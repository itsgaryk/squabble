#include "app/BadgeFlight.h"

#include <algorithm>
#include <cmath>

namespace app::match {

// 0x82174270
void Move(SBadgeFlight& a, float x, float y, float scale, float duration) {
    a.state = SBadgeFlight::Moving;
    a.fromX = a.x;
    a.fromY = a.y;
    a.fromScale = a.scale;
    a.toX = x;
    a.toY = y;
    a.toScale = scale;
    a.time = 0;
    a.duration = duration;
    a.springs = true;
    a.grows = scale > a.scale;
    a.bounce = 0;
}

// Part of 0x82177ff0, and 0x82174798.
void StepFlight(SBadgeFlight& a, float dt) {
    if (a.state == SBadgeFlight::Moving) {
        a.time += dt;
        const float k = std::min(1.0f, a.time / a.duration);
        a.x = a.fromX + (a.toX - a.fromX) * k;
        a.y = a.fromY + (a.toY - a.fromY) * k;
        a.scale = a.fromScale + (a.toScale - a.fromScale) * k;
        if (k >= 1.0f) {
            a.state = SBadgeFlight::Still;
            a.bounce = a.springs ? 0.25f : 0.0f;  // 0x82006d38
            a.phase = 0;
        }
    } else if (a.state == SBadgeFlight::Still && a.bounce > 0.0f) {
        a.phase += 140.0f * dt * 0.1592356562614441f;  // 0x8200a0a0, 0x8200a0b0
        float b = a.bounce * std::sin(a.phase) * 0.2f;  // 0x82006f6c
        if (b < 0.0f) a.springs = false;
        if (a.springs) b *= 10.0f;                      // 0x82002520: the first swing
        a.bounce -= dt * 0.625f;                        // 0x8200a0ac
        if (a.bounce <= 0.0f) a.bounce = b = 0.0f;
        const float k = 1.0f + 0.25f * b;
        if (a.grows) a.scale = a.toScale * k;
        a.x = a.fromX + (a.toX - a.fromX) * k;
        a.y = a.fromY + (a.toY - a.fromY) * k;
    }
}

}  // namespace app::match
